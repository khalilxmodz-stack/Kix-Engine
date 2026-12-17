#!/usr/bin/env python3
"""Validate the bundled car, city and NPC glTF files and preserve license notices."""
from __future__ import annotations

import json
import posixpath
import zipfile
from pathlib import PurePosixPath

ARCHIVE = "kixEngine.zip"
MODELS = (
    "kixEngine/2023_bmw_m3_touring",
    "kixEngine/ccity_building_set_1",
    "kixEngine/game_npc_character",
)


def main() -> None:
    with zipfile.ZipFile(ARCHIVE) as archive:
        names = set(archive.namelist())
        total_images = 0
        for folder in MODELS:
            gltf_path = folder + "/scene.gltf"
            license_path = folder + "/license.txt"
            if gltf_path not in names or license_path not in names:
                raise SystemExit(f"Missing glTF or original license file: {folder}")
            model = json.loads(archive.read(gltf_path))
            roots = model.get("scenes", [{}])[model.get("scene", 0)].get("nodes", []) if model.get("scenes") else []
            root_info = [
                {
                    "index": index,
                    "name": model["nodes"][index].get("name", ""),
                    "translation": model["nodes"][index].get("translation"),
                    "scale": model["nodes"][index].get("scale"),
                    "matrix": model["nodes"][index].get("matrix"),
                }
                for index in roots[:20]
            ]
            mesh_nodes = [
                {
                    "name": node.get("name", ""),
                    "mesh": node.get("mesh"),
                    "translation": node.get("translation"),
                    "scale": node.get("scale"),
                    "matrix": node.get("matrix"),
                }
                for node in model.get("nodes", []) if node.get("mesh") is not None
            ][:20]
            print(f"GLTF_ROOTS {PurePosixPath(folder).name}: {root_info}")
            print(f"GLTF_MESH_NODES {PurePosixPath(folder).name}: {mesh_nodes}")
            missing: list[str] = []
            for buffer in model.get("buffers", []):
                uri = buffer.get("uri", "")
                if uri and not uri.startswith("data:"):
                    resolved = posixpath.normpath(posixpath.join(folder, uri))
                    if resolved not in names:
                        missing.append(resolved)
            images = model.get("images", [])
            total_images += len(images)
            for image in images:
                uri = image.get("uri", "")
                if uri and not uri.startswith("data:"):
                    resolved = posixpath.normpath(posixpath.join(folder, uri))
                    if resolved not in names:
                        missing.append(resolved)
            if missing:
                raise SystemExit(f"{folder}: missing glTF dependencies: {missing[:10]}")
            vertices = 0
            triangles = 0
            minimum = [float('inf'), float('inf'), float('inf')]
            maximum = [float('-inf'), float('-inf'), float('-inf')]
            for mesh in model.get("meshes", []):
                for primitive in mesh.get("primitives", []):
                    position = primitive.get("attributes", {}).get("POSITION")
                    if position is None:
                        continue
                    accessor = model["accessors"][position]
                    vertices += int(accessor.get("count", 0))
                    if accessor.get("min") and accessor.get("max"):
                        for axis in range(3):
                            minimum[axis] = min(minimum[axis], float(accessor["min"][axis]))
                            maximum[axis] = max(maximum[axis], float(accessor["max"][axis]))
                    if "indices" in primitive:
                        triangles += int(model["accessors"][primitive["indices"]].get("count", 0)) // 3
                    else:
                        triangles += int(model["accessors"][position].get("count", 0)) // 3
            print(
                f"MODEL {PurePosixPath(folder).name}: nodes={len(model.get('nodes', []))} "
                f"meshes={len(model.get('meshes', []))} vertices={vertices} "
                f"triangles~={triangles} skins={len(model.get('skins', []))} "
                f"animations={len(model.get('animations', []))} images={len(images)} "
                f"bounds={minimum}..{maximum}"
            )
            print(f"--- Original license: {license_path} ---")
            print(archive.read(license_path).decode("utf-8", errors="replace").strip())
        print(f"ASSET_VALIDATION_OK: {len(MODELS)} models, {total_images} image references")


if __name__ == "__main__":
    main()
