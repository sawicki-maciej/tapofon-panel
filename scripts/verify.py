"""Check ESP32-S3 image headers, hashes and the actual merged layout."""

from functools import reduce
from hashlib import sha256
from operator import xor
from pathlib import Path
import struct
import sys


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def verify_image(image: bytes) -> None:
    require(image[0] == 0xE9 and image[12:14] == b"\x09\x00", "expected ESP32-S3")
    require(image[3] >> 4 == 4 and image[23] == 1, "expected 16 MB with digest")
    cursor, checksum = 24, 0xEF
    for _ in range(image[1]):
        size = struct.unpack_from("<I", image, cursor + 4)[0]
        cursor += 8
        checksum = reduce(xor, image[cursor:cursor + size], checksum)
        cursor += size
    end = (cursor // 16 + 1) * 16
    require(image[end - 1] == checksum, "invalid ESP checksum")
    require(image[end:end + 32] == sha256(image[:end]).digest(), "invalid ESP digest")


def verify_build(root: Path) -> None:
    merged = next(root.glob("*.ino.merged.bin")).read_bytes()
    require(len(merged) == 16 * 1024**2, "wrong flash size")
    for offset, limit, pattern in (
        (0, 0x8000, "*.ino.bootloader.bin"),
        (0x8000, 0x9000, "*.ino.partitions.bin"),
        (0x10000, 0x310000, "*.ino.bin"),
    ):
        data = next(root.glob(pattern)).read_bytes()
        require(0 < len(data) <= limit - offset, f"invalid size of {pattern}")
        require(merged[offset:offset + len(data)] == data, f"wrong offset of {pattern}")
        if offset != 0x8000:
            verify_image(data)
    require(struct.unpack_from("<HBBII", merged, 0x8040) ==
            (0x50AA, 0, 16, 0x10000, 0x300000), "unexpected app partition")
    require(merged[0x9000:0xE000] == b"\xff" * 0x5000, "non-empty NVS")
    for marker in (b"/home/", b"/Users/", b"/mnt/data/", b"PRIVATE KEY-----"):
        require(marker not in merged, "review embedded build paths or key material")
    print("ESP32-S3 headers, flash layout, checksums and SHA-256 digests verified")


if __name__ == "__main__":
    verify_build(Path(sys.argv[1]))
