# 服务端雷达与房间隔离

当前仓库包含完整链路：

- 客户端在 `Radar/Radar.cpp` 通过 WebSocket 推送 zlib 压缩的 JSON 快照。
- C++ 服务端在 `Server/RadarServer.cpp` 接收快照，按 `roomId` 分房存储，并托管 `web/` 前端。
- 前端在 `web/`（适配自 `解密1203/web`），从 `?room=` 读取房间号并轮询 `/api/state?room=...`。

## 构建与运行

服务端项目已加入 `AFG-Cheat-SJZ.sln`，构建 x64 Release 后输出到 `x64\Release\RadarServer.exe`：

```powershell
& 'C:\BuildTools\MSBuild\Current\Bin\MSBuild.exe' .\AFG-Cheat-SJZ.sln -p:Configuration=Release -p:Platform=x64 -m
```

在仓库根目录运行（默认只监听 `127.0.0.1:9000`，静态目录为当前目录下的 `web/`）：

```powershell
.\x64\Release\RadarServer.exe --host 127.0.0.1 --port 9000 --web-root .\web
```

需要让其他设备访问时，显式监听网卡并设置令牌：

```powershell
.\x64\Release\RadarServer.exe --host 0.0.0.0 --port 9000 --token radar-token_01 --web-root .\web
```

参数：

- `--host HOST`：监听地址，默认 `127.0.0.1`。监听非本机地址时必须同时提供 `--token TOKEN`。
- `--port PORT`：监听端口，默认 `9000`。
- `--token TOKEN`：远程访问令牌，只允许字母、数字、`-`、`_`，长度最多 64 位。
- `--web-root DIR`：前端目录；未指定时优先使用 exe 同目录 `web/`，否则使用当前目录 `web/`。

当前客户端雷达页配置对应服务器的 IP/端口与房间号，点击“连接雷达服务器”后即可推送。网页访问：

```text
http://<服务器IP>:9000/?room=team-42#token=<TOKEN>
```

客户端“复制网页地址”和二维码会带上相同的 `room` 参数及访问令牌。未指定或非法房间号会回落到 `default`。

## 推送与接口

客户端快照仍为原始协议：WebSocket 二进制帧，内容是 zlib 压缩后的 JSON，根对象含 `roomId`、`map`、`Player`、`Item`、`DeadBox`。服务端把当前字段映射为前端需要的 `/api/state` 契约，并在每个 `Point` 中附加 `heroName`、`weaponName`、`lootName` 供前端显示：

- `map_db`/`daba` → `daba`（零号大坝）
- `map_yc`/`cgxg` → `cgxg`（长弓溪谷）
- `map_bks`/`bks` → `bks`（巴克什）
- `map_htjd`/`htjd` → `htjd`（航天基地）
- `map_cxjy`/`cxjy` → `cxjy`（潮汐监狱）
- `map_az3`/`az3` → `az3`（AZ3核电站）

HTTP 接口：

- `GET /api/state?room=ROOM`：返回该房间最新状态；无数据时返回空状态（`driverOk=false`）。远程监听时需要令牌。
- `GET /api/health`：存活检查与房间数量，远程监听时需要令牌。
- `GET /api/rooms`：当前已收到数据的房间列表，远程监听时需要令牌。
- 其他路径：从 `web/` 提供静态文件。

房间号规则：1–32 位 ASCII 字母、数字、`-`、`_`；空值使用 `default`。某房间的推送快照只写入该房间，其他房间的 `/api/state` 不会读取到它。访问令牌负责服务端认证，房间号仍是分区标识。

## 测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunRadarRoomTests.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\RunRadarServerTests.ps1
```

`RunRadarServerTests.ps1` 会编译并启动独立服务端，通过模拟 WebSocket 推送验证房间隔离、快照字段映射、静态前端与路径穿越拦截。
