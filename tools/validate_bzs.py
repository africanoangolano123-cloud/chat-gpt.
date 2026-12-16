#!/usr/bin/env python3
"""Validate BZS1 flattened static triangle packages."""
import struct,sys
from pathlib import Path
H=struct.Struct('<4sIIII'); M=struct.Struct('<IIi'); V=struct.Struct('<8f')
def check(p):
 b=Path(p).read_bytes()
 if len(b)<H.size: raise ValueError('truncated header')
 magic,ver,n,stride,nm=H.unpack_from(b)
 if magic!=b'BZS1' or ver!=1 or stride!=32 or n%3: raise ValueError('invalid header')
 off=H.size
 if off+nm*M.size+n*V.size!=len(b): raise ValueError('size mismatch')
 end=0
 for _ in range(nm):
  first,count,mat=M.unpack_from(b,off); off+=M.size
  if first!=end or count%3 or first+count>n: raise ValueError('bad mesh range')
  end=first+count
 if end!=n: raise ValueError('mesh ranges incomplete')
 for i in range(n):
  if not all(x==x and abs(x)<1e20 for x in V.unpack_from(b,off+i*V.size)): raise ValueError('invalid vertex')
 print('{}: OK ({} triangles, {} meshes)'.format(p,n//3,nm))
if __name__=='__main__':
 if len(sys.argv)<2: raise SystemExit('usage: validate_bzs.py file...')
 for p in sys.argv[1:]: check(p)
