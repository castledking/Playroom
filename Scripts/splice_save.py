#!/usr/bin/env python3
"""Splice a raw PLRM layout payload into a USaveGame (.sav) wrapper.

The shipped examples are GVAS files whose single ArrayProperty<uint8> holds
the payload produced by play::encodeLayout. The wrapper around that array
(class path, engine versions, property tag) does not depend on the payload
contents, only on its length, so a valid new save is: template header with
the two length fields patched, the new payload, then the template tail.

Usage: splice_save.py TEMPLATE.sav PAYLOAD.bin OUTPUT.sav
"""
import struct
import sys
from pathlib import Path


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    template = Path(sys.argv[1]).read_bytes()
    payload = Path(sys.argv[2]).read_bytes()
    if not payload.startswith(b"PLRM"):
        print("payload does not start with PLRM magic")
        return 1
    start = template.find(b"PLRM")
    if start < 8:
        print("template has no PLRM payload")
        return 1
    # Immediately before the payload: int32 array count, and before that the
    # property's serialized size (count field + data). Find them by value so
    # a layout change in the GVAS header fails loudly instead of corrupting.
    (old_count,) = struct.unpack_from("<i", template, start - 4)
    tail_len = len(template) - (start + old_count)
    if tail_len < 0 or old_count <= 0:
        print("template array count does not fit the file")
        return 1
    size_field = template.rfind(struct.pack("<q", old_count + 4), 0, start - 4)
    if size_field < 0:
        # Some writers store the tag size as int32 followed by an index.
        size_field = template.rfind(struct.pack("<i", old_count + 4), 0, start - 4)
        size_fmt = "<i"
    else:
        size_fmt = "<q"
    if size_field < 0:
        print("could not locate the serialized-size field")
        return 1
    head = bytearray(template[:start])
    struct.pack_into(size_fmt, head, size_field, len(payload) + 4)
    struct.pack_into("<i", head, start - 4, len(payload))
    out = bytes(head) + payload + template[start + old_count:]
    Path(sys.argv[3]).write_bytes(out)
    print(f"{sys.argv[3]}: {len(out)} bytes (payload {len(payload)}, tail {tail_len})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
