# language: Python, file: scripts/make_sfo.py
import os, struct

TITLE = "Shadow Library"
TITLE_ID = "SHAD00001"
CONTENT_ID = "IV0000-SHAD00001_00-0000000000000000"
APP_VER = "01.00"
VERSION = "01.00"

ENTRIES = [
    ("APP_VER", "s", APP_VER),
    ("ATTRIBUTE", "i", 0),
    ("CATEGORY", "s", "gd"),
    ("CONTENT_ID", "s", CONTENT_ID),
    ("FORMAT", "s", "obs"),
    ("PARENTAL_LEVEL", "i", 1),
    ("PS4_SYSTEM_VER", "i", 0),
    ("TITLE", "s", TITLE),
    ("TITLE_ID", "s", TITLE_ID),
    ("VERSION", "s", VERSION),
]


def main():
    key_table = b""
    data_table = b""
    entry_bytes = b""

    for key, fmt, val in ENTRIES:
        key_off = len(key_table)
        key_table += key.encode("ascii") + b"\x00"
        if fmt == "s":
            data = val.encode("utf-8") + b"\x00"
            data_fmt = 0x0204
        else:
            data = struct.pack("<I", val)
            data_fmt = 0x0404
        data_off = len(data_table)
        data_len = len(data)
        pad = (4 - (data_len % 4)) % 4
        data_max_len = data_len + pad
        data_table += data + b"\x00" * pad
        entry_bytes += struct.pack("<HHIII", key_off, data_fmt, data_len,
                                   data_max_len, data_off)

    key_table_off = 20 + len(entry_bytes)
    data_table_off = key_table_off + len(key_table)
    header = struct.pack("<4sIIII", b"\x00PSF", 0x00000101,
                         key_table_off, data_table_off, len(ENTRIES))

    out = header + entry_bytes + key_table + data_table
    path = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                        "sce_sys", "param.sfo")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(out)
    print("[sfo]", path, len(out), "bytes")


if __name__ == "__main__":
    main()