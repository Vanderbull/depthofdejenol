#!/usr/bin/env python3
"""
Best-effort VALUE exporter for the binary MDATA*.MDR files that have no CSV/loader
(6, 7, 8, 9, 10, 12, 13, 14, 15).  Since these are runtime/state files with no
field schemas in the repo and the MLoader loaders are stubs, this dumps the raw
values — little-endian u32 words + every embedded printable string — to a long-
format CSV (offset, kind, value).  It is a raw value dump, NOT semantic records;
fine because the output is for the record only and not consumed by the game.

Usage: python3 tools/mdr_export_values.py [outdir]   (default outdir = data)
"""
import csv, os, struct, sys

DATA = "data"
OUT = sys.argv[1] if len(sys.argv) > 1 else DATA
NUMS = [6, 7, 8, 9, 10, 12, 13, 14, 15]


def printable_strings(data, minlen=4):
    out, i, n = [], 0, len(data)
    while i < n:
        b = data[i]
        if 32 <= b < 127 or b in (9, 10, 13):
            j = i
            while j < n and (32 <= data[j] < 127 or data[j] in (9, 10, 13)):
                j += 1
            if j - i >= minlen:
                out.append((i, data[i:j]))
            i = j
        else:
            i += 1
    return out


def export(n):
    src = os.path.join(DATA, f"MDATA{n}.MDR")
    dst = os.path.join(OUT, f"MDATA{n}.csv")
    data = open(src, "rb").read()
    rows = [["offset", "kind", "value"]]
    rows.append(["0", "file", f"{os.path.basename(src)} size={len(data)}"])
    for off in range(0, len(data) - 3, 4):          # little-endian u32 words
        v = struct.unpack_from("<I", data, off)[0]
        rows.append([str(off), "u32", str(v)])
    for off, s in printable_strings(data):           # embedded printable runs
        rows.append([str(off), "string", s.decode("latin-1")])
    with open(dst, "w", newline="", encoding="utf-8") as f:
        csv.writer(f).writerows(rows)
    return len(data), len(rows) - 2, len(printable_strings(data))


def main():
    os.makedirs(OUT, exist_ok=True)
    for n in NUMS:
        p = os.path.join(DATA, f"MDATA{n}.MDR")
        if not os.path.exists(p):
            print(f"MDATA{n}: .MDR missing, skip"); continue
        if os.path.getsize(p) == 0:
            with open(os.path.join(OUT, f"MDATA{n}.csv"), "w", newline="") as f:
                w = csv.writer(f)
                w.writerow(["offset", "kind", "value"])
                w.writerow(["0", "file", "MDATA%d.MDR is empty (0 bytes) - no data" % n])
            print(f"MDATA{n}: empty -> note-only CSV"); continue
        sz, nvals, nstr = export(n)
        print(f"MDATA{n}: {sz:7d}B -> {nvals:7d} u32 + {nstr:5d} strings -> MDATA{n}.csv")


if __name__ == "__main__":
    main()