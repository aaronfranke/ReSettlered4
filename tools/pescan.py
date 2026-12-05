#!/usr/bin/env python3
"""List every PE file of a game folder: size, sha256, headers, sections,
imports, exports and version strings.

    python tools/pescan.py orig > pescan.txt

Needs pefile (pip install pefile). The output describes the player's own
copy and is not committed. docs/game-notes.md holds what matters of it.
"""
import datetime
import hashlib
import math
import os
import sys

import pefile

VERSION_KEYS = (b"FileVersion", b"ProductName", b"FileDescription", b"CompanyName", b"ProductVersion")


def entropy(data):
    """Bits per byte: near 8 for packed or encrypted sections."""
    if not data:
        return 0.0
    counts = [0] * 256
    for b in data:
        counts[b] += 1
    n = len(data)
    return -sum(c / n * math.log2(c / n) for c in counts if c)


def pe_files(root):
    for d, _, names in os.walk(root):
        for name in names:
            low = name.lower()
            if low.endswith((".exe", ".dll", ".asi")) and "unins" not in low:
                yield os.path.join(d, name)


def scan(path, root):
    data = open(path, "rb").read()
    rel = os.path.relpath(path, root).replace(os.sep, "/")
    print("=" * 70)
    print(rel, len(data), "sha256", hashlib.sha256(data).hexdigest())
    try:
        pe = pefile.PE(data=data)
    except pefile.PEFormatError as e:
        print(" not PE:", e)
        return
    fh, oh = pe.FILE_HEADER, pe.OPTIONAL_HEADER
    ts = datetime.datetime.fromtimestamp(fh.TimeDateStamp, datetime.timezone.utc)
    reloc = "yes" if hasattr(pe, "DIRECTORY_ENTRY_BASERELOC") else "no"
    print(f" machine {fh.Machine:#x} chars {fh.Characteristics:#x} time {ts:%Y-%m-%d %H:%M}"
          f" linker {oh.MajorLinkerVersion}.{oh.MinorLinkerVersion} base {oh.ImageBase:#x}"
          f" entry {oh.AddressOfEntryPoint + oh.ImageBase:#x} subsys {oh.Subsystem}"
          f" reloc {reloc} dllchars {oh.DllCharacteristics:#x}")
    rich = pe.parse_rich_header()
    if rich:
        v = rich["values"]
        print(" rich:", " ".join(f"{v[i] >> 16}.{v[i] & 0xffff}x{v[i + 1]}" for i in range(0, len(v), 2)))
    for s in pe.sections:
        name = s.Name.rstrip(b"\0").decode(errors="replace")
        print(f"  {name:8} va {s.VirtualAddress + oh.ImageBase:#010x} vsz {s.Misc_VirtualSize:#09x}"
              f" raw {s.SizeOfRawData:#09x} ch {s.Characteristics:#010x} ent {entropy(s.get_data()):.2f}")
    for imp in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        names = [i.name.decode() if i.name else f"#{i.ordinal}" for i in imp.imports]
        print(f"  import {imp.dll.decode()} ({len(names)}): {' '.join(names)}")
    for imp in getattr(pe, "DIRECTORY_ENTRY_DELAY_IMPORT", []):
        print("  delayimport", imp.dll.decode(), len(imp.imports))
    if hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
        ex = [e.name.decode() if e.name else f"#{e.ordinal}" for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]
        print(f"  exports ({len(ex)}):", " ".join(ex[:60]), "..." if len(ex) > 60 else "")
    if hasattr(pe, "DIRECTORY_ENTRY_TLS"):
        print("  TLS present")
    for fi in getattr(pe, "FileInfo", []):
        for e in fi:
            for st in getattr(e, "StringTable", []):
                print("  ver:", {k.decode(): v.decode() for k, v in st.entries.items() if k in VERSION_KEYS})
    dirs = [pefile.DIRECTORY_ENTRY[i][22:] for i, d in enumerate(oh.DATA_DIRECTORY) if d.VirtualAddress]
    print("  dirs:", " ".join(dirs))


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    root = sys.argv[1]
    for path in sorted(pe_files(root)):
        scan(path, root)


if __name__ == "__main__":
    main()
