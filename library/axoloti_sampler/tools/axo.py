#!/usr/bin/env -S uv run -q --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["pyusb"]
# ///
"""Command line control for an Axoloti Core running Ksoloti 1.1.0 firmware.

Never writes the internal flash. With --sd, `live` also writes the SD startup patch (/start.bin, /start.bin_sram3).
The Ksoloti GUI must be closed, it holds the USB device while it runs.

  axo.py compile PATCH            .axp -> .bin via 'Ksoloti -runTest' (needs Ksoloti fully quit)
  axo.py live PATCH [--no-compile] [--sd]  compile if needed, upload to RAM, start (like 'Live');
                                  --sd also writes /start.bin + /start.bin_sram3 (SD startup patch)
  axo.py stop                     stop the running patch
  axo.py params PATCH             list live-changeable parameters
  axo.py set PATCH NAME VALUE     change a parameter (frac: UI units 0..64, bool: 0/1)
  axo.py midi B0 B1 B2            inject a MIDI message into the patch (dec or 0x hex)
  axo.py version                  firmware version / ID
"""
import argparse
import os
import re
import socket
import struct
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from pathlib import Path

KSOLOTI_HOME = Path(os.environ.get("KSOLOTI_HOME", "~/.local/opt/ksoloti/current")).expanduser()
KSOLOTI_LIBS = Path(os.environ.get("KSOLOTI_LIBS", "~/ksoloti/1.1.0")).expanduser()
SINGLE_INSTANCE_PORT = 55576

PATCH_ADDR = 0x20011000        # SRAM1, PATCHMAINLOC (firmware patch.h)
PATCH_ADDR_SRAM3 = 0x20020000  # SRAM3, PATCHMAINLOC_SRAM3
BLOCK = 32768                  # same chunk size as SCmdUploadPatch.java
UI_MIDI_COST = 100             # Preferences.getUiMidiThreadCost() for DspSafetyLimit=3 (default)
DSP_LIMIT_200 = 200            # getDspLimitPercent()*2 = 100*2
FRAC_ONE = 1 << 21             # frac32 UI unit: 64.0 == 1<<27


# ---------------------------------------------------------------- build files

def build_paths(axp: Path):
    base = KSOLOTI_LIBS / "build" / str(axp.resolve()).lstrip("/")
    s = str(base)
    return Path(s + ".cpp"), Path(s + ".bin"), Path(s + ".bin_sram3")


def patch_info(axp: Path):
    """Parameter table, patch ID and firmware ID from the generated .cpp, types from the .axp."""
    cpp, _, _ = build_paths(axp)
    if not cpp.exists():
        sys.exit(f"no generated code for {axp.name} yet, run: axo.py compile {axp}")
    src = cpp.read_text()
    idx = {m[1]: int(m[2]) for m in re.finditer(r"PARAM_INDEX_(\w+) = (\d+);", src)}
    pid = int(re.search(r"patchMeta\.patchID = (-?\d+);", src)[1]) & 0xFFFFFFFF
    fwid = re.search(r"fwid != (0x[0-9A-Fa-f]+)", src)
    m = re.search(r"GetInitParams\(void\) \{\s*static const int32_t p\[NPEXCH\] = \{([^}]*)\}", src)
    init = [int(v) for v in re.findall(r"-?\d+", m[1])] if m else []
    types = {}
    for o in ET.parse(axp).getroot():
        ps = o.find("params")
        for p in ps if ps is not None else []:
            types[f"{o.get('name')}_{p.get('name')}"] = p.tag
    params = []
    for name, i in sorted(idx.items(), key=lambda kv: kv[1]):
        params.append(dict(name=name, index=i, type=types.get(name, "?"),
                           init=init[i] if i < len(init) else None))
    return dict(params=params, patch_id=pid, fwid=int(fwid[1], 16) if fwid else None,
                cpp_mtime=cpp.stat().st_mtime)


def to_raw(ptype: str, value: str) -> int:
    if ptype.startswith("frac32"):
        raw = round(float(value) * FRAC_ONE)
        lo = -(1 << 27) if ".s." in ptype or ptype.endswith(".s") else 0
        return max(lo, min((1 << 27) - 1, raw))
    if ptype.startswith("bool32"):
        return 1 if value.lower() in ("1", "on", "true", "yes") else 0
    return int(value, 0)


