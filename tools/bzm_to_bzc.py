#!/usr/bin/env python3
"""Bake BZM1 glTF geometry into PSP-ready BZC1 triangles, applying bind-pose skinning."""
import json, math, struct, sys
from pathlib import Path

def ident():
    return [1.0,0,0,0, 0,1.0,0,0, 0,0,1.0,0, 0,0,0,1.0]

def mul(a,b):
    out=[0.0]*16
    for c in range(4):
        for r in range(4):
            out[c*4+r]=sum(a[k*4+r]*b[c*4+k] for k in range(4))
    return out

def local_matrix(node):
    if node.get("matrix"):
        return list(map(float,node["matrix"]))
    x,y,z,w=map(float,node.get("rotation",[0,0,0,1]))
    sx,sy,sz=map(float,node.get("scale",[1,1,1]))
    tx,ty,tz=map(float,node.get("translation",[0,0,0]))
    return [
        (1-2*(y*y+z*z))*sx, (2*(x*y+z*w))*sx, (2*(x*z-y*w))*sx, 0,
        (2*(x*y-z*w))*sy, (1-2*(x*x+z*z))*sy, (2*(y*z+x*w))*sy, 0,
        (2*(x*z+y*w))*sz, (2*(y*z-x*w))*sz, (1-2*(x*x+y*y))*sz, 0,
        tx,ty,tz,1
    ]

def transform(m,p):
    x,y,z=p
    return (m[0]*x+m[4]*y+m[8]*z+m[12],
            m[1]*x+m[5]*y+m[9]*z+m[13],
            m[2]*x+m[6]*y+m[10]*z+m[14])

def inverse(m):
    # Gauss-Jordan inverse; convert column-major matrix to row-major augmented rows.
    a=[[float(m[col*4+row]) for col in range(4)]+[1.0 if row==col else 0.0 for col in range(4)] for row in range(4)]
    for col in range(4):
        pivot=max(range(col,4),key=lambda row:abs(a[row][col]))
        if abs(a[pivot][col])<1e-12: raise ValueError("singular node transform")
        a[col],a[pivot]=a[pivot],a[col]
        div=a[col][col]
        a[col]=[v/div for v in a[col]]
        for row in range(4):
            if row==col: continue
            factor=a[row][col]
            a[row]=[a[row][j]-factor*a[col][j] for j in range(8)]
    return [a[row][col+4] for col in range(4) for row in range(4)]

def convert(src,dst):
    raw=Path(src).read_bytes()
    if raw[:4]!=b"BZM1": raise ValueError("invalid BZM1")
    version,hlen=struct.unpack_from("<II",raw,4)
    if version!=1: raise ValueError("unsupported BZM version")
    meta=json.loads(raw[12:12+hlen])
    nodes=meta.get("nodes",[])
    local=[local_matrix(n) for n in nodes]
    world=[None]*len(nodes)
    def node_world(i,stack=None):
        if world[i] is not None: return world[i]
        stack=set() if stack is None else stack
        if i in stack: raise ValueError("cyclic node hierarchy")
        stack.add(i)
        parent=int(nodes[i].get("parent",-1))
        world[i]=mul(node_world(parent,stack),local[i]) if parent>=0 else local[i]
        stack.remove(i)
        return world[i]
    for i in range(len(nodes)): node_world(i)
    vbase=12+hlen
    ibase=vbase+meta["vertex_count"]*56
    points=[]
    for mesh in meta["meshes"]:
        node_id=int(mesh.get("node",-1))
        node=nodes[node_id] if 0<=node_id<len(nodes) else {}
        skin_id=int(node.get("skin",-1))
        skin=meta.get("skins",[])[skin_id] if 0<=skin_id<len(meta.get("skins",[])) else None
        joints=skin.get("joints",[]) if skin else []
        ibms=skin.get("inverse_bind_matrices",[]) if skin else []
        mesh_inverse=inverse(world[node_id]) if skin and 0<=node_id<len(world) else None
        vstart=vbase+mesh["vertex_offset"]*56
        istart=ibase+mesh["index_offset"]*4
        for k in range(mesh["index_count"]):
            idx=struct.unpack_from("<I",raw,istart+k*4)[0]
            if idx>=mesh["vertex_count"]: raise ValueError("mesh index out of range")
            off=vstart+idx*56
            p=struct.unpack_from("<3f",raw,off)
            if skin and joints and ibms:
                ji=struct.unpack_from("<4H",raw,off+32)
                ww=struct.unpack_from("<4f",raw,off+40)
                accum=[0.0,0.0,0.0]; total=0.0
                for j,w in zip(ji,ww):
                    if w<=0 or j>=len(joints): continue
                    joint_node=int(joints[j])
                    if joint_node<0 or joint_node>=len(world) or j>=len(ibms): continue
                    skin_matrix=mul(mesh_inverse,mul(world[joint_node],list(map(float,ibms[j]))))\n                    q=transform(skin_matrix,p)
                    for a in range(3): accum[a]+=q[a]*w
                    total+=w
                if total>1e-8: p=tuple(v/total for v in accum)
                else: p=transform(world[node_id],p) if 0<=node_id<len(world) else p
            elif 0<=node_id<len(world):
                p=transform(world[node_id],p)
            points.append(p)
    if not points: raise ValueError("empty character mesh")
    mins=[min(p[i] for p in points) for i in range(3)]
    maxs=[max(p[i] for p in points) for i in range(3)]
    height=maxs[1]-mins[1]
    if height<1e-5: raise ValueError("invalid character height")
    scale=1.75/height
    cx=(mins[0]+maxs[0])*0.5; cz=(mins[2]+maxs[2])*0.5
    out=bytearray(b"BZC1")+struct.pack("<I",len(points))
    for x,y,z in points:
        out.extend(struct.pack("<3f",(x-cx)*scale,(y-mins[1])*scale,(z-cz)*scale))
    Path(dst).parent.mkdir(parents=True,exist_ok=True)
    Path(dst).write_bytes(out)
    print("{}: {} bytes; {} triangles; bind-pose skinning; height 1.75m".format(dst,len(out),len(points)//3))

if __name__=="__main__":
    if len(sys.argv)!=3: raise SystemExit("usage: bzm_to_bzc.py input.bzm output.bzc")
    convert(sys.argv[1],sys.argv[2])
