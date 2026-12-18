#!/usr/bin/env python3
"""Validate city, vehicle and pedestrian glTF assets under bomb/."""
from __future__ import annotations

import json
import posixpath
from pathlib import Path
from pathlib import PurePosixPath

ROOT = Path("bomb")
MODELS = ("2023_bmw_m3_touring", "new_car", "ccity_building_set_1", "game_npc_character")


def main() -> None:
    if not ROOT.is_dir():
        raise SystemExit("Missing bomb/ model directory")
    total_images = 0
    for name in MODELS:
        folder = ROOT / name
        gltf, license_file = folder / "scene.gltf", folder / "license.txt"
        if not gltf.is_file():
            raise SystemExit(f"Missing glTF model: {folder}")
        model = json.loads(gltf.read_text(encoding="utf-8"))
        license_metadata = model.get("asset", {}).get("extras", {}).get("license", "")
        if not license_file.is_file() and not license_metadata:
            raise SystemExit(f"Missing original license attribution: {folder}")
        missing = []
        for asset in model.get("buffers", []) + model.get("images", []):
            uri = asset.get("uri", "")
            if uri and not uri.startswith("data:"):
                relative = posixpath.normpath(posixpath.join(name, uri))
                if relative == ".." or relative.startswith("../") or not (ROOT / relative).is_file():
                    missing.append(relative)
        if missing:
            raise SystemExit(f"{name}: missing glTF dependencies: {missing[:10]}")
        vertices, triangles = 0, 0
        low, high = [float("inf")] * 3, [float("-inf")] * 3
        for mesh in model.get("meshes", []):
            for primitive in mesh.get("primitives", []):
                position = primitive.get("attributes", {}).get("POSITION")
                if position is None:
                    continue
                accessor = model["accessors"][position]
                vertices += int(accessor.get("count", 0))
                if accessor.get("min") and accessor.get("max"):
                    for axis in range(3):
                        low[axis] = min(low[axis], float(accessor["min"][axis]))
                        high[axis] = max(high[axis], float(accessor["max"][axis]))
                index = primitive.get("indices")
                triangles += (int(model["accessors"][index].get("count", 0)) if index is not None
                              else int(accessor.get("count", 0))) // 3
        images = len(model.get("images", []))
        total_images += images
        print(f"MODEL {PurePosixPath(name).name}: nodes={len(model.get('nodes', []))} "
              f"meshes={len(model.get('meshes', []))} vertices={vertices} triangles~={triangles} "
              f"skins={len(model.get('skins', []))} animations={len(model.get('animations', []))} "
              f"images={images} bounds={low}..{high}")
        if license_file.is_file():
            print(f"--- Original license: {license_file} ---")
            print(license_file.read_text(encoding="utf-8", errors="replace").strip())
        else:
            print(f"--- Original license metadata: {license_metadata} ---")
            print(f"Source: {model.get('asset', {}).get('extras', {}).get('source', '')}")
            print(f"Author: {model.get('asset', {}).get('extras', {}).get('author', '')}")
    print(f"ASSET_VALIDATION_OK: {len(MODELS)} models, {total_images} image references")


if __name__ == "__main__":
    main()
