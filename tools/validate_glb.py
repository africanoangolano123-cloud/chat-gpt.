#!/usr/bin/env python3
"""Validate GLB assets intended for the BATTLE ZONE PSP model pipeline.

Uses only Python's standard library so it also runs on a clean GitHub runner.
This is an asset preflight check, not the PSP runtime importer.
"""
import argparse
import json
import struct
from pathlib import Path

JSON_CHUNK = 0x4E4F534A

def read_glb(path: Path):
    data = path.read_bytes()
    if len(data) < 20:
        raise ValueError("file too small to be a GLB")
    magic, version, declared_size = struct.unpack_from("<III", data, 0)
    if magic != 0x46546C67:
        raise ValueError("invalid GLB magic (expected glTF)")
    if version != 2:
        raise ValueError(f"unsupported GLB version {version}; expected 2")
    if declared_size != len(data):
        raise ValueError(f"header size {declared_size} differs from file size {len(data)}")
    offset = 12
    document = None
    while offset + 8 <= len(data):
        chunk_len, chunk_type = struct.unpack_from("<II", data, offset)
        offset += 8
        end = offset + chunk_len
        if end > len(data):
            raise ValueError("chunk extends beyond end of file")
        if chunk_type == JSON_CHUNK:
            document = json.loads(data[offset:end].decode("utf-8").rstrip("\x00 "))
            break
        offset = end
    if document is None:
        raise ValueError("JSON chunk not found")
    return document

def inspect(path: Path):
    doc = read_glb(path)
    meshes = doc.get("meshes", [])
    primitives = [p for m in meshes for p in m.get("primitives", [])]
    skins = doc.get("skins", [])
    joints = max((len(s.get("joints", [])) for s in skins), default=0)
    skinned_primitives = sum(
        1 for p in primitives
        if "JOINTS_0" in p.get("attributes", {}) and "WEIGHTS_0" in p.get("attributes", {})
    )
    return {
        "file": path.name,
        "bytes": path.stat().st_size,
        "nodes": len(doc.get("nodes", [])),
        "meshes": len(meshes),
        "primitives": len(primitives),
        "materials": len(doc.get("materials", [])),
        "skins": len(skins),
        "bones": joints,
        "skinned_primitives": skinned_primitives,
        "animations": len(doc.get("animations", [])),
        "has_skeleton": bool(skins and joints and skinned_primitives),
        "has_animation_clips": bool(doc.get("animations")),
    }

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default="assets")
    parser.add_argument("--manifest", default="assets/model_manifest.json")
    args = parser.parse_args()
    root = Path(args.root)
    files = sorted(root.rglob("*.glb")) if root.exists() else []
    if not files:
        print("No GLB assets in assets/ yet; validation will run when models are added.")
        return 0
    results = []
    failed = False
    for path in files:
        try:
            result = inspect(path)
            results.append(result)
            state = "RIGGED" if result["has_skeleton"] else "STATIC / NEEDS RIG"
            print(f'{result["file"]}: {state}; {result["meshes"]} meshes, '
                  f'{result["bones"]} bones, {result["animations"]} animation clips')
        except Exception as exc:
            failed = True
            print(f"{path}: INVALID GLB: {exc}")
    manifest = Path(args.manifest)
    manifest.parent.mkdir(parents=True, exist_ok=True)
    manifest.write_text(json.dumps(results, indent=2), encoding="utf-8")
    print(f"Manifest written: {manifest}")
    return 1 if failed else 0

if __name__ == "__main__":
    raise SystemExit(main())
