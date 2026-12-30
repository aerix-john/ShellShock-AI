from __future__ import annotations

import hashlib
import json
import os
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from pack_world import (
    ENTRY,
    FNV_OFFSET,
    FNV_PRIME,
    HEADER,
    MAGIC,
    build_world,
    _validate_relative_path,
)


def fnv1a64(data: bytes) -> int:
    value = FNV_OFFSET
    for byte in data:
        value ^= byte
        value = (value * FNV_PRIME) & ((1 << 64) - 1)
    return value


def read_bundle(path: Path) -> dict[str, bytes]:
    data = path.read_bytes()
    magic, version, count = HEADER.unpack_from(data, 0)
    if magic != MAGIC or version != 1:
        raise AssertionError("invalid package header")
    cursor = HEADER.size
    entries = []
    for _ in range(count):
        name_size, offset, size, expected_hash = ENTRY.unpack_from(data, cursor)
        cursor += ENTRY.size
        name = data[cursor : cursor + name_size].decode("utf-8")
        cursor += name_size
        entries.append((name, offset, size, expected_hash))

    result = {}
    for name, offset, size, expected_hash in entries:
        payload = data[offset : offset + size]
        if len(payload) != size or fnv1a64(payload) != expected_hash:
            raise AssertionError("asset entry hash mismatch")
        result[name] = payload
    return result


class WorldPackTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.source = self.root / "source"
        self.output = self.root / "output"
        (self.source / "0_0" / "buildings").mkdir(parents=True)
        (self.source / "-1_2").mkdir(parents=True)
        (self.source / "0_0" / "buildings" / "block.bin").write_bytes(
            bytes(range(256)) * 3
        )
        (self.source / "0_0" / "roads.dat").write_text(
            "road-graph-v1", encoding="utf-8"
        )
        (self.source / "-1_2" / "terrain.bin").write_bytes(b"terrain-payload")

    def tearDown(self) -> None:
        self.temporary.cleanup()

    def test_builds_manifest_and_readable_cell_bundles(self) -> None:
        manifest_path = build_world(self.source, self.output, "test-city", 256.0)
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))

        self.assertEqual(manifest["format"], "ShellShockWorld")
        self.assertEqual(manifest["world_id"], "test-city")
        self.assertEqual(manifest["format_version"], 1)
        self.assertEqual([(c["x"], c["z"]) for c in manifest["cells"]], [(-1, 2), (0, 0)])

        cell = manifest["cells"][1]
        bundle = self.output / cell["bundle"]
        self.assertEqual(cell["bundle_bytes"], bundle.stat().st_size)
        self.assertEqual(
            cell["bundle_sha256"],
            hashlib.sha256(bundle.read_bytes()).hexdigest(),
        )

        assets = read_bundle(bundle)
        self.assertEqual(assets["roads.dat"], b"road-graph-v1")
        self.assertEqual(
            assets["buildings/block.bin"],
            bytes(range(256)) * 3,
        )

    def test_package_is_reproducible_across_output_directories(self) -> None:
        output_a = self.root / "out-a"
        output_b = self.root / "out-b"
        build_world(self.source, output_a, "test-city", 256.0)
        build_world(self.source, output_b, "test-city", 256.0)

        self.assertEqual(
            (output_a / "world_manifest.json").read_bytes(),
            (output_b / "world_manifest.json").read_bytes(),
        )
        for cell in ("cell_-1_2.sscell", "cell_0_0.sscell"):
            self.assertEqual(
                (output_a / "cells" / cell).read_bytes(),
                (output_b / "cells" / cell).read_bytes(),
            )

    def test_rejects_invalid_cell_names_and_duplicate_coordinates(self) -> None:
        (self.source / "misc").mkdir()
        with self.assertRaises(ValueError):
            build_world(self.source, self.output, "test-city", 256.0)

        (self.source / "misc").rmdir()
        (self.source / "00_0").mkdir()
        with self.assertRaises(ValueError):
            build_world(self.source, self.output, "test-city", 256.0)

    def test_rejects_output_inside_source(self) -> None:
        with self.assertRaises(ValueError):
            build_world(
                self.source,
                self.source / "generated",
                "test-city",
                256.0,
            )

    def test_rejects_symlinks(self) -> None:
        target = self.source / "0_0" / "roads.dat"
        link = self.source / "0_0" / "link.dat"
        try:
            os.symlink(target, link)
        except (OSError, NotImplementedError):
            self.skipTest("symlinks are not available")
        with self.assertRaises(ValueError):
            build_world(self.source, self.output, "test-city", 256.0)

    def test_rejects_unsafe_asset_paths(self) -> None:
        for invalid in ("../outside.txt", "/absolute/file", "a/../../b", "a\\\\b"):
            with self.subTest(invalid=invalid):
                with self.assertRaises(ValueError):
                    _validate_relative_path(invalid)


if __name__ == "__main__":
    unittest.main()
