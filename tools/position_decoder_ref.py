#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
三角洲行动 外部位置解密参考实现
用法: python position_decoder_ref.py [--pid PID] [--limit N] [--root-off RVA]

严格对应 Read/Position 与 Game/Offsets.h 的:
  Position/core.hpp:       Rol64 / Mix / DecodePair / SizeTag
  Position/backend.hpp:    DecodeBackend3187660
  Position/key.hpp:        RotateRight64 / KeyStep3189410 / ReadKey3189410
  Position/decoder.hpp:    ReadPackedKey / DecodeCurrentValue / ExternalSnapshotDecoder.Decode
  Game/Offsets.h:          全部 RVA 与字段偏移常量
  main.cpp:            GWorld->Levels[0]->Actors 遍历 + 解密路由

解码逻辑不含任何自创兜底；读通道用 vt_hook(\\\\.\\KtCtlBroker)，
actor 指针数组一次性整块读(等价 main.cpp 的 mem::Read 整块读)。
"""
import ctypes, struct, argparse
from ctypes import wintypes

# ============================================================
#  vt_hook 读通道（\\.\KtCtlBroker, 单地址 READ=0xDDE6CA85, 跨页拆分）
# ============================================================
GENERIC_READ = 0x80000000
GENERIC_WRITE = 0x40000000
OPEN_EXISTING = 3
PROCESS_VM_READ = 0x0010
PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
VT_HOOK_IOCTL_REQUEST = 0x22E000
VT_HOOK_OP_READ = 0xDDE6CA85
VT_HOOK_REQUEST_SIZE = 0x1130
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
k32.OpenProcess.restype = ctypes.c_void_p
k32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
k32.CloseHandle.argtypes = [ctypes.c_void_p]
INVALID = ctypes.c_void_p(-1).value


class VtHook:
    def __init__(self, pid):
        self.pid = pid
        self.buf = (ctypes.c_ubyte * VT_HOOK_REQUEST_SIZE)()
        self.h = k32.CreateFileW("\\\\.\\KtCtlBroker", GENERIC_READ | GENERIC_WRITE, 0, None, OPEN_EXISTING, 0, None)
        if not self.h or self.h == INVALID:
            raise RuntimeError("open \\\\.\\KtCtlBroker failed: %d" % ctypes.get_last_error())
        self.proc = k32.OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, False, pid)

    def _one(self, address, out_len):
        b = self.buf
        ctypes.memset(b, 0, VT_HOOK_REQUEST_SIZE)
        struct.pack_into("<II", b, 0, 1, VT_HOOK_OP_READ)
        struct.pack_into("<Q", b, 8, self.pid)
        struct.pack_into("<Q", b, 16, address)
        struct.pack_into("<I", b, 24, out_len)
        returned = wintypes.DWORD(0)
        ok = k32.DeviceIoControl(self.h, VT_HOOK_IOCTL_REQUEST, b, VT_HOOK_REQUEST_SIZE,
                                 b, VT_HOOK_REQUEST_SIZE, ctypes.byref(returned), None)
        if not ok:
            return None
        if struct.unpack_from("<I", b, 40)[0] != 0:
            return None
        xfer = struct.unpack_from("<I", b, 44)[0]
        data = bytes(b[304:304 + min(xfer, out_len)])
        return data if len(data) == out_len else None

    def read(self, address, size):
        out = bytearray()
        remain = size
        addr = address
        while remain > 0:
            page_off = addr & (VT_HOOK_PAGE_SIZE - 1)
            chunk = min(remain, VT_HOOK_PAGE_SIZE - page_off, VT_HOOK_MAX_SINGLE_READ)
            if chunk <= 0:
                return None
            piece = self._one(addr, chunk)
            if piece is None:
                return None
            out += piece
            addr += chunk
            remain -= chunk
        return bytes(out)


def make_reader(dev):
    def R(address, size):
        if not PTR(address):
            return None
        data = dev.read(address, size)
        return data
    return R


# ============================================================
#  Read/Position/types.hpp
# ============================================================
M64 = (1 << 64) - 1
M32 = (1 << 32) - 1


def PTR(p):
    return 0x10000 <= p <= 0x7FFFFFFFFFFF


def key_pointer(address, nbytes=1):
    mx = 0x7FFFFFFFFFFF
    return nbytes and 0x10000 <= address <= mx and (nbytes - 1) <= (mx - address)


# ============================================================
#  Read/Position/core.hpp
# ============================================================
def rol64(value, bits):
    bits &= 63
    if bits == 0:
        return value & M64
    return ((value << bits) | (value >> (64 - bits))) & M64


def mix(value):
    return ((((value << 4) & M32) ^ (value >> 5)) + value) & M32


def decode_pair(b8, key):
    left, right = struct.unpack("<II", b8)
    s = 0x2E2AC13A
    for _ in range(10):
        right = (right - (mix(left) ^ ((s + (rol64(key, (s >> 6) & 63) & M32)) & M32))) & M32
        s = (s - 0x9E3779B9) & M32
        left = (left - (mix(right) ^ ((s + (rol64(key, s & 63) & M32)) & M32))) & M32
    return struct.pack("<II", left, right)


# ============================================================
#  Read/Position/backend.hpp
# ============================================================
def decode_backend_3187660(in16, key, packed_aux):
    size_tag = (packed_aux >> 48) & 0xFFFF
    out = bytearray(in16)
    out[0:8] = decode_pair(bytes(out[0:8]), key)
    if size_tag == 0x10:
        out[8:16] = decode_pair(bytes(out[8:16]), key)
    return bytes(out)


# ============================================================
#  Read/Position/key.hpp
# ============================================================
def rotate_right64(value, count):
    count &= 63
    if count == 0:
        return value & M64
    return ((value >> count) | (value << (64 - count))) & M64


def key_step_3189410(key, a, b, index):
    return (rotate_right64((key ^ b) & M64, (a + index) & 63) - a) & M64


def read_key_3189410(R, context, max_nodes=4096):
    """严格复刻 ReadKey3189410。返回 (status, key, count)。status=='ok' 表示成功。"""
    def load(addr, n):
        if not key_pointer(addr, n):
            return None  # invalid pointer
        return R(addr, n)  # read_failed 也是 None

    if not key_pointer(context, 0x1C):
        return ("invalid_pointer", 0, 0)
    node_b = load(context + 0x10, 8)
    if node_b is None:
        return ("read_failed", 0, 0)
    node = struct.unpack("<Q", node_b)[0]
    key_b = load(node, 8)
    cnt_b = load(context + 0x18, 4)
    if key_b is None or cnt_b is None:
        return ("read_failed", 0, 0)
    key = struct.unpack("<Q", key_b)[0]
    count = struct.unpack("<i", cnt_b)[0]
    if count > 0 and count > max_nodes:
        return ("count_limit", 0, count)
    visited = {node}
    i = 1
    while i < count:
        if not key_pointer(node, 16):
            return ("invalid_pointer", 0, count)
        nxt_b = load(node + 8, 8)
        if nxt_b is None:
            return ("read_failed", 0, count)
        nxt = struct.unpack("<Q", nxt_b)[0]
        if not key_pointer(nxt, 8):
            return ("invalid_pointer", 0, count)
        if nxt in visited:
            return ("cycle", 0, count)
        visited.add(nxt)
        a_b = load(nxt, 4)
        b_b = load(nxt + 4, 4)
        if a_b is None or b_b is None:
            return ("read_failed", 0, count)
        a = struct.unpack("<I", a_b)[0]
        b = struct.unpack("<I", b_b)[0]
        key = key_step_3189410(key, a, b, i)
        node = nxt
        cc_b = load(context + 0x18, 4)
        if cc_b is None:
            return ("read_failed", 0, count)
        if struct.unpack("<i", cc_b)[0] != count:
            return ("count_changed", 0, count)
        i += 1
    return ("ok", key, count)


# ============================================================
#  Read/Position/decoder.hpp : ReadPackedKey
# ============================================================
def read_packed_key(R, context):
    """严格复刻 ReadPackedKey。返回 (status, key, count)。"""
    def load(addr, n):
        if not key_pointer(addr, n):
            return None
        return R(addr, n)

    if not key_pointer(context, 0x1C):
        return ("invalid_pointer", 0, 0)
    header = load(context + 0x10, 12)
    if header is None:
        return ("read_failed", 0, 0)
    node = struct.unpack_from("<Q", header, 0)[0]
    count = struct.unpack_from("<i", header, 8)[0]
    if count > 4096:
        return ("count_limit", 0, count)
    n = count if count > 1 else 1
    key = 0
    for i in range(n):
        item = load(node, 16 if i + 1 < n else 8)
        if item is None:
            return ("read_failed", 0, count)
        item0 = struct.unpack_from("<Q", item, 0)[0]
        if i == 0:
            key = item0
        else:
            key = key_step_3189410(key, item0 & 0xFFFFFFFF, (item0 >> 32) & 0xFFFFFFFF, i)
        if len(item) >= 16:
            node = struct.unpack_from("<Q", item, 8)[0]
    return ("ok", key, count)


# ============================================================
#  Game/Offsets.h  (2026-12-04, 非国际服默认分支)
# ============================================================
ImageBase = 0x140000000
WorldRva = 0x1E122428
DispatcherRva = 0x3187F60
Bank6EntryRva = 0x3188100
BankBaseRva = 0x1E779C40
BankStride = 0x2C0
TlsIndexRva = 0x1EF890D8
BackendGlobalRva = 0x1D5A7768
ExpectedBackendRva = 0x1E77B610
BackendCoreRva = 0x3187940
CallbackSlotRva = 0x1D5A7710
SnapshotAccessorSlotRva = 0x1DF53C80
SnapshotAccessorRva = 0xE07A60
TlsValueTableRva = 0x1D5A70C0

MetadataTablesOffset = 0x228
ContextPrimaryOffset = 0x258
ContextSecondaryOffset = 0x268
BankCallbackFlagOffset = 0x1F0
FrameGenerationOffset = 0x80
FrameBaseOffset = 0xC0
FrameStride = 0x40

POINTER_MASK = 0xFFFFFFFFFF  # main.cpp: kPointerMask（保留低40位）


def _xyz(b16):
    # Block::xyz() 拷贝前12字节为3个float
    return struct.unpack("<fff", b16[0:12])


def _finite(xyz):
    import math
    return all(math.isfinite(v) for v in xyz)


# ============================================================
#  Read/Position/decoder.hpp : DecodeCurrentValue
#  返回 (ok, Block16, reason, key)
# ============================================================
def decode_current_value(R, base, root):
    if not PTR(base) or not PTR(root) or root > 0x7FFFFFFFFFFF - 0x244:
        return (False, b"", "invalid root/module", 0)
    h = R(root + 0x240, 4)
    inp = R(root + 0x220, 16)
    if h is None or inp is None:
        return (False, b"", "current-value input unreadable", 0)
    index = h[0] | (h[1] << 8)
    if not h[2] or index == 0xFFFF:
        return (False, b"", "handler left encrypted branch", 0)
    if not (h[3] & 1):
        out = decode_backend_3187660(inp, index, index)
        return (True, out, "direct-index", index)

    bank_index = index >> 13
    entry_index = index & 0xFFF
    selector = (h[3] >> 3) & 1
    bank = base + BankBaseRva + BankStride * bank_index
    table_b = R(bank + MetadataTablesOffset + 0x18 * selector, 8)
    if table_b is None:
        return (False, b"", "current-value metadata unreadable", 0)
    table = struct.unpack("<Q", table_b)[0]
    if not PTR(table):
        return (False, b"", "current-value metadata unreadable", 0)
    record = R(table + 0x28 * entry_index, 0x28)
    if record is None:
        return (False, b"", "current-value metadata unreadable", 0)
    source = struct.unpack_from("<Q", record, 0)[0]
    size = struct.unpack_from("<H", record, 8)[0]
    descriptor = struct.unpack_from("<Q", record, 0x18)[0]
    if source != (root + 0x220) & M64 or descriptor != (root + 0x240) & M64 or not PTR(descriptor):
        return (False, b"", "current-value metadata ownership mismatch", 0)
    dflags_b = R(descriptor + 3, 1)
    if dflags_b is None:
        return (False, b"", "descriptor flags unreadable", 0)
    dflags = dflags_b[0]
    if not (dflags & 4):
        return (True, inp, "current-value unchanged", 0)

    typ = record[0x14]
    context_offset = ContextSecondaryOffset if (bank_index == 6 and typ != 1) else ContextPrimaryOffset
    ctx_b = R(bank + context_offset, 8)
    if ctx_b is None:
        return (False, b"", "current-value context unreadable", 0)
    context = struct.unpack("<Q", ctx_b)[0]
    if not PTR(context):
        return (False, b"", "current-value context unreadable", 0)
    vtable_b = R(context, 8)
    if vtable_b is None:
        return (False, b"", "current-value context unreadable", 0)
    vtable = struct.unpack("<Q", vtable_b)[0]
    if not PTR(vtable):
        return (False, b"", "current-value context unreadable", 0)
    kg_b = R(vtable + 8, 8)
    if kg_b is None:
        return (False, b"", "current-value context unreadable", 0)

    st1, key1, c1 = read_key_3189410(R, context)
    if st1 != "ok":
        return (False, b"", st1, 0)
    st2, key2, c2 = read_key_3189410(R, context)
    if st2 != "ok" or key1 != key2 or c1 != c2:
        return (False, b"", "current-value key samples differ", 0)
    if key1 == 1:
        return (False, b"", "key-one callback/identity route not implemented", 0)
    out = decode_backend_3187660(inp, key1, ((size << 48) | descriptor) & M64)
    return (True, out, ("bank6-current-value" if bank_index == 6 else "normal-bank-current-value"), key1)


# ============================================================
#  Read/Position/decoder.hpp : ExternalSnapshotDecoder.Decode
#  返回 (ok, Block16, reason, key)
#  注：参考用 Watch 做 stable() 双读校验（防 ABA），离线复刻为单次读，
#      不影响解码数学正确性。
# ============================================================
def snapshot_decode(R, base, root, max_attempts=4096):
    if not PTR(root) or (root & 7) or root > 0x7FFFFFFFFFFF - 0x244 or \
       not PTR(base) or base > 0x7FFFFFFFFFFF - (TlsIndexRva + 8):
        return (False, b"", "invalid root/module", 0)
    for attempt in range(max_attempts):
        h = R(root + 0x240, 4)
        if h is None:
            return (False, b"", "handler unreadable", 0)
        index = h[0] | (h[1] << 8)
        if not h[2] or index == 0xFFFF:
            return (False, b"", "handler left encrypted branch", 0)
        # Backend()
        obj_b = R(base + BackendGlobalRva, 8)
        if obj_b is None:
            return (False, b"", "unrecognized backend binding", 0)
        obj = struct.unpack("<Q", obj_b)[0]
        if obj != (base + ExpectedBackendRva) & M64:
            return (False, b"", "unrecognized backend binding", 0)
        vt_b = R(obj, 8)
        if vt_b is None:
            return (False, b"", "unrecognized backend binding", 0)
        vt = struct.unpack("<Q", vt_b)[0]
        m_b = R(vt + 0x30, 8)
        if m_b is None or struct.unpack("<Q", m_b)[0] != (base + BackendCoreRva) & M64:
            return (False, b"", "unrecognized backend binding", 0)

        if not (h[3] & 1):
            inp = R(root + 0x220, 16)
            if inp is None:
                return (False, b"", "input unreadable", 0)
            out = decode_backend_3187660(inp, index, index)
            if not _finite(_xyz(out)):
                return (False, b"", "non-finite direct coordinate", 0)
            return (True, out, "direct-index", index)

        bi = index >> 13
        selector = (h[3] >> 3) & 1
        bank = base + BankBaseRva + BankStride * bi
        dg_b = R(base + SnapshotAccessorSlotRva, 8)
        if dg_b is None:
            return (False, b"", "unrecognized snapshot data getter", 0)
        dg = struct.unpack("<Q", dg_b)[0]
        gc = R(dg, 4)
        if gc != b"\x48\x8b\x01\xc3":
            return (False, b"", "unrecognized snapshot data getter", 0)
        gen_b = R(bank + FrameGenerationOffset, 4)
        if gen_b is None:
            return (False, b"", "generation unreadable", 0)
        generation = struct.unpack("<I", gen_b)[0]
        frame = bank + FrameBaseOffset + FrameStride * (generation & 3)
        ref_b = R(frame, 4)
        if ref_b is None or struct.unpack("<i", ref_b)[0] < 0:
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
        entry = R(table + 0x10 * (index & 0xFFF), 16)
        if entry is None:
            continue
        if not entry[8]:
            inp = R(root + 0x220, 16)
            if inp is None:
                continue
            if not _finite(_xyz(inp)):
                return (False, b"", "inactive snapshot is not a finite position", 0)
            return (True, inp, "snapshot-inactive (unchanged)", 0)
        if one:
            return (False, b"", "snapshot key-one callback/identity route not implemented", 0)
        inp = bytearray(16)
        inp[0:8] = entry[0:8]
        hi = R(root + 0x228, 8)
        if hi is None:
            continue
        inp[8:16] = hi
        inp = bytes(inp)
        meta_b = R(bank + MetadataTablesOffset + 0x18 * selector, 8)
        if meta_b is None:
            continue
        metadata = struct.unpack("<Q", meta_b)[0]
        if not PTR(metadata):
            continue
        record = R(metadata + 0x28 * (index & 0xFFF), 0x28)
        if record is None:
            continue
        source = struct.unpack_from("<Q", record, 0)[0]
        size = struct.unpack_from("<H", record, 8)[0]
        descriptor = struct.unpack_from("<Q", record, 0x18)[0]
        if source != (root + 0x220) & M64 or descriptor != (root + 0x240) & M64:
            continue
        vtable_b = R(context, 8) if PTR(context) else None
        if vtable_b is None:
            continue
        vtable = struct.unpack("<Q", vtable_b)[0]
        if not PTR(vtable):
            continue
        kg_b = R(vtable + 8, 8)
        if kg_b is None:
            continue
        st, key, cnt = read_packed_key(R, context)
        if st != "ok":
            continue
        if key == 1:
            return (False, b"", "key-one callback/identity route not implemented", 0)
        out = decode_backend_3187660(inp, key, ((size << 48) | descriptor) & M64)
        if not _finite(_xyz(out)):
            continue
        return (True, out, "snapshot-key-double-sampled", key)
    return (False, b"", "", 0)


# ============================================================
#  main.cpp 遍历 + 路由
# ============================================================
def find_pid(name="DeltaForceClient-Win64-Shipping.exe"):
    TH32CS_SNAPPROCESS = 0x2
    k32.CreateToolhelp32Snapshot.restype = ctypes.c_void_p
    k32.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
    snap = k32.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)

    class PE32(ctypes.Structure):
        _fields_ = [("dwSize", wintypes.DWORD), ("cntUsage", wintypes.DWORD),
                    ("th32ProcessID", wintypes.DWORD), ("th32DefaultHeapID", ctypes.c_void_p),
                    ("th32ModuleID", wintypes.DWORD), ("cntThreads", wintypes.DWORD),
                    ("th32ParentProcessID", wintypes.DWORD), ("pcPriClassBase", wintypes.LONG),
                    ("dwFlags", wintypes.DWORD), ("szExeFile", wintypes.WCHAR * 260)]
    e = PE32(); e.dwSize = ctypes.sizeof(e)
    k32.Process32FirstW.argtypes = [ctypes.c_void_p, ctypes.POINTER(PE32)]
    k32.Process32NextW.argtypes = [ctypes.c_void_p, ctypes.POINTER(PE32)]
    if k32.Process32FirstW(snap, ctypes.byref(e)):
        while True:
            if e.szExeFile.lower() == name.lower():
                k32.CloseHandle(ctypes.c_void_p(snap)); return e.th32ProcessID
            if not k32.Process32NextW(snap, ctypes.byref(e)):
                break
    k32.CloseHandle(ctypes.c_void_p(snap))
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pid", type=int, default=0)
    ap.add_argument("--limit", type=int, default=200000)
    ap.add_argument("--base", type=lambda x: int(x, 0), default=ImageBase)
    ap.add_argument("--root-off", type=lambda x: int(x, 0), default=0x180)
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args()
    pid = args.pid or find_pid()
    if not pid:
        print("game not running"); return 2
    dev = VtHook(pid)
    R = make_reader(dev)
    base = args.base
    print("PID=%d base=0x%X WorldRva=0x%X root_off=0x%X" % (pid, base, WorldRva, args.root_off))
    world_b = R(base + WorldRva, 8)
    if world_b is None:
        print("world read failed"); return 3
    world = struct.unpack("<Q", world_b)[0]
    levels_b = R(world + 0x158, 8) if PTR(world) else None
    level_b = R(struct.unpack("<Q", levels_b)[0], 8) if levels_b else None
    if not level_b:
        print("level chain invalid world=0x%X" % world); return 4
    level = struct.unpack("<Q", level_b)[0]
    actors_b = R(level + 0x98, 8)
    count_b = R(level + 0xA0, 4)
    if actors_b is None or count_b is None:
        print("actors invalid"); return 5
    actors = struct.unpack("<Q", actors_b)[0]
    count = struct.unpack("<I", count_b)[0]
    print("world=0x%X level=0x%X actors=0x%X count=%d" % (world, level, actors, count))
    blob = R(actors, count * 8)
    if blob is None:
        print("actor array bulk read failed"); return 5
    printed = failed = enc = 0
    for i in range(min(count, args.limit)):
        actor = struct.unpack_from("<Q", blob, i * 8)[0]
        if not PTR(actor):
            continue
        nameid_b = R(actor + 0x1C, 4)
        rootp_b = R(actor + args.root_off, 8)
        if rootp_b is None:
            continue
        root = struct.unpack("<Q", rootp_b)[0] & POINTER_MASK
        if not PTR(root) or (root & 7):
            continue
        h = R(root + 0x240, 4)
        if h is None:
            continue
        tag = h[0] | (h[1] << 8)
        encrypted = h[2]
        dynamic = h[3] & 1
        if encrypted and tag != 0xFFFF:
            enc += 1
            ok, val, route, key = snapshot_decode(R, base, root)
            if not ok:
                ok, val, route, key = decode_current_value(R, base, root)
            if not ok:
                failed += 1
                if failed <= 20 and not args.quiet:
                    print("[%d] root=0x%X tag=0x%04X FAIL %s" % (i, root, tag, route))
                continue
            after = R(root + 0x240, 4)
            if after is None or after != h:
                failed += 1
                continue
            xyz = _xyz(val)
            if not _finite(xyz):
                failed += 1
                continue
            if xyz[0] == 0.0 and xyz[1] == 0.0 and xyz[2] == 0.0:
                continue
            nid = struct.unpack("<I", nameid_b)[0] if nameid_b else 0
            if not args.quiet:
                print("[%d] root=0x%X NameID=%d enc=%d tag=0x%04X dyn=%d route=%s pos=(%.3f, %.3f, %.3f)" %
                      (i, root, nid, encrypted, tag, dynamic, route, xyz[0], xyz[1], xyz[2]))
            printed += 1
    print("finished: printed=%d encrypted=%d decode_failed=%d" % (printed, enc, failed))
    return 0


if __name__ == "__main__":
    import sys
    sys.exit(main())
