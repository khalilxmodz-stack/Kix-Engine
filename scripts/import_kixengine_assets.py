#!/usr/bin/env python3
"""Import the city, car and NPC model folders into bomb/ and remove the old ZIP."""
from __future__ import annotations

import json
import posixpath
import shutil
import stat
import zipfile
from pathlib import Path, PurePosixPath

ARCHIVE = Path("kixEngine.zip")
DESTINATION = Path("bomb")
STAGING = Path(".bomb-importing")
PREFIX = "kixEngine/"
MODELS = ("2023_bmw_m3_touring", "new_car", "ccity_building_set_1", "game_npc_character")


def validate_tree(root: Path) -> int:
    total_images = 0
    for name in MODELS:
        folder = root / name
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
            if not uri or uri.startswith("data:"):
                continue
            relative = posixpath.normpath(posixpath.join(name, uri))
            if relative == ".." or relative.startswith("../") or not (root / relative).is_file():
                missing.append(relative)
        if missing:
            raise SystemExit(f"{name}: missing/unsafe glTF dependencies: {missing[:10]}")
        images = len(model.get("images", []))
        total_images += images
        print(f"MODEL_OK {name}: nodes={len(model.get('nodes', []))} "
              f"meshes={len(model.get('meshes', []))} skins={len(model.get('skins', []))} "
              f"animations={len(model.get('animations', []))} images={images}")
    return total_images


def main() -> None:
    if not ARCHIVE.is_file():
        if DESTINATION.is_dir():
            validate_tree(DESTINATION)
            print("ASSETS_ALREADY_IMPORTED: bomb/ is valid")
            return
        raise SystemExit(f"Neither {ARCHIVE} nor {DESTINATION}/ exists")
    if DESTINATION.exists():
        raise SystemExit(f"Refusing to overwrite existing destination: {DESTINATION}/")
    shutil.rmtree(STAGING, ignore_errors=True)
    STAGING.mkdir(parents=True)
    extracted = 0
    try:
        with zipfile.ZipFile(ARCHIVE) as archive:
            for info in archive.infolist():
                member = info.filename.replace(chr(92), "/")
                if not member.startswith(PREFIX):
                    continue
                relative = member[len(PREFIX):]
                parts = PurePosixPath(relative).parts
                if not parts or parts[0] not in MODELS:
                    continue
                if PurePosixPath(relative).is_absolute() or any(part in ("", ".", "..") for part in parts):
                    raise SystemExit(f"Unsafe ZIP member path: {info.filename}")
                if stat.S_ISLNK(info.external_attr >> 16):
                    raise SystemExit(f"Symlink ZIP member is not allowed: {info.filename}")
                output = STAGING.joinpath(*parts)
                if info.is_dir():
                    output.mkdir(parents=True, exist_ok=True)
                    continue
                output.parent.mkdir(parents=True, exist_ok=True)
                with archive.open(info, "r") as source, output.open("wb") as target:
                    shutil.copyfileobj(source, target)
                extracted += 1
        if extracted < 6:
            raise SystemExit(f"Model import looks incomplete: only {extracted} files extracted")
        validate_tree(STAGING)
        STAGING.rename(DESTINATION)
        ARCHIVE.unlink()
        print(f"ASSET_IMPORT_OK: extracted {extracted} files into bomb/ and deleted {ARCHIVE}")
    except Exception:
        shutil.rmtree(STAGING, ignore_errors=True)
        raise


if __name__ == "__main__":
    main()
