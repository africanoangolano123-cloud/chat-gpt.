#!/usr/bin/env python3
"""Bake character BZM1 meshes into a compact static BZC1 triangle stream."""
import json, struct, sys
from pathlib import Path

def convert(src, dst):
    raw=Path(src).read_bytes()
    if raw[:4] != b"BZM1": raise ValueError("invalid BZM1")
    version, hlen=struct.unpack_from("<II", raw, 4)
    if version != 1: raise ValueError("unsupported BZM version")
    meta=json.loads(raw[12:12+hlen])
    voff=12+hlen
    meshes=meta["meshes"]
    vbase=voff
    ibase=vbase+meta["vertex_count"]*56
    points=[]
    for mesh in meshes:
        vstart=vbase+mesh["vertex_offset"]*56
        istart=ibase+mesh["index_offset"]*4
        for k in range(mesh["index_count"]):
            idx=struct.unpack_from("<I",raw,istart+k*4)[0]
            if idx >= mesh["vertex_count"]: raise ValueError("mesh index out of range")
            x,y,z=struct.unpack_from("<3f",raw,vstart+idx*56)
            points.append((x,y,z))
    if not points: raise ValueError("empty character mesh")
    mins=[min(p[i] for p in points) for i in range(3)]
    maxs=[max(p[i] for p in points) for i in range(3)]
    height=maxs[1]-mins[1]
    if height < 1e-5: raise ValueError("invalid character height")
    scale=1.75/height
    cx=(mins[0]+maxs[0])*0.5
    cz=(mins[2]+maxs[2])*0.5
    out=bytearray(b"BZC1")+struct.pack("<I",len(points))
    for x,y,z in points:
        out.extend(struct.pack("<3f",(x-cx)*scale,(y-mins[1])*scale,(z-cz)*scale))
    Path(dst).parent.mkdir(parents=True,exist_ok=True)
    Path(dst).write_bytes(out)
    print(f"{dst}: {len(out)} bytes; {len(points)//3} triangles; height 1.75m")
if __name__=="__main__":
    if len(sys.argv)!=3: raise SystemExit("usage: bzm_to_bzc.py input.bzm output.bzc")
    convert(sys.argv[1],sys.argv[2])
