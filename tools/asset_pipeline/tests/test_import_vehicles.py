from __future__ import annotations

import json
import math
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from import_vehicles import MESH_HEADER, MESH_MAGIC, VERTEX, convert_glb, import_directory


def make_triangle_glb(path: Path) -> None:
    import struct

    positions = [
        (-1.0, 0.0, 0.0),
        (1.0, 0.0, 0.0),
        (0.0, 1.0, 0.0),
    ]
    normals = [(0.0, 0.0, 1.0)] * 3
    texcoords = [(0.0, 0.0), (1.0, 0.0), (0.5, 1.0)]
    indices = [0, 1, 2]
    chunks = [
        b"".join(struct.pack("<3f", *v) for v in positions),
        b"".join(struct.pack("<3f", *v) for v in normals),
        b"".join(struct.pack("<2f", *v) for v in texcoords),
        b"".join(struct.pack("<H", v) for v in indices),
    ]
    binary = bytearray()
    views = []
    for chunk in chunks:
        while len(binary) % 4:
            binary.append(0)
        offset = len(binary)
        binary.extend(chunk)
        views.append({"buffer": 0, "byteOffset": offset, "byteLength": len(chunk)})

    document = {
        "asset": {"version": "2.0"},
        "buffers": [{"byteLength": len(binary)}],
        "bufferViews": views,
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
            {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC3"},
            {"bufferView": 2, "componentType": 5126, "count": 3, "type": "VEC2"},
            {"bufferView": 3, "componentType": 5123, "count": 3, "type": "SCALAR"},
        ],
        "meshes": [{"primitives": [{
            "attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2},
            "indices": 3,
            "mode": 4,
        }]}],
        "nodes": [{"mesh": 0}],
        "scenes": [{"nodes": [0]}],
        "scene": 0,
    }
    json_chunk = json.dumps(document, separators=(",", ":")).encode("utf-8")
    json_chunk += b" " * ((4 - len(json_chunk) % 4) % 4)
    binary.extend(b"\x00" * ((4 - len(binary) % 4) % 4))
    total = 12 + 8 + len(json_chunk) + 8 + len(binary)
    with path.open("wb") as output:
        output.write(struct.pack("<4sII", b"glTF", 2, total))
        output.write(struct.pack("<II", len(json_chunk), 0x4E4F534A))
        output.write(json_chunk)
        output.write(struct.pack("<II", len(binary), 0x004E4942))
        output.write(binary)


class VehicleImporterTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.source = self.root / "source"
        self.output = self.root / "converted"
        self.source.mkdir()
        make_triangle_glb(self.source / "test-car.glb")

    def tearDown(self) -> None:
        self.temp.cleanup()

    def test_converts_triangle_mesh_to_shellshock_mesh_package(self) -> None:
        result = convert_glb(self.source / "test-car.glb", self.output / "test-car")
        mesh_path = self.output / "test-car" / "vehicle.ssmesh"
        self.assertEqual(result["vertex_count"], 3)
        self.assertEqual(result["triangle_count"], 1)
        mesh = mesh_path.read_bytes()
        magic, version, vertex_count, index_count = MESH_HEADER.unpack_from(mesh)
        self.assertEqual((magic, version, vertex_count, index_count), (MESH_MAGIC, 1, 3, 3))
        self.assertEqual(len(mesh), MESH_HEADER.size + 3 * VERTEX.size + 3 * 4)
        first_vertex = VERTEX.unpack_from(mesh, MESH_HEADER.size)
        self.assertTrue(all(math.isfinite(v) for v in first_vertex))

    def test_import_directory_creates_catalog_and_converted_asset(self) -> None:
        manifest_path = import_directory(self.source, self.output)
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        self.assertEqual(manifest["format"], "ShellShockVehicleAssets")
        self.assertEqual(len(manifest["vehicles"]), 1)
        self.assertTrue((self.output / "test-car" / "vehicle.ssmesh").is_file())

    def test_rejects_unsupported_scene_or_invalid_header(self) -> None:
        bad = self.source / "broken.glb"
        bad.write_bytes(b"not a GLB")
        with self.assertRaises(ValueError):
            convert_glb(bad, self.output / "broken")

    def test_rejects_output_inside_source(self) -> None:
        with self.assertRaises(ValueError):
            import_directory(self.source, self.source / "converted")


if __name__ == "__main__":
    unittest.main()
