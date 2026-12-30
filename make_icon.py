# language: Python, file: scripts/make_icon.py
import os, struct, zlib

W = H = 512


def chunk(tag, data):
    return (struct.pack(">I", len(data)) + tag + data +
            struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff))


def main():
    raw = b""
    for y in range(H):
        raw += b"\x00"
        for x in range(W):
            if 200 <= y <= 300:
                raw += bytes((216, 162, 74))
            else:
                raw += bytes((7, 8, 11))
    ihdr = struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)
    png = (b"\x89PNG\r\n\x1a\n" +
           chunk(b"IHDR", ihdr) +
           chunk(b"IDAT", zlib.compress(raw, 9)) +
           chunk(b"IEND", b""))
    path = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                        "sce_sys", "icon0.png")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(png)
    print("[icon]", path, len(png), "bytes")


if __name__ == "__main__":
    main()