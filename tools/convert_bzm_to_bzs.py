#!/usr/bin/env python3
"""Flatten BZM1 geometry into a PSP-friendly static triangle stream (BZS1)."""
import json, struct, sys
from pathlib import Path
H=struct.Struct('<4sIIII'); M=struct.Struct('<IIi'); V=struct.Struct('<8f')
def convert(src,dst):
 b=Path(src).read_bytes()
 if len(b)<12 or b[:4]!=b'BZM1': raise ValueError('not BZM1')
 ver,hl=struct.unpack_from('<II',b,4)
 if ver!=1 or 12+hl>len(b): raise ValueError('bad BZM1 header')
 meta=json.loads(b[12:12+hl].decode('utf-8')); vb=12+hl; ib=vb+meta['vertex_count']*56
 if ib>len(b): raise ValueError('truncated vertices')
 verts=[]; meshes=[]
 for m in meta['meshes']:
  vo=vb+m['vertex_offset']*56; io=ib+m['index_offset']*4; vc=m['vertex_count']; ic=m['index_count']
  if ic%3 or vo+vc*56>ib or io+ic*4>len(b): raise ValueError('bad mesh range')
  ids=struct.unpack_from('<'+'I'*ic,b,io); first=len(verts)
  for ix in ids:
   if ix>=vc: raise ValueError('bad index')
   verts.append(struct.unpack_from('<8f',b,vo+ix*56))
  meshes.append((first,len(verts)-first,int(m.get('material',-1))))
 with Path(dst).open('wb') as f:
  f.write(H.pack(b'BZS1',1,len(verts),32,len(meshes)))
  for x in meshes: f.write(M.pack(*x))
  for x in verts: f.write(V.pack(*x))
 print('{}: {} triangles, {} vertices'.format(dst,len(verts)//3,len(verts)))
if __name__=='__main__':
 if len(sys.argv)!=3: raise SystemExit('usage: convert_bzm_to_bzs.py input.bzm output.bzs')
 convert(sys.argv[1],sys.argv[2])
