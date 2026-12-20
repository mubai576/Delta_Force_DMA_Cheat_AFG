#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
三角洲行动 外部坐标解密 —— Python 离线复现
用法: python coord_decode.py [--pid PID] [--limit N]
通过 vt_hook 驱动 (\\\\.\\KtCtlBroker) 单地址读，复刻 AFG/参考程序 的 1203 解密算法。
用于离线验证真实角色坐标，避免每次重启 AFG。
"""
import ctypes, struct, sys, argparse
from ctypes import wintypes

# ---------------- vt_hook 驱动通道 ----------------
GENERIC_READ = 0x80000000
GENERIC_WRITE = 0x40000000
OPEN_EXISTING = 3
PROCESS_VM_READ = 0x0010
PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
VT_HOOK_IOCTL_REQUEST = 0x22E000
VT_HOOK_OP_READ = 0xDDE6CA85
VT_HOOK_REQUEST_SIZE = 0x1130
VT_HOOK_MAX_DATA = 4096
VT_HOOK_MAX_SINGLE_READ = 4095
VT_HOOK_PAGE_SIZE = 4096

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
k32.CreateFileW.restype = ctypes.c_void_p
k32.CreateFileW.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD,
                            ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p]
k32.DeviceIoControl.restype = wintypes.BOOL
k32.DeviceIoControl.argtypes = [ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p,
                                wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD,
                                ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p]
k32.CloseHandle.argtypes = [ctypes.c_void_p]
INVALID = ctypes.c_void_p(-1).value


class VtHook:
    def __init__(self, pid):
        self.pid = pid
        self.buf = (ctypes.c_ubyte * VT_HOOK_REQUEST_SIZE)()
        # IOCTL 需 FILE_READ_DATA|FILE_WRITE_DATA -> 必须以 GENERIC_READ|GENERIC_WRITE 打开
        self.h = k32.CreateFileW("\\\\.\\KtCtlBroker", GENERIC_READ | GENERIC_WRITE, 0, None, OPEN_EXISTING, 0, None)
        if not self.h or self.h == INVALID:
            raise RuntimeError("open \\\\.\\KtCtlBroker failed: %d" % ctypes.get_last_error())
        # 驱动 READ 的 OBJ_FORCE_ACCESS_CHECK 要求调用方持有目标进程 VM_READ 权限
        k32.OpenProcess.restype = ctypes.c_void_p
        k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
        self.proc = k32.OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
        if not self.proc:
            # 打开失败也继续，读会在驱动侧被拒并返回 None
            self.proc = None

    def _one(self, address, out_len):
        # 填入 VMM_DEVICE_REQUEST 头
        b = self.buf
        ctypes.memset(b, 0, VT_HOOK_REQUEST_SIZE)
        struct.pack_into("<II", b, 0, 1, VT_HOOK_OP_READ)          # version, operation
        struct.pack_into("<Q", b, 8, self.pid)                     # processId
        struct.pack_into("<Q", b, 16, address)                     # address
        struct.pack_into("<I", b, 24, out_len)                     # length
        returned = wintypes.DWORD(0)
        ok = k32.DeviceIoControl(self.h, VT_HOOK_IOCTL_REQUEST, b, VT_HOOK_REQUEST_SIZE,
                                 b, VT_HOOK_REQUEST_SIZE, ctypes.byref(returned), None)
        if not ok:
            return None
        opstatus = struct.unpack_from("<I", b, 40)[0]
        xfer = struct.unpack_from("<I", b, 44)[0]
        if opstatus != 0:
            return None
        data = bytes(b[304:304 + min(xfer, out_len)])
        return data if len(data) == out_len else None

    def read(self, address, size):
        """跨页拆分，逐块 <= 4095。返回 bytes 或 None。"""
        out = bytearray()
        remain = size
        addr = address
        while remain > 0:
            page_off = addr & (VT_HOOK_PAGE_SIZE - 1)
            chunk = min(remain, VT_HOOK_PAGE_SIZE - page_off, VT_HOOK_MAX_SINGLE_READ)
            piece = self._one(addr, chunk)
            if piece is None:
                return None
            out += piece
            addr += chunk
            remain -= chunk
        return bytes(out)


def PTR(a):
    return 0x10000 <= a <= 0x7FFFFFFFFFFF


M64 = (1 << 64) - 1
M32 = (1 << 32) - 1


def rol64(v, bits):
    bits &= 63
    if bits == 0:
        return v & M64
    return ((v << bits) | (v >> (64 - bits))) & M64


def ror64(v, c):
    c &= 63
    if c == 0:
        return v & M64
    return ((v >> c) | (v << (64 - c))) & M64


def mix(v):
    return (((v << 4) & M32) ^ (v >> 5)) + v & M32


def decode_pair(b8, key):
    """对 8 字节做 10 轮 DecodePair。返回 8 字节。"""
    left, right = struct.unpack("<II", b8)
    s = 0x2E2AC13A
    for _ in range(10):
        term = (mix(left) ^ ((s + (rol64(key, (s >> 6) & 63) & M32)) & M32)) & M32
        right = (right - term) & M32
        s = (s - 0x9E3779B9) & M32
        term = (mix(right) ^ ((s + (rol64(key, s & 63) & M32)) & M32)) & M32
        left = (left - term) & M32
    return struct.pack("<II", left, right)


def decode_backend(in16, key, packed_aux):
    """DecodeBackend3187660: 低 8 字节无条件 10 轮；sizeTag==0x10 再处理高 8 字节。"""
    size_tag = (packed_aux >> 48) & 0xFFFF
    out = bytearray(in16)
    out[0:8] = decode_pair(bytes(out[0:8]), key)
    if size_tag == 0x10:
        out[8:16] = decode_pair(bytes(out[8:16]), key)
    return bytes(out)


def key_step(key, a, b, index):
    return (ror64((key ^ b) & M64, (a + index) & 63) - a) & M64


def read_key_3189410(R, context, max_nodes=4096):
    """复刻 ReadKey3189410：遍历 key 链，返回 (ok, key, count, status)。"""
    if not PTR(context):
        return (False, 0, 0, "invalid_ptr")
    node = R(context + 0x10, 8)
    if node is None:
        return (False, 0, 0, "read_failed")
    node = struct.unpack("<Q", node)[0]
    k = R(node, 8)
    cnt_raw = R(context + 0x18, 4)
    if k is None or cnt_raw is None:
        return (False, 0, 0, "read_failed")
    key = struct.unpack("<Q", k)[0]
    count = struct.unpack("<i", cnt_raw)[0]
    if count > 0 and count > max_nodes:
        return (False, 0, count, "count_limit")
    visited = {node}
    for i in range(1, count):
        if not PTR(node):
            return (False, 0, count, "invalid_ptr")
        nxt = R(node + 8, 8)
        if nxt is None:
            return (False, 0, count, "read_failed")
        nxt = struct.unpack("<Q", nxt)[0]
        if not PTR(nxt):
            return (False, 0, count, "invalid_ptr")
        if nxt in visited:
            return (False, 0, count, "cycle")
        visited.add(nxt)
        ab = R(nxt, 8)
        if ab is None:
            return (False, 0, count, "read_failed")
        a, b = struct.unpack("<II", ab)
        key = key_step(key, a, b, i)
        node = nxt
        cc = R(context + 0x18, 4)
        if cc is None:
            return (False, 0, count, "read_failed")
        if struct.unpack("<i", cc)[0] != count:
            return (False, 0, count, "count_changed")
    return (True, key, count, "ok")


# ---------------- offsets ----------------
ImageBase = 0x140000000
WorldRva = 0x1E122428
DispatcherRva = 0x3187F60
SnapshotAccessorSlotRva = 0x1DF53C80
SnapshotAccessorRva = 0xE07A60
BankBaseRva = 0x1E779C40
BankStride = 0x2C0
BackendGlobalRva = 0x1D5A7768
ExpectedBackendRva = 0x1E77B610
BackendCoreRva = 0x3187940
ContextPrimaryOffset = 0x258
ContextSecondaryOffset = 0x268
BankCallbackFlagOffset = 0x1F0
MetadataTablesOffset = 0x228
FrameGenerationOffset = 0x80
FrameBaseOffset = 0xC0
FrameStride = 0x40
POINTER_MASK = 0xFFFFFFFFFF


def verify_backend(R, base):
    """Backend(w): BackendGlobal == ExpectedBackend 且 vtable+0x30 == BackendCore。"""
    obj = R(base + BackendGlobalRva, 8)
    if obj is None:
        return False
    obj = struct.unpack("<Q", obj)[0]
    if obj != (base + ExpectedBackendRva) & M64:
        return False
    vt = R(obj, 8)
    if vt is None:
        return False
    vt = struct.unpack("<Q", vt)[0]
    method = R(vt + 0x30, 8)
    if method is None:
        return False
    return struct.unpack("<Q", method)[0] == (base + BackendCoreRva) & M64


def decode_snapshot(R, base, root, max_attempts=4096):
    """复刻 ExternalSnapshotDecoder::DecodeSnapshot（快照 entry 路径）——真人加密坐标的正确来源。
    返回 (ok, xyz, route)。离线不做 stable() 双读，只做单次读取。"""
    if not PTR(root) or (root & 7) or root > 0x7FFFFFFFFFFF - 0x244:
        return (False, None, "invalid root")
    for attempt in range(max_attempts):
        h = R(root + 0x240, 4)
        if h is None:
            return (False, None, "handler unreadable")
        index = h[0] | (h[1] << 8)
        if not h[2] or index == 0xFFFF:
            return (False, None, "left encrypted branch")
        if not verify_backend(R, base):
            return (False, None, "unrecognized backend binding")
        if not (h[3] & 1):
            inp = R(root + 0x220, 16)
            if inp is None:
                return (False, None, "input unreadable")
            out = decode_backend(inp, index, index)
            if not finite(xyz_of(out)):
                return (False, None, "non-finite direct")
            return (True, xyz_of(out), "direct-index")
        bi = index >> 13
        selector = (h[3] >> 3) & 1
        bank = base + BankBaseRva + BankStride * bi
        dg = R(base + SnapshotAccessorSlotRva, 8)
        if dg is None:
            return (False, None, "no accessor slot")
        dg = struct.unpack("<Q", dg)[0]
        gc = R(dg, 4)
        if gc != b"\x48\x8b\x01\xc3":
            return (False, None, "unrecognized snapshot getter")
        genp = R(bank + FrameGenerationOffset, 4)
        if genp is None:
            return (False, None, "generation unreadable")
        generation = struct.unpack("<I", genp)[0]
        frame = bank + FrameBaseOffset + FrameStride * (generation & 3)
        refp = R(frame, 4)
        if refp is None or struct.unpack("<i", refp)[0] < 0:
            continue
        tp = R(frame + 8, 8)
        cp = R(frame + 0x28, 8)
        op = R(frame + 0x3C, 1)
        if tp is None or cp is None or op is None:
            continue
        table = struct.unpack("<Q", tp)[0]
        context = struct.unpack("<Q", cp)[0]
        one = op[0]
        if not PTR(table):
            continue
        entry_address = table + 0x10 * (index & 0xFFF)
        entry = R(entry_address, 16)
        if entry is None:
            continue
        if not entry[8]:
            inp = R(root + 0x220, 16)
            if inp is None:
                continue
            if not finite(xyz_of(inp)):
                return (False, None, "inactive not finite")
            return (True, xyz_of(inp), "snapshot-inactive")
        if one:
            return (False, None, "snapshot key-one route")
        # MOVLPD: 低 8 字节取 entry，高 8 字节取 root+0x228（实时 Z）
        inp = bytearray(16)
        inp[0:8] = entry[0:8]
        hi = R(root + 0x228, 8)
        if hi is None:
            continue
        inp[8:16] = hi
        inp = bytes(inp)
        # metadata record
        mp = R(bank + MetadataTablesOffset + 0x18 * selector, 8)
        if mp is None:
            continue
        meta = struct.unpack("<Q", mp)[0]
        if not PTR(meta):
            continue
        rec = R(meta + 0x28 * (index & 0xFFF), 0x28)
        if rec is None:
            continue
        source = struct.unpack("<Q", rec[0:8])[0]
        size = struct.unpack("<H", rec[8:10])[0]
        descriptor = struct.unpack("<Q", rec[0x18:0x20])[0]
        if source != (root + 0x220) & M64 or descriptor != (root + 0x240) & M64:
            continue
        # key getter 校验
        vtp = R(context, 8) if PTR(context) else None
        if vtp is None:
            continue
        vt = struct.unpack("<Q", vtp)[0]
        if not PTR(vt):
            continue
        kg = R(vt + 8, 8)
        if kg is None:
            continue
        # 读 key（ReadPackedKey 路径；此处用 read_key_3189410 等价遍历上下文）
        ok, key, cnt, st = read_key_3189410(R, context)
        if not ok:
            continue
        if key == 1:
            return (False, None, "key-one route")
        out = decode_backend(inp, key, ((size << 48) | descriptor) & M64)
        if not finite(xyz_of(out)):
            continue
        return (True, xyz_of(out), "snapshot")
    return (False, None, "snapshot: exhausted")


def decode_current_value(R, base, root):
    if not PTR(base) or not PTR(root) or root > 0x7FFFFFFFFFFF - 0x244:
        return (False, None, "invalid root")
    h = R(root + 0x240, 4)
    inp = R(root + 0x220, 16)
    if h is None or inp is None:
        return (False, None, "input unreadable")
    index = h[0] | (h[1] << 8)
    if not h[2] or index == 0xFFFF:
        return (False, None, "left encrypted branch")
    if not (h[3] & 1):
        out = decode_backend(inp, index, index)
        return (True, struct.unpack("<fff", out[0:12]) if False else xyz_of(out), "direct-index")
    bank_index = index >> 13
    entry_index = index & 0xFFF
    selector = (h[3] >> 3) & 1
    bank = base + BankBaseRva + BankStride * bank_index
    tblp = R(bank + MetadataTablesOffset + 0x18 * selector, 8)
    if tblp is None:
        return (False, None, "metadata table unreadable")
    table = struct.unpack("<Q", tblp)[0]
    if not PTR(table):
        return (False, None, "metadata table unreadable")
    rec = R(table + 0x28 * entry_index, 0x28)
    if rec is None:
        return (False, None, "metadata unreadable")
    source = struct.unpack("<Q", rec[0:8])[0]
    size = struct.unpack("<H", rec[8:10])[0]
    descriptor = struct.unpack("<Q", rec[0x18:0x20])[0]
    if source != (root + 0x220) & M64 or descriptor != (root + 0x240) & M64 or not PTR(descriptor):
        return (False, None, "metadata ownership mismatch")
    dflags = R(descriptor + 3, 1)
    if dflags is None:
        return (False, None, "descriptor flags unreadable")
    if not (dflags[0] & 4):
        return (True, xyz_of(inp), "current-value unchanged")
    typ = rec[0x14]
    ctx_off = ContextSecondaryOffset if (bank_index == 6 and typ != 1) else ContextPrimaryOffset
    ctxp = R(bank + ctx_off, 8)
    if ctxp is None:
        return (False, None, "context unreadable")
    context = struct.unpack("<Q", ctxp)[0]
    if not PTR(context):
        return (False, None, "context unreadable")
    ok1, key1, c1, s1 = read_key_3189410(R, context)
    if not ok1:
        return (False, None, "key:" + s1)
    ok2, key2, c2, s2 = read_key_3189410(R, context)
    if not ok2 or key1 != key2 or c1 != c2:
        return (False, None, "key samples differ")
    if key1 == 1:
        return (False, None, "key-one route")
    out = decode_backend(inp, key1, ((size << 48) | descriptor) & M64)
    return (True, xyz_of(out), "current-value bank%d" % bank_index)


def xyz_of(b16):
    x, y, z = struct.unpack("<fff", b16[0:12])
    return (x, y, z)


def finite(xyz):
    import math
    return all(math.isfinite(v) for v in xyz)


def find_pid(name="DeltaForceClient-Win64-Shipping.exe"):
    TH32CS_SNAPPROCESS = 0x2
    k32.CreateToolhelp32Snapshot.restype = ctypes.c_void_p
    snap = k32.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)

    class PROCESSENTRY32W(ctypes.Structure):
        _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD),
                    ("th32ProcessID", wintypes.DWORD), ("th32DefaultHeapID", ctypes.c_void_p),
                    ("th32ModuleID", wintypes.DWORD), ("cntThreads", wintypes.DWORD),
                    ("th32ParentProcessID", wintypes.DWORD), ("pcPriClassBase", wintypes.LONG),
                    ("dwFlags", wintypes.DWORD), ("szExeFile", wintypes.WCHAR * 260)]
    e = PROCESSENTRY32W()
    e.dwSize = ctypes.sizeof(e)
    k32.Process32FirstW.argtypes = [ctypes.c_void_p, ctypes.POINTER(PROCESSENTRY32W)]
    k32.Process32NextW.argtypes = [ctypes.c_void_p, ctypes.POINTER(PROCESSENTRY32W)]
    if k32.Process32FirstW(snap, ctypes.byref(e)):
        while True:
            if e.szExeFile.lower() == name.lower():
                k32.CloseHandle(ctypes.c_void_p(snap))
                return e.th32ProcessID
            if not k32.Process32NextW(snap, ctypes.byref(e)):
                break
    k32.CloseHandle(ctypes.c_void_p(snap))
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, default=0)
    ap.add_argument("--limit", type=int, default=200000)
    ap.add_argument("--base", type=lambda x: int(x, 0), default=ImageBase)
    args = ap.parse_args()
    pid = args.pid or find_pid()
    if not pid:
        print("game not running"); return 2
    dev = VtHook(pid)
    R = lambda addr, n: dev.read(addr, n) if PTR(addr) else None
    base = args.base
    print("PID=%d base=0x%X GWorldRva=0x%X" % (pid, base, WorldRva))
    # 遍历 GWorld -> Levels[0] -> Actors
    world = R(base + WorldRva, 8)
    if world is None:
        print("world read failed"); return 3
    world = struct.unpack("<Q", world)[0]
    levels = R(world + 0x158, 8) if PTR(world) else None
    level = R(struct.unpack("<Q", levels)[0], 8) if levels else None
    if not level:
        print("level chain invalid world=0x%X" % world); return 4
    level = struct.unpack("<Q", level)[0]
    ap_ = R(level + 0x98, 0x10)
    if not ap_:
        print("actors invalid"); return 5
    actors = struct.unpack("<Q", ap_[0:8])[0]
    count = struct.unpack("<I", ap_[8:12])[0]
    print("world=0x%X level=0x%X actors=0x%X count=%d" % (world, level, actors, count))
    # 批量读整个 actor 指针数组（逐元素小读在本驱动下会大量失败，整块读稳定）
    blob = R(actors, count * 8)
    if blob is None:
        print("bulk actor read failed"); return 5
    printed = failed = enc = decoded = 0
    for i in range(min(count, args.limit)):
        actor = struct.unpack_from("<Q", blob, i * 8)[0]
        if not PTR(actor):
            continue
        nameid = R(actor + 0x1C, 4)
        rootp = R(actor + 0x180, 8)
        if not rootp:
            continue
        root = struct.unpack("<Q", rootp)[0] & POINTER_MASK
        if not PTR(root) or (root & 7):
            continue
        h = R(root + 0x240, 4)
        if not h:
            continue
        tag = h[0] | (h[1] << 8)
        encrypted = h[2]
        dynamic = h[3] & 1
        if encrypted and tag != 0xFFFF:
            enc += 1
            ok, xyz, route = decode_snapshot(R, base, root)
            if not ok:
                ok, xyz, route = decode_current_value(R, base, root)
            if not ok:
                failed += 1
                if failed <= 20:
                    print("[%d] root=0x%X tag=0x%04X FAIL %s" % (i, root, tag, route))
                continue
            if not finite(xyz) or (xyz[0] == 0 and xyz[1] == 0 and xyz[2] == 0) or \
               abs(xyz[0]) > 1e7 or abs(xyz[1]) > 1e7:
                # 真人玩家(simulated proxy)：TenProtect 清零 root+0x220 的 XY，解密得垃圾巨型值。
                # 真实位置在 actor+0x1CD4 (ReplicatedMovement.Location)，明文直读。
                rm = R(actor + 0x1CD4, 12)
                if rm:
                    rxyz = struct.unpack("<fff", rm)
                    if finite(rxyz) and all(abs(v) < 300000 for v in rxyz) and not (
                            rxyz[0] == 0 and rxyz[1] == 0 and rxyz[2] == 0):
                        xyz = rxyz
                        route = route + "+replicated"
                    else:
                        continue
                else:
                    continue
            decoded += 1
            nid = struct.unpack("<I", nameid)[0] if nameid else -1
            print("[%d] root=0x%X tag=0x%04X dyn=%d route=%s pos=(%.3f, %.3f, %.3f)" %
                  (i, root, tag, dynamic, route, xyz[0], xyz[1], xyz[2]))
            printed += 1
    print("finished: printed=%d encrypted=%d decoded=%d failed=%d" % (printed, enc, decoded, failed))
    return 0


if __name__ == "__main__":
    sys.exit(main())