def to_ui(ptype: str, raw):
    if raw is None:
        return "?"
    if ptype.startswith("frac32"):
        return f"{raw / FRAC_ONE:.2f}"
    return str(raw)


# ------------------------------------------------------------------- compile

def ksoloti_running() -> bool:
    with socket.socket() as s:
        s.settimeout(0.3)
        return s.connect_ex(("127.0.0.1", SINGLE_INSTANCE_PORT)) == 0


def compile_patch(axp: Path) -> Path:
    cmd = [str(KSOLOTI_HOME / "Ksoloti"), "-runTest", str(axp.resolve())]
    if ksoloti_running():
        # The GUI holds the single-instance port: a second Ksoloti would hand the file over instead of
        # compiling. In its own network namespace it does not see that port (no root needed).
        print("Ksoloti GUI is running -> compiling in a separate network namespace")
        cmd = ["unshare", "-rn"] + cmd
    _, binf, _ = build_paths(axp)
    t0 = time.time()
    print(f"compiling {axp.name} with Ksoloti -runTest (loads libraries, takes ~20 s) ...")
    p = subprocess.run(cmd, cwd=KSOLOTI_HOME, capture_output=True, text=True)
    out = p.stdout + p.stderr
    keep = re.compile(r"error|warning|SEVERE|FAILED|DSP load|Testing|undefined|Done", re.I)
    for line in out.splitlines():
        if keep.search(line):
            print("  " + line.strip())
    if not binf.exists() or binf.stat().st_mtime < t0:
        log = Path(os.environ.get("XDG_RUNTIME_DIR", "/tmp")) / "axo_compile.log"
        log.write_text(out)
        sys.exit(f"compile FAILED (exit {p.returncode}), full output: {log}")
    print(f"ok: {binf} ({binf.stat().st_size} bytes)")
    return binf


# ----------------------------------------------------------------------- USB

