# Writes the game's symbol table into SFA-NX.elf after linking, for Foxhollow code mods' symbolAddress
# (switch/src/mod_host_switch.cpp). The NRO carries no symbols, so the table goes into gSfaSymbolBlob, a
# fixed-size array the host reserves: filling it moves nothing, so the table always matches its build.
#
# Usage (CMake POST_BUILD on sfa-nx, before elf2nro): embed-symbols.py <nm> <SFA-NX.elf>
#
# Blob layout: "SFASYM1\0", u32 compressed size, u32 raw size, then zlib data. Raw data: u32 count, count
# entries of (u32 name offset, u32 unused, u64 image offset) sorted by name (strcmp order), then the
# NUL-terminated names. One entry per name: a global symbol wins over locals of the same name, otherwise
# the first local (as the desktop host's ELF lookup).
import struct
import subprocess
import sys
import zlib

PLACEHOLDER = b"SFASYM0\0"
MAGIC = b"SFASYM1\0"


def main():
    nm, elf = sys.argv[1], sys.argv[2]
    out = subprocess.run([nm, "-S", "--defined-only", elf], check=True, capture_output=True, text=True).stdout
    best = {}       # name -> (offset, is_global)
    blob = None     # (address, size) of gSfaSymbolBlob
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 4:
            addr, size, kind, name = parts
        elif len(parts) == 3:
            addr, kind, name = parts
            size = None
        else:
            continue
        if name == "gSfaSymbolBlob" and size is not None:
            blob = (int(addr, 16), int(size, 16))
        if kind not in "TtDdBbRr":
            continue
        is_global = kind.isupper()
        known = best.get(name)
        if known is None or (is_global and not known[1]):
            best[name] = (int(addr, 16), is_global)
    if blob is None:
        sys.exit("embed-symbols: gSfaSymbolBlob not found in " + elf)

    # Sorted by raw bytes, which is strcmp order for the host's binary search.
    names = sorted(best, key=lambda n: n.encode())
    strings = bytearray()
    entries = bytearray()
    for name in names:
        entries += struct.pack("<IIQ", len(strings), 0, best[name][0])
        strings += name.encode() + b"\0"
    raw = struct.pack("<I", len(names)) + bytes(entries) + bytes(strings)
    packed = zlib.compress(raw, 9)
    data = MAGIC + struct.pack("<II", len(packed), len(raw)) + packed
    if len(data) > blob[1]:
        sys.exit(f"embed-symbols: table needs {len(data)} bytes, gSfaSymbolBlob has {blob[1]}: raise "
                 "kSymbolBlobSize in switch/src/mod_host_switch.cpp")

    with open(elf, "r+b") as f:
        offset = file_offset(f, blob[0])
        f.seek(offset)
        if f.read(len(PLACEHOLDER)) not in (PLACEHOLDER, MAGIC):
            sys.exit("embed-symbols: gSfaSymbolBlob does not start with its placeholder")
        f.seek(offset)
        f.write(data)
    print(f"embed-symbols: {len(names)} symbols, {len(raw)} bytes -> {len(data)} of {blob[1]} reserved")


def file_offset(f, address):
    """File offset of a virtual address, from the ELF64 section headers (PROGBITS sections only)."""
    f.seek(0)
    header = f.read(64)
    if header[:4] != b"\x7fELF" or header[4] != 2:
        sys.exit("embed-symbols: not an ELF64 file")
    shoff, = struct.unpack_from("<Q", header, 0x28)
    shentsize, shnum = struct.unpack_from("<HH", header, 0x3A)
    for i in range(shnum):
        f.seek(shoff + i * shentsize)
        sh = f.read(shentsize)
        sh_type, = struct.unpack_from("<I", sh, 4)
        sh_addr, sh_offset, sh_size = struct.unpack_from("<QQQ", sh, 0x10)
        if sh_type == 1 and sh_addr <= address < sh_addr + sh_size:  # SHT_PROGBITS
            return sh_offset + (address - sh_addr)
    sys.exit(f"embed-symbols: address {address:#x} is in no file-backed section")


main()
