#!/usr/bin/env python3
"""Convert skinned glTF 2.0 GLB into BZM1 for BATTLE ZONE."""
import argparse, json, struct
from pathlib import Path
COMP={5120:("b",1),5121:("B",1),5122:("h",2),5123:("H",2),5125:("I",4),5126:("f",4)}
WIDTH={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4,"MAT4":16}
def load_glb(path):
    raw=Path(path).read_bytes()
    if len(raw)<20: raise ValueError("GLB too small")
    magic,version,total=struct.unpack_from("<III",raw,0)
    if magic!=0x46546C67 or version!=2 or total!=len(raw): raise ValueError("Invalid GLB 2.0 header")
    off=12; doc=None; binary=b""
    while off<len(raw):
        size,kind=struct.unpack_from("<II",raw,off); off+=8
        chunk=raw[off:off+size]; off+=size
        if kind==0x4E4F534A: doc=json.loads(chunk.rstrip(b"\0 "))
        elif kind==0x004E4942: binary=chunk
    if doc is None: raise ValueError("Missing GLB JSON")
    return doc,binary
def read_accessor(doc,binary,index):
    a=doc["accessors"][index]
    if "bufferView" not in a: raise ValueError("Sparse accessors unsupported")
    fmt,size=COMP[a["componentType"]]; width=WIDTH[a["type"]]
    bv=doc["bufferViews"][a["bufferView"]]; stride=bv.get("byteStride",size*width)
    start=bv.get("byteOffset",0)+a.get("byteOffset",0); out=[]
    for i in range(a["count"]):
        v=struct.unpack_from("<"+fmt*width,binary,start+i*stride)
        if a.get("normalized") and a["componentType"] in (5120,5121,5122,5123):
            den={5120:127.0,5121:255.0,5122:32767.0,5123:65535.0}[a["componentType"]]
            v=tuple(max(-1.0,x/den) if a["componentType"] in (5120,5122) else x/den for x in v)
        out.append(v)
    return out
def main():
    ap=argparse.ArgumentParser(); ap.add_argument("input"); ap.add_argument("output"); args=ap.parse_args()
    doc,blob=load_glb(args.input); nodes=doc.get("nodes",[])
    meshes=[]; vchunks=[]; ichunks=[]; vtotal=itotal=0
    for ni,node in enumerate(nodes):
        if "mesh" not in node: continue
        mesh=doc["meshes"][node["mesh"]]
        for prim in mesh.get("primitives",[]):
            if prim.get("mode",4)!=4: continue
            a=prim["attributes"]
            if "POSITION" not in a:
                raise ValueError("Mesh has no POSITION attribute: "+mesh.get("name","unnamed"))
            pos=read_accessor(doc,blob,a["POSITION"])
            nor=read_accessor(doc,blob,a["NORMAL"]) if "NORMAL" in a else [(0,1,0)]*len(pos)
            uv=read_accessor(doc,blob,a["TEXCOORD_0"]) if "TEXCOORD_0" in a else [(0,0)]*len(pos)
            # Character meshes keep their four skin influences. Static weapon meshes
            # use a harmless identity influence so both asset types share BZM1 layout.
            joints=read_accessor(doc,blob,a["JOINTS_0"]) if "JOINTS_0" in a else [(0,0,0,0)]*len(pos)
            weights=read_accessor(doc,blob,a["WEIGHTS_0"]) if "WEIGHTS_0" in a else [(1,0,0,0)]*len(pos)
            vb=bytearray()
            for p,n,t,j,w in zip(pos,nor,uv,joints,weights):
                ww=[max(0.0,float(x)) for x in w]; sm=sum(ww); ww=[x/sm for x in ww] if sm else [1,0,0,0]
                vb.extend(struct.pack("<8f4H4f",*(list(map(float,p))+list(map(float,n))+list(map(float,t))+list(map(int,j))+ww)))
            inds=[x[0] for x in read_accessor(doc,blob,prim["indices"])] if "indices" in prim else list(range(len(pos)))
            if len(inds)%3: raise ValueError("Invalid triangle index count")
            ib=struct.pack("<"+"I"*len(inds),*inds)
            meshes.append({"name":mesh.get("name","mesh"),"node":ni,"material":prim.get("material",-1),
                "vertex_offset":vtotal,"vertex_count":len(pos),"index_offset":itotal,"index_count":len(inds),"stride":56})
            vchunks.append(vb); ichunks.append(ib); vtotal+=len(pos); itotal+=len(inds)
    if not meshes: raise ValueError("No skinned triangle meshes found")
    parents=[-1]*len(nodes)
    for i,n in enumerate(nodes):
        for child in n.get("children",[]): parents[child]=i
    skins=[]
    for skin in doc.get("skins",[]):
        ibm=read_accessor(doc,blob,skin["inverseBindMatrices"]) if "inverseBindMatrices" in skin else []
        skins.append({"name":skin.get("name","skin"),"skeleton":skin.get("skeleton",-1),"joints":skin.get("joints",[]),"inverse_bind_matrices":ibm})
    metadata={"format":"BZM1","version":1,"source":Path(args.input).name,
      "vertex_format":"position3f normal3f uv2f joints4u16 weights4f",
      "nodes":[{"name":n.get("name","node_"+str(i)),"parent":parents[i],"mesh":n.get("mesh",-1),"skin":n.get("skin",-1),
        "translation":n.get("translation",[0,0,0]),"rotation":n.get("rotation",[0,0,0,1]),"scale":n.get("scale",[1,1,1]),"matrix":n.get("matrix",[])} for i,n in enumerate(nodes)],
      "meshes":meshes,"skins":skins,"materials":doc.get("materials",[]),"textures":doc.get("textures",[]),
      "animations":doc.get("animations",[]),"vertex_count":vtotal,"index_count":itotal}
    header=json.dumps(metadata,separators=(",",":"),ensure_ascii=False).encode("utf-8")
    out=bytearray(b"BZM1")+struct.pack("<II",1,len(header))+header
    for chunk in vchunks: out.extend(chunk)
    for chunk in ichunks: out.extend(chunk)
    Path(args.output).parent.mkdir(parents=True,exist_ok=True); Path(args.output).write_bytes(out)
    print("{}: {} bytes; {} submeshes; {} vertices; {} indices; {} bones; {} animation clips".format(
      args.output,len(out),len(meshes),vtotal,itotal,sum(len(s["joints"]) for s in skins),len(doc.get("animations",[]))))
if __name__=="__main__": main()
