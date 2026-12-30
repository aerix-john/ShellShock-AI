#!/usr/bin/env python3
"""Build deterministic, uncompressed ShellShock city-cell packages.

Input layout:
    source/
      0_0/
        buildings/...
        roads/...
      0_1/
        ...

Output:
    output/
      cells/cell_0_0.sscell
      world_manifest.json

SSCELL v1 layout (little-endian):
    8 bytes  magic: "SSCELL01"
    u32      version
    u32      asset count
    repeated asset table:
      u32      UTF-8 relative path length
      u64      data offset
      u64      data size
      u64      FNV-1a 64-bit content hash
      bytes    relative path
    followed by asset bytes in table order.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import re
import struct
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import BinaryIO, Iterable

MAGIC = b"SSCELL01"
FORMAT_VERSION = 1
HEADER = struct.Struct("<8sII")
ENTRY = struct.Struct("<IQQQ")
CHUNK_SIZE = 1024 * 1024
CELL_DIR = re.compile(r"^(-?\d+)_(-?\d+)$")
INT32_MIN = -(2**31)
INT32_MAX = 2**31 - 1
FNV_OFFSET = 14695981039346656037
FNV_PRIME = 1099511628211
UINT64_MASK = (1 << 64) - 1


@dataclass(frozen=True)
class Asset:
    relative_path: str
    source_path: Path
    size_bytes: int
    fnv1a64: int
    sha256: str


def _fnv_update(current: int, block: bytes) -> int:
    value = current
    for byte in block:
        value ^= byte
        value = (value * FNV_PRIME) & UINT64_MASK
    return value


def _hash_file(path: Path) -> tuple[int, int, str]:
    fnv = FNV_OFFSET
    sha = hashlib.sha256()
    total = 0
    with path.open("rb") as stream:
        while True:
            block = stream.read(CHUNK_SIZE)
            if not block:
                break
            total += len(block)
            fnv = _fnv_update(fnv, block)
            sha.update(block)
    return total, fnv, sha.hexdigest()


def _validate_relative_path(value: str) -> str:
    normalized = value.replace("\\", "/")
    path = Path(normalized)
    if (
        not normalized
        or normalized.startswith("/")
        or "\\" in value
        or any(part in ("", ".", "..") for part in normalized.split("/"))
        or path.is_absolute()
    ):
        raise ValueError(f"unsafe asset path: {value!r}")
    return normalized


def _scan_cell(cell_directory: Path) -> list[Asset]:
    assets: list[Asset] = []
    for root, directories, filenames in os.walk(cell_directory, followlinks=False):
        root_path = Path(root)
        for directory in list(directories):
            candidate = root_path / directory
            if candidate.is_symlink():
                raise ValueError(f"symbolic links are not allowed: {candidate}")
        directories.sort()
        for filename in sorted(filenames):
            file_path = root_path / filename
            if file_path.is_symlink():
                raise ValueError(f"symbolic links are not allowed: {file_path}")
            if not file_path.is_file():
                raise ValueError(f"asset is not a regular file: {file_path}")
            relative = _validate_relative_path(
                file_path.relative_to(cell_directory).as_posix()
            )
            size, fnv, sha = _hash_file(file_path)
            if len(relative.encode("utf-8")) > 4096:
                raise ValueError(f"asset path exceeds 4096 UTF-8 bytes: {relative!r}")
            assets.append(Asset(relative, file_path, size, fnv, sha))
    assets.sort(key=lambda item: item.relative_path.encode("utf-8"))
    if len(assets) > 100000:
        raise ValueError(f"cell {cell_directory.name} contains more than 100000 assets")
    if len({item.relative_path for item in assets}) != len(assets):
        raise ValueError(f"duplicate asset path in cell {cell_directory.name}")
    return assets


def _copy_and_hash(source: Path, output: BinaryIO) -> tuple[int, int]:
    total = 0
    fnv = FNV_OFFSET
    with source.open("rb") as input_stream:
        while True:
            block = input_stream.read(CHUNK_SIZE)
            if not block:
                break
            output.write(block)
            total += len(block)
            fnv = _fnv_update(fnv, block)
    return total, fnv


def _atomic_write_bundle(destination: Path, assets: list[Asset]) -> tuple[int, str]:
    destination.parent.mkdir(parents=True, exist_ok=True)
    encoded_names = [item.relative_path.encode("utf-8") for item in assets]
    table_size = sum(ENTRY.size + len(name) for name in encoded_names)
    data_offset = HEADER.size + table_size

    entries: list[tuple[bytes, int, int, int]] = []
    offset = data_offset
    for asset, name in zip(assets, encoded_names):
        entries.append((name, offset, asset.size_bytes, asset.fnv1a64))
        offset += asset.size_bytes
        if offset > UINT64_MASK:
            raise ValueError("cell package exceeds the supported 64-bit size")

    temporary_name = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb",
            dir=destination.parent,
            prefix=destination.name + ".",
            suffix=".tmp",
            delete=False,
        ) as output:
            temporary_name = output.name
            output.write(HEADER.pack(MAGIC, FORMAT_VERSION, len(assets)))
            for name, asset_offset, size, fnv in entries:
                output.write(ENTRY.pack(len(name), asset_offset, size, fnv))
                output.write(name)

            for asset in assets:
                copied_size, copied_fnv = _copy_and_hash(asset.source_path, output)
                if copied_size != asset.size_bytes or copied_fnv != asset.fnv1a64:
                    raise RuntimeError(
                        f"asset changed while packaging: {asset.source_path}"
                    )
            output.flush()
            os.fsync(output.fileno())
        os.replace(temporary_name, destination)
        temporary_name = None
    finally:
        if temporary_name is not None:
            try:
                os.unlink(temporary_name)
            except FileNotFoundError:
                pass

    bundle_size, _, bundle_sha = _hash_file(destination)
    return bundle_size, bundle_sha


def build_world(
    source_directory: Path,
    output_directory: Path,
    world_id: str,
    cell_size_m: float,
) -> Path:
    source = source_directory.resolve()
    output = output_directory.resolve()

    if not source.is_dir():
        raise ValueError(f"source directory does not exist: {source}")
    if not world_id.strip():
        raise ValueError("world ID cannot be empty")
    if not math.isfinite(cell_size_m) or not (cell_size_m > 0.0):
        raise ValueError("cell size must be greater than zero")
    if output == source or source in output.parents:
        raise ValueError("output directory cannot be inside the source directory")

    cell_directories: list[tuple[int, int, Path]] = []
    coordinates: set[tuple[int, int]] = set()
    for entry in sorted(source.iterdir(), key=lambda path: path.name):
        if entry.is_symlink():
            raise ValueError(f"symbolic links are not allowed: {entry}")
        if not entry.is_dir():
            raise ValueError(
                f"source root must contain only cell directories; found {entry.name!r}"
            )
        match = CELL_DIR.fullmatch(entry.name)
        if match is None:
            raise ValueError(
                f"cell directory must use x_z naming; found {entry.name!r}"
            )
        x, z = int(match.group(1)), int(match.group(2))
        if not (INT32_MIN <= x <= INT32_MAX and INT32_MIN <= z <= INT32_MAX):
            raise ValueError(f"cell coordinate is outside int32 range: {entry.name}")
        coordinate = (x, z)
        if coordinate in coordinates:
            raise ValueError(f"duplicate cell coordinate: {coordinate}")
        coordinates.add(coordinate)
        cell_directories.append((x, z, entry))

    if not cell_directories:
        raise ValueError("source directory contains no city cells")
    if len(cell_directories) > 100000:
        raise ValueError("world contains more than 100000 cells")

    manifest_cells = []
    for x, z, cell_directory in sorted(
        cell_directories, key=lambda item: (item[0], item[1])
    ):
        assets = _scan_cell(cell_directory)
        bundle_relative = f"cells/cell_{x}_{z}.sscell"
        bundle_path = output / bundle_relative
        bundle_bytes, bundle_sha = _atomic_write_bundle(bundle_path, assets)
        manifest_cells.append(
            {
                "x": x,
                "z": z,
                "bundle": bundle_relative,
                "bundle_bytes": bundle_bytes,
                "bundle_sha256": bundle_sha,
                "assets": [
                    {
                        "path": asset.relative_path,
                        "bytes": asset.size_bytes,
                        "sha256": asset.sha256,
                    }
                    for asset in assets
                ],
            }
        )

    manifest = {
        "format": "ShellShockWorld",
        "format_version": FORMAT_VERSION,
        "world_id": world_id,
        "cell_size_m": float(cell_size_m),
        "cells": manifest_cells,
    }
    output.mkdir(parents=True, exist_ok=True)
    manifest_path = output / "world_manifest.json"
    content = (
        json.dumps(
            manifest,
            ensure_ascii=False,
            sort_keys=True,
            indent=2,
        )
        + "\n"
    ).encode("utf-8")

    temporary_name = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb",
            dir=output,
            prefix="world_manifest.",
            suffix=".tmp",
            delete=False,
        ) as stream:
            temporary_name = stream.name
            stream.write(content)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary_name, manifest_path)
        temporary_name = None
    finally:
        if temporary_name is not None:
            try:
                os.unlink(temporary_name)
            except FileNotFoundError:
                pass
    return manifest_path


def _parse_args(argv: Iterable[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Build deterministic ShellShock city-cell packages."
    )
    parser.add_argument("--source", type=Path, required=True, help="Directory containing x_z cell folders")
    parser.add_argument("--output", type=Path, required=True, help="Output world package directory")
    parser.add_argument("--world-id", default="shellshock-city")
    parser.add_argument("--cell-size-m", type=float, default=256.0)
    return parser.parse_args(argv)


def main(argv: Iterable[str] | None = None) -> int:
    args = _parse_args(argv)
    try:
        manifest = build_world(
            args.source,
            args.output,
            args.world_id,
            args.cell_size_m,
        )
    except (OSError, ValueError, RuntimeError) as error:
        print(f"world pack failed: {error}", file=sys.stderr)
        return 2

    print(f"built world manifest: {manifest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
