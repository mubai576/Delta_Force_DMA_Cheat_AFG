import argparse
import base64
from contextlib import contextmanager
import http.client
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import time
import urllib.error
import urllib.request
import zlib


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def http_request(host, port, path, method="GET", token=None):
    headers = {"Authorization": f"Bearer {token}"} if token else {}
    request = urllib.request.Request(
        f"http://{host}:{port}{path}", headers=headers, method=method
    )
    try:
        with urllib.request.urlopen(request, timeout=3) as response:
            return response.status, response.read().decode("utf-8")
    except urllib.error.HTTPError as error:
        return error.code, error.read().decode("utf-8")


def wait_for_port(host, port, timeout=5.0):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            with socket.create_connection((host, port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.05)
    raise RuntimeError("RadarServer did not start listening")


def check_static_files(host, port, web_root):
    for name in (
        "index.html",
        "maps/zero-dam.jpg",
        "avatars/88000000025.png",
        "avatars/88000000052.png",
    ):
        expected = (Path(web_root) / name).read_bytes()
        for method in ("GET", "HEAD"):
            connection = http.client.HTTPConnection(host, port, timeout=3)
            try:
                connection.request(method, f"/{name}?v=1")
                response = connection.getresponse()
                check(response.status == 200, f"{name} status")
                check(response.getheader("Referrer-Policy") == "no-referrer", f"{name} referrer")
                check(response.getheader("X-Content-Type-Options") == "nosniff", f"{name} MIME policy")
                check(int(response.getheader("Content-Length")) == len(expected), f"{name} length")
                check(response.read() == (expected if method == "GET" else b""), f"{name} body")
            finally:
                connection.close()


def check_header_limit(host, port):
    prefix = b"HEAD / HTTP/1.1\r\nHost: localhost\r\nX-Padding: "
    end = b"\r\n\r\n"
    padding = 64 * 1024 - len(prefix) - len(end)
    with socket.create_connection((host, port), timeout=3) as stream:
        stream.sendall(prefix + b"a" * padding + end)
        with stream.makefile("rb") as response:
            check(response.readline().startswith(b"HTTP/1.1 200 "), "header at exact limit rejected")
            headers, body = response.read().split(end, 1)
            check(b"Content-Length:" in headers and not body, "HEAD included a body")


def connect_websocket(host, port, token=None):
    sock = socket.create_connection((host, port), timeout=3)
    key = base64.b64encode(os.urandom(16)).decode()
    request = (
        f"GET / HTTP/1.1\r\n"
        f"Host: {host}:{port}\r\n"
        f"Upgrade: websocket\r\n"
        f"Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        f"Sec-WebSocket-Version: 13\r\n\r\n"
    )
    if token:
        request = request.replace(
            "Sec-WebSocket-Version: 13\r\n",
            f"Sec-WebSocket-Version: 13\r\nAuthorization: Bearer {token}\r\n",
        )
    sock.sendall(request.encode())
    response = b""
    while b"\r\n\r\n" not in response:
        chunk = sock.recv(4096)
        if not chunk:
            raise RuntimeError("WebSocket handshake closed")
        response += chunk
    check(b" 101 " in response.split(b"\r\n", 1)[0], f"bad WebSocket status: {response!r}")
    return sock


def send_binary(sock, payload):
    mask = os.urandom(4)
    length = len(payload)
    frame = bytearray([0x82])
    if length < 126:
        frame.append(0x80 | length)
    elif length <= 0xFFFF:
        frame.append(0x80 | 126)
        frame += struct.pack(">H", length)
    else:
        frame.append(0x80 | 127)
        frame += struct.pack(">Q", length)
    frame += mask
    sock.sendall(frame + bytes(byte ^ mask[i & 3] for i, byte in enumerate(payload)))


def make_snapshot(room, x, map_key):
    def player(local, name, team, px):
        return {
            "AngleX": 45.5,
            "AngleY": 0,
            "ArmorHealth": 50,
            "ArmorLevel": 4,
            "HeadHealth": 40,
            "HeadLevel": 3,
            "Health": 88.0,
            "HeroName": "红狼",
            "IsAi": False,
            "IsBoss": False,
            "IsDown": False,
            "IsTeam": local,
            "Local": local,
            "LocationX": px,
            "LocationY": 20,
            "Name": name,
            "TeamId": team,
            "Type": 0,
            "WeaponName": "M4A1",
        }

    return {
        "DeadBox": [{"IsAi": False, "LocationX": 130, "LocationY": 40}],
        "Item": [
            {
                "IdName": "item-1",
                "ItemName": "测试物资",
                "LocationX": x + 100,
                "LocationY": 20,
                "Quality": 5,
                "Type": 0,
                "price": 12345,
            }
        ],
        "Player": [player(True, "Tester", 3, x), player(False, "Enemy", 4, x + 500)],
        "map": map_key,
        "roomId": room,
    }


@contextmanager
def running_server(server, web_root, token=None):
    host = "127.0.0.1"
    with socket.socket() as probe:
        probe.bind((host, 0))
        port = probe.getsockname()[1]

    args = [server, "--host", host, "--port", str(port), "--web-root", web_root]
    if token:
        args.extend(["--token", token])
    process = subprocess.Popen(
        args,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        wait_for_port(host, port)
        yield host, port
    finally:
        process.terminate()
        try:
            output, error = process.communicate(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            output, error = process.communicate()
        if process.returncode not in (0, 1):
            sys.stderr.write(output)
            sys.stderr.write(error)


def check_local_access(host, port):
    origin = f"http://{host}:{port}"
    foreign = "http://example.invalid"
    upgrade = {
        "Upgrade": "websocket",
        "Connection": "Upgrade",
        "Sec-WebSocket-Key": base64.b64encode(os.urandom(16)).decode(),
        "Sec-WebSocket-Version": "13",
    }
    for method, headers, expected in [
        ("GET", {}, 200),
        ("GET", {"Origin": origin}, 200),
        ("GET", {"Host": f"LOCALHOST:{port}", "Origin": f"http://localhost:{port}"}, 200),
        ("GET", {"Origin": foreign}, 403),
        ("HEAD", {"Origin": "null"}, 403),
        ("GET", {"Origin": f"http://{host}:1"}, 403),
        ("GET", {"Host": "example.invalid"}, 403),
        ("GET", {"Host": "localhost:"}, 403),
        ("GET", {"Host": "localhost:65536"}, 403),
        ("GET", {"Host": "127.0.0.1:80.example.invalid"}, 403),
        ("GET", {"Host": "example.invalid", "Origin": foreign}, 403),
        ("GET", {"Origin": foreign, "origin": origin}, 400),
        ("GET", {"Authorization": "Bearer first", "authorization": "Bearer second"}, 400),
        ("GET", {**upgrade, "Origin": foreign}, 403),
        ("GET", {**upgrade, "Origin": origin}, 101),
    ]:
        connection = http.client.HTTPConnection(host, port, timeout=3)
        try:
            path = "/" if "Upgrade" in headers else "/api/health"
            connection.request(method, path, headers=headers)
            response = connection.getresponse()
            check(response.status == expected, f"{method} {path} {headers}: {response.status} != {expected}")
            check(response.getheader("Access-Control-Allow-Origin") is None, "anonymous CORS")
            if expected != 101:
                check(response.getheader("Cross-Origin-Resource-Policy") == "same-origin", "resource policy")
            if method == "HEAD":
                check(not response.read(), "HEAD body")
        finally:
            connection.close()


def run_test(server, web_root):
    with running_server(server, web_root) as (host, port):
        check_local_access(host, port)

    with running_server(server, web_root, "radar-token_01") as (host, port):
        status, _ = http_request(host, port, "/api/health?token=radar-token_01")
        check(status == 200, "legacy query authentication")
        status, _ = http_request(host, port, "/api/health?token=radar-token_01", token="other")
        check(status == 401, "invalid Authorization overridden by query")
        websocket = connect_websocket(host, port, "radar-token_01")
        for room, x, map_key in [
            ("alpha", 100, "map_db"),
            ("beta", 900, "map_yc"),
            ("", 300, "map_bks"),
        ]:
            snapshot = make_snapshot(room, x, map_key)
            payload = json.dumps(snapshot, ensure_ascii=False).encode("utf-8")
            send_binary(websocket, zlib.compress(payload))
        oversized = make_snapshot("too-big", 500, "map_db")
        oversized["Player"] = oversized["Player"] * 513
        send_binary(
            websocket,
            zlib.compress(json.dumps(oversized, ensure_ascii=False).encode("utf-8")),
        )
        bad_number = make_snapshot("safe-number", 700, "map_db")
        bad_number["Player"][0]["TeamId"] = 1e100
        send_binary(
            websocket,
            zlib.compress(json.dumps(bad_number, ensure_ascii=False).encode("utf-8")),
        )
        time.sleep(0.2)
        websocket.close()

        status, _ = http_request(host, port, "/api/state?room=alpha")
        check(status == 401, f"unauthorized state status: {status}")

        status, body = http_request(
            host, port, "/api/state?room=alpha", token="radar-token_01"
        )
        check(status == 200, f"alpha status: {status}")
        alpha = json.loads(body)
        check(alpha["roomId"] == "alpha", "alpha room id")
        check(alpha["mapKey"] == "daba" and alpha["mapName"] == "零号大坝", "daba map mapping")
        check(alpha["decoded"] == 2 and alpha["lootCount"] == 1, "alpha counts")
        check(len(alpha["points"]) == 4, "alpha point count")
        check(alpha["points"][0]["x"] == 100 and alpha["points"][0]["local"] is True, "local point")
        check(alpha["points"][0]["heroName"] == "红狼", "hero name adapter")
        check(alpha["points"][0]["weaponName"] == "M4A1", "weapon name adapter")
        check(alpha["points"][2]["loot"] is True and alpha["points"][2]["lootName"] == "测试物资", "loot adapter")
        check(alpha["points"][2]["lootPrice"] == 12345, "loot price adapter")
        check(alpha["points"][3]["relation"] == "dead" and alpha["points"][3]["health"] == 0, "dead box adapter")

        status, body = http_request(
            host, port, "/api/state?room=beta", token="radar-token_01"
        )
        check(status == 200, f"beta status: {status}")
        beta = json.loads(body)
        check(beta["roomId"] == "beta" and beta["mapKey"] == "cgxg", "beta room/map isolation")
        check(beta["points"][0]["x"] == 900, "beta coordinate isolation")
        check(beta["sequence"] == alpha["sequence"] == 1, "per-room sequence")

        status, body = http_request(
            host, port, "/api/state", token="radar-token_01"
        )
        check(status == 200, f"default status: {status}")
        default_state = json.loads(body)
        check(default_state["roomId"] == "default" and default_state["mapKey"] == "bks", "default room")
        check(default_state["points"][0]["x"] == 300, "default room coordinate")

        status, body = http_request(
            host, port, "/api/state?room=too-big", token="radar-token_01"
        )
        check(status == 200 and not json.loads(body)["driverOk"], "oversized snapshot rejected")
        status, body = http_request(
            host, port, "/api/state?room=safe-number", token="radar-token_01"
        )
        safe_number = json.loads(body)
        check(status == 200 and safe_number["points"][0]["teamId"] == 0, "unsafe number bounded")

        status, body = http_request(
            host,
            port,
            "/api/state?room=invalid%20room",
            token="radar-token_01",
        )
        check(status == 200 and json.loads(body)["roomId"] == "default", "invalid room normalization")

        status, body = http_request(
            host, port, "/api/rooms", token="radar-token_01"
        )
        rooms = json.loads(body)
        check(status == 200, "rooms endpoint status")
        check(
            {item["roomId"] for item in rooms["rooms"]}
            == {"alpha", "beta", "default", "safe-number"},
            "rooms list",
        )

        status, body = http_request(host, port, "/")
        check(status == 200 and "roomBadge" in body, "index page")
        status, body = http_request(host, port, "/js/ui.js")
        check(status == 200 and "/api/state?room=" in body and "ROOM_ID" in body, "adapted ui.js")
        check_static_files(host, port, web_root)
        check_header_limit(host, port)
        status, _ = http_request(host, port, "/../Config.ini")
        check(status == 403, f"path traversal blocked: {status}")

        print("RadarServer integration test passed.")
        return 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--server", required=True)
    parser.add_argument("--web-root", required=True)
    args = parser.parse_args()
    return run_test(os.path.abspath(args.server), os.path.abspath(args.web_root))


if __name__ == "__main__":
    raise SystemExit(main())