class Core:
    def __init__(self):
        import usb.core, usb.util
        self.usb = usb
        self.dev = usb.core.find(idVendor=0x16C0, idProduct=0x0442)
        if self.dev is None:
            sys.exit("Axoloti Core not found on USB")
        cfg = self.dev.get_active_configuration()
        self.intf = next(i for i in cfg if i.bInterfaceClass == 0xFF).bInterfaceNumber
        try:
            usb.util.claim_interface(self.dev, self.intf)
        except usb.core.USBError as e:
            sys.exit(f"cannot claim USB interface ({e}); is the Ksoloti GUI connected?")
        self.buf = bytearray()

    def close(self):
        self.usb.util.release_interface(self.dev, self.intf)

    def write(self, data: bytes):
        self.dev.write(0x02, data, timeout=3000)

    def _read(self, timeout_ms=100):
        try:
            self.buf += bytes(self.dev.read(0x82, 4096, timeout=timeout_ms))
        except self.usb.core.USBTimeoutError:
            pass

    def drain(self):
        for _ in range(5):
            self._read(20)
        self.buf.clear()

    def wait(self, header: bytes, nbytes: int, timeout=3.0) -> bytes:
        end = time.time() + timeout
        while time.time() < end:
            i = self.buf.find(header)
            if i >= 0 and len(self.buf) >= i + len(header) + nbytes:
                j = i + len(header)
                payload = bytes(self.buf[j:j + nbytes])
                del self.buf[:j + nbytes]
                return payload
            self._read()
        raise TimeoutError(f"no {header!r} reply from Core")

    def result(self, cmd: str, timeout=3.0) -> int:
        return self.wait(b"AxoR" + cmd.encode(), 1, timeout)[0]

    def version(self):
        self.write(b"AxoV")
        d = self.wait(b"AxoV", 12)
        return d[0:4], struct.unpack("<I", d[4:8])[0], struct.unpack("<I", d[8:12])[0]

    def upload(self, data: bytes, addr: int, what: str):
        n = len(data)
        self.write(b"AxoW" + struct.pack("<II", addr, n) + b"W")
        if (st := self.result("W", timeout=15)) != 0:             # stops the running patch first
            raise RuntimeError(f"{what}: start write failed, status {st}")
        for off in range(0, n, BLOCK):
            chunk = data[off:off + BLOCK]
            self.write(b"Axow" + struct.pack("<I", len(chunk)) + chunk)
            if (st := self.result("w")) != 0:
                raise RuntimeError(f"{what}: chunk at {off} failed, status {st}")
        self.write(b"AxoW" + struct.pack("<II", addr, n) + b"e")
        if (st := self.result("e")) != 0:
            raise RuntimeError(f"{what}: close write failed, status {st}")

    def sd_write(self, name: str, data: bytes):
        """write a file on the SD card (firmware stages each chunk in the patch memory: stop the patch first!)"""
        t = time.localtime()
        fdate = ((t.tm_year - 1980) << 9) | (t.tm_mon << 5) | t.tm_mday
        ftime = (t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec // 2)
        fn = name.encode("ascii") + b"\0"
        self.write(b"AxoC" + struct.pack("<I", len(data)) + b"\0f" + struct.pack("<HH", fdate, ftime) + fn)
        if (st := self.result("f", timeout=5)) != 0:
            raise RuntimeError(f"{name}: create failed, FatFs status {st}")
        for off in range(0, len(data), BLOCK):
            chunk = data[off:off + BLOCK]
            self.write(b"Axoa" + struct.pack("<I", len(chunk)) + chunk)
            if (st := self.result("a", timeout=10)) != 0:
                raise RuntimeError(f"{name}: write at {off} failed, FatFs status {st}")
        self.write(b"AxoC" + struct.pack("<I", 0) + b"\0c" + struct.pack("<HH", fdate, ftime) + fn)
        if (st := self.result("c", timeout=5)) != 0:
            raise RuntimeError(f"{name}: close failed, FatFs status {st}")

    def start(self):
        self.write(b"Axos" + struct.pack("<HB", UI_MIDI_COST, DSP_LIMIT_200))
        return self.result("s", timeout=5)

    def stop(self):
        self.write(b"AxoS")
        return self.result("S", timeout=5)

    def param(self, patch_id: int, index: int, raw: int):
        self.write(b"AxoP" + struct.pack("<IiH", patch_id, raw, index))

    def midi(self, b0, b1, b2):
        self.write(b"AxoM" + bytes([b0 & 0xFF, b1 & 0xFF, b2 & 0xFF]))


# ------------------------------------------------------------------ commands

def cmd_live(a):
    axp = Path(a.patch)
    _, binf, sram3 = build_paths(axp)
    stale = not binf.exists() or binf.stat().st_mtime < axp.stat().st_mtime
    if a.no_compile:
        if not binf.exists():
            sys.exit(f"no binary for {axp.name}, compile first")
        if stale:
            print(f"WARNING: {binf.name} is older than {axp.name}, uploading the old build")
    elif stale or a.compile:
        compile_patch(axp)
    info = patch_info(axp)
    core = Core()
    try:
        core.drain()
        _, fwid, _ = core.version()
        if info["fwid"] is not None and info["fwid"] != fwid:
            sys.exit(f"patch was compiled for firmware 0x{info['fwid']:08X}, Core runs 0x{fwid:08X}")
        main = binf.read_bytes()
        d3 = sram3.read_bytes() if sram3.exists() else b""
        if a.sd:
            # SD startup patch: /start.bin + /start.bin_sram3 (loaded by the firmware at power-on before the flash patch)
            core.stop()                               # SD writes are staged in the patch memory
            print(f"SD /start.bin: {len(main)} bytes, /start.bin_sram3: {len(d3)} bytes")
            core.sd_write("/start.bin", main)
            core.sd_write("/start.bin_sram3", d3)
        print(f"upload {binf.name}: {len(main)} bytes -> 0x{PATCH_ADDR:08X}")
        core.upload(main, PATCH_ADDR, "patch")    # 'AxoWW' also stops the running patch
        if d3:
            print(f"upload {sram3.name}: {len(d3)} bytes -> 0x{PATCH_ADDR_SRAM3:08X}")
            core.upload(d3, PATCH_ADDR_SRAM3, "sram3")
        st = core.start()
        print(("started (live; SD startup patch updated)" if a.sd else "started (live, RAM only)") if st == 0 else f"START FAILED, status {st}")
        sys.exit(0 if st == 0 else 1)
    finally:
        core.close()


def cmd_compile(a):
    compile_patch(Path(a.patch))


def cmd_stop(a):
    core = Core()
    try:
        core.drain()
        print("stopped" if core.stop() == 0 else "stop reported an error")
    finally:
        core.close()


def cmd_params(a):
    info = patch_info(Path(a.patch))
    print(f"patch ID {info['patch_id']}")
    print(f"{'#':>2}  {'name':24} {'type':14} default")
    for p in info["params"]:
        print(f"{p['index']:>2}  {p['name']:24} {p['type']:14} {to_ui(p['type'], p['init'])}")


def cmd_set(a):
    axp = Path(a.patch)
    info = patch_info(axp)
    _, binf, _ = build_paths(axp)
    if axp.stat().st_mtime > info["cpp_mtime"]:
        print(f"WARNING: {axp.name} changed after the last compile; indices may not match")
    p = next((p for p in info["params"] if p["name"] == a.name), None)
    if p is None:
        sys.exit(f"unknown parameter {a.name}; known: " + ", ".join(q["name"] for q in info["params"]))
    raw = int(a.value, 0) if a.raw else to_raw(p["type"], a.value)
    core = Core()
    try:
        core.param(info["patch_id"], p["index"], raw)
    finally:
        core.close()
    print(f"{p['name']} = {to_ui(p['type'], raw)} (raw {raw})")


def cmd_midi(a):
    core = Core()
    try:
        core.midi(int(a.b0, 0), int(a.b1, 0), int(a.b2, 0))
    finally:
        core.close()


LOAD_IDX = {-1: "startup from SD", -2: "startup from flash", -3: "by filename", -4: "LIVE (uploaded)",
            -5: "not running / uninitialized"}


def display_names(axp):
    """displayVector index -> 'object.display' from the generated .cpp"""
    cpp, _, _ = build_paths(Path(axp))
    if not cpp.exists():
        return {}
    src = cpp.read_text()
    sigs, names = {}, {}
    for m in re.finditer(r"class objectinstance_(\w+)\b.*?public: void dsp\(([^)]*)\)", src, re.S):
        sigs[m[1]] = re.findall(r"&\s*disp_(\w+)", m[2])
    for m in re.finditer(r"objectinstance_(\w+)_i\.dsp\(([^;]*)\);", src):
        idx = [int(x) for x in re.findall(r"displayVector\[(\d+)\]", m[2])]
        for i, nm in zip(idx, sigs.get(m[1], [])):
            names[i] = f"{m[1]}.{nm}"
    return names


def cmd_status(a):
    core = Core()
    try:
        for _ in range(6):                      # queued firmware log messages come first
            core._read(50)
        early = bytes(core.buf)
        core.buf.clear()
        core.write(b"AxoA")
        d = core.wait(b"AxoA", 24)
        flags, dsp200, pid, volt, lidx, fs = struct.unpack("<IIIIiI", d)
        print(f"patch      : {LOAD_IDX.get(lidx, f'bank index {lidx}')}")
        print(f"patch ID   : {pid}")
        names = ["DSP OVERLOAD", "usbBuild", "usbActive", "usbUnder", "usbOver", "usbError"]
        fl = [n for i, n in enumerate(names) if flags >> i & 1] or ["-"]
        print(f"DSP load   : {dsp200 / 2:.1f} %   SD ready {fs}")
        print(f"flags      : {', '.join(fl)}  (since last status query)")
        for _ in range(10):
            core._read(50)
        data = early + bytes(core.buf)
        k = data.rfind(b"AxoD")
        if k >= 0 and len(data) >= k + 12:
            n = struct.unpack("<I", data[k + 8:k + 12])[0]
            if len(data) >= k + 12 + 4 * n:
                vals = struct.unpack("<%di" % n, data[k + 12:k + 12 + 4 * n])
                names = display_names(a.patch) if getattr(a, "patch", None) else {}
                print("displays   : " + "  ".join(f"{names.get(i + 3, i + 3)}={v}" for i, v in enumerate(vals)))
        for m in re.finditer(rb"AxoL([^\x00]*)\x00", data):
            print("log        : " + m[1].decode(errors="replace"))
    finally:
        core.close()


def cmd_ls(a):
    core = Core()
    try:
        core.drain()
        core.write(b"Axol")
        end = time.time() + 20                  # AxoRl comes after all Axof entries
        while time.time() < end:
            k = core.buf.find(b"AxoRl")
            if k >= 0 and len(core.buf) > k + 5:
                break
            core._read()
        else:
            sys.exit("no complete listing from Core (timeout)")
        data = bytes(core.buf[:k])
        st = core.buf[k + 5]
        i = data.find(b"Axol")
        if i >= 0 and len(data) >= i + 16:
            clusters, csize, bsize = struct.unpack("<III", data[i + 4:i + 16])
            print(f"free: {clusters * csize * bsize / 1e6:.1f} MB")
        pat = a.filter.lstrip("/") if a.filter else ""
        for m in re.finditer(rb"Axof(.{4})(.{4})([^\x00]*)\x00", data, re.S):
            size, dt = struct.unpack("<II", m[1] + m[2])
            name = m[3].decode(errors="replace")
            if pat and not name.lstrip("/").startswith(pat):
                continue
            d, t = dt & 0xFFFF, dt >> 16
            stamp = "%04d-%02d-%02d %02d:%02d" % ((d >> 9) + 1980, d >> 5 & 15, d & 31, t >> 11, t >> 5 & 63)
            print(f"{stamp}  {size:>9}  {name}")
        if st != 0:
            print(f"listing ended with FatFs status {st}")
    finally:
        core.close()


def cmd_log(a):
    core = Core()
    try:
        end = time.time() + a.seconds
        while time.time() < end:
            core._read(100)
            while True:
                m = re.search(rb"AxoL([^\x00]*)\x00", core.buf)
                if not m:
                    break
                print(time.strftime("%H:%M:%S"), m[1].decode(errors="replace"), flush=True)
                del core.buf[:m.end()]
            if len(core.buf) > 65536:
                del core.buf[:-1024]
    finally:
        core.close()


def cmd_version(a):
    core = Core()
    try:
        core.drain()
        v, fwid, entry = core.version()
        print("firmware %d.%d.%d.%d  ID 0x%08X  patch addr 0x%08X" % (*v, fwid, entry))
    finally:
        core.close()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    s = sp.add_parser("compile"); s.add_argument("patch"); s.set_defaults(f=cmd_compile)
    s = sp.add_parser("live"); s.add_argument("patch")
    s.add_argument("--no-compile", action="store_true", help="upload the existing build as is")
    s.add_argument("--compile", action="store_true", help="always recompile")
    s.add_argument("--sd", action="store_true", help="also write it as SD startup patch (/start.bin + /start.bin_sram3)")
    s.set_defaults(f=cmd_live)
    s = sp.add_parser("stop"); s.set_defaults(f=cmd_stop)
    s = sp.add_parser("params"); s.add_argument("patch"); s.set_defaults(f=cmd_params)
    s = sp.add_parser("set"); s.add_argument("patch"); s.add_argument("name"); s.add_argument("value")
    s.add_argument("--raw", action="store_true", help="value is the raw int32"); s.set_defaults(f=cmd_set)
    s = sp.add_parser("midi"); s.add_argument("b0"); s.add_argument("b1"); s.add_argument("b2")
    s.set_defaults(f=cmd_midi)
    s = sp.add_parser("version"); s.set_defaults(f=cmd_version)
    s = sp.add_parser("status"); s.add_argument("patch", nargs="?", help=".axp for display names")
    s.set_defaults(f=cmd_status)
    s = sp.add_parser("log"); s.add_argument("seconds", nargs="?", type=float, default=30)
    s.set_defaults(f=cmd_log)
    s = sp.add_parser("ls"); s.add_argument("filter", nargs="?", help="path prefix, e.g. SAMPLER")
    s.set_defaults(f=cmd_ls)
    a = ap.parse_args()
    a.f(a)


if __name__ == "__main__":
    main()
