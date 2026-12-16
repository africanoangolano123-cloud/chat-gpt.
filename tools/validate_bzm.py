#!/usr/bin/env python3
"""Validate BZM1 model packages emitted by convert_glb_to_bzm.py."""
import json
import struct
import sys
from pathlib import Path

def validate(path):
    data = Path(path).read_bytes()
    if len(data) < 12 or data[:4] != b"BZM1":
        raise ValueError("missing BZM1 signature")
    version, header_len = struct.unpack_from("<II", data, 4)
    if version != 1:
        raise ValueError("unsupported BZM version: %d" % version)
    header_end = 12 + header_len
    if header_end > len(data):
        raise ValueError("truncated JSON header")
    meta = json.loads(data[12:header_end].decode("utf-8"))
    if meta.get("format") != "BZM1":
        raise ValueError("header format mismatch")
    vc, ic = int(meta["vertex_count"]), int(meta["index_count"])
    vertex_end = header_end + vc * 56
    expected_end = vertex_end + ic * 4
    if expected_end != len(data):
        raise ValueError("payload size mismatch: expected %d, got %d" % (expected_end, len(data)))
    if not meta.get("meshes"):
        raise ValueError("no meshes")
    for mesh in meta["meshes"]:
        vo, vn = int(mesh["vertex_offset"]), int(mesh["vertex_count"])
        io, ix = int(mesh["index_offset"]), int(mesh["index_count"])
        if vo < 0 or vn < 0 or vo + vn > vc or io < 0 or ix < 0 or io + ix > ic:
            raise ValueError("mesh range outside payload: " + str(mesh.get("name")))
        if ix % 3:
            raise ValueError("non-triangle index count: " + str(mesh.get("name")))
        if vn:
            indices = struct.unpack_from("<" + "I" * ix, data, vertex_end + io * 4) if ix else ()
            if indices and max(indices) >= vn:
                raise ValueError("mesh index outside its vertex range: " + str(mesh.get("name")))
    print("%s: BZM1 OK; %d meshes, %d vertices, %d indices, %d bytes" %
          (path, len(meta["meshes"]), vc, ic, len(data)))

if __name__ == "__main__":
    failed = False
    for name in sys.argv[1:]:
        try:
            validate(name)
        except Exception as exc:
            failed = True
            print("%s: INVALID: %s" % (name, exc), file=sys.stderr)
    if failed or len(sys.argv) < 2:
        sys.exit(1)
