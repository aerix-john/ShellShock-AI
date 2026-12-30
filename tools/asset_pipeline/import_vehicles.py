#!/usr/bin/env python3
"""Convert supported glTF 2.0 binary vehicle models into ShellShock mesh packages.

The importer intentionally supports one triangle-list primitive per GLB. It
preserves vertex positions, normals, UVs, generated tangents, PBR factors, and
embedded image payloads. Unsupported scene graphs or primitive layouts fail
with a clear message rather than silently dropping geometry.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import re
import struct
import sys
import tempfile
from pathlib import Path
from typing import Any

GLB_MAGIC = b"glTF"
GLB_VERSION = 2
JSON_CHUNK = 0x4E4F534A
BIN_CHUNK = 0x004E4942
MESH_MAGIC = b"SSMESH01"
MESH_VERSION = 1
MESH_HEADER = struct.Struct("<8sIII")
VERTEX = struct.Struct("<12f")
UINT32 = struct.Struct("<I")
MAX_MODEL_BYTES = 512 * 1024 * 1024
MAX_VERTICES = 5_000_000
MAX_INDICES = 30_000_000
_COMPONENT_FORMATS = {
    5121: ("B", 1),
    5123: ("H", 2),
    5125: ("I", 4),
    5126: ("f", 4),
}
_TYPE_COMPONENTS = {
    "SCALAR": 1,
    "VEC2": 2,
    "VEC3": 3,
    "VEC4": 4,
}


def _read_glb(path: Path) -> tuple[dict[str, Any], bytes]:
    size = path.stat().st_size
    if size < 20 or size > MAX_MODEL_BYTES:
        raise ValueError(f"{path.name}: GLB size is outside supported limits")
    data = path.read_bytes()
    magic, version, declared_length = struct.unpack_from("<4sII", data, 0)
    if magic != GLB_MAGIC or version != GLB_VERSION or declared_length != len(data):
        raise ValueError(f"{path.name}: invalid GLB header")

    offset = 12
    document = None
    binary = None
    while offset < len(data):
        if len(data) - offset < 8:
            raise ValueError(f"{path.name}: truncated GLB chunk header")
        chunk_length, chunk_type = struct.unpack_from("<II", data, offset)
        offset += 8
        if chunk_length > len(data) - offset:
            raise ValueError(f"{path.name}: GLB chunk exceeds file bounds")
        chunk = data[offset:offset + chunk_length]
        offset += chunk_length
        if chunk_type == JSON_CHUNK:
            if document is not None:
                raise ValueError(f"{path.name}: multiple JSON chunks")
            document = json.loads(chunk.rstrip(b"\x00 \t\r\n").decode("utf-8"))
        elif chunk_type == BIN_CHUNK:
            if binary is not None:
                raise ValueError(f"{path.name}: multiple binary chunks")
            binary = chunk

    if document is None or binary is None:
        raise ValueError(f"{path.name}: GLB requires JSON and BIN chunks")
    buffers = document.get("buffers", [])
    if len(buffers) != 1 or buffers[0].get("uri") is not None:
        raise ValueError(f"{path.name}: only one embedded GLB buffer is supported")
    if buffers[0].get("byteLength", 0) > len(binary):
        raise ValueError(f"{path.name}: embedded buffer is truncated")
    return document, binary


def _read_accessor(
    document: dict[str, Any],
    binary: bytes,
    accessor_index: int,
    expected_type: str,
) -> list[tuple[float, ...] | tuple[int, ...]]:
    accessors = document.get("accessors", [])
    views = document.get("bufferViews", [])
    if accessor_index < 0 or accessor_index >= len(accessors):
        raise ValueError("accessor index is outside the document")
    accessor = accessors[accessor_index]
    if accessor.get("sparse"):
        raise ValueError("sparse glTF accessors are not supported")
    if accessor.get("type") != expected_type:
        raise ValueError(f"expected {expected_type} accessor")
    component_type = accessor.get("componentType")
    if component_type not in _COMPONENT_FORMATS:
        raise ValueError("unsupported glTF accessor component type")
    component_format, component_size = _COMPONENT_FORMATS[component_type]
    components = _TYPE_COMPONENTS[expected_type]
    count = accessor.get("count")
    if not isinstance(count, int) or count <= 0:
        raise ValueError("accessor count must be positive")
    if count > (MAX_VERTICES if expected_type != "SCALAR" else MAX_INDICES):
        raise ValueError("accessor exceeds configured element limit")
    view_index = accessor.get("bufferView")
    if not isinstance(view_index, int) or not 0 <= view_index < len(views):
        raise ValueError("accessor has no valid buffer view")
    view = views[view_index]
    if view.get("buffer", 0) != 0:
        raise ValueError("only buffer 0 is supported")
    view_offset = view.get("byteOffset", 0)
    accessor_offset = accessor.get("byteOffset", 0)
    stride = view.get("byteStride", component_size * components)
    element_size = component_size * components
    if stride < element_size or stride % component_size != 0:
        raise ValueError("accessor has an invalid byte stride")
    start = view_offset + accessor_offset
    view_end = view_offset + view.get("byteLength", 0)
    last_end = start + (count - 1) * stride + element_size
    if start < view_offset or last_end > view_end or view_end > len(binary):
        raise ValueError("accessor data exceeds its buffer view")
    fmt = "<" + component_format * components
    result = []
    for index in range(count):
        result.append(struct.unpack_from(fmt, binary, start + index * stride))
    return result


def _generate_tangents(
    positions: list[tuple[float, ...]],
    normals: list[tuple[float, ...]],
    texcoords: list[tuple[float, ...]],
    indices: list[int],
) -> list[tuple[float, float, float, float]]:
    accum_t = [[0.0, 0.0, 0.0] for _ in positions]
    accum_b = [[0.0, 0.0, 0.0] for _ in positions]
    for index in range(0, len(indices), 3):
        i0, i1, i2 = indices[index:index + 3]
        p0, p1, p2 = positions[i0], positions[i1], positions[i2]
        uv0, uv1, uv2 = texcoords[i0], texcoords[i1], texcoords[i2]
        e1 = tuple(p1[axis] - p0[axis] for axis in range(3))
        e2 = tuple(p2[axis] - p0[axis] for axis in range(3))
        du1, dv1 = uv1[0] - uv0[0], uv1[1] - uv0[1]
        du2, dv2 = uv2[0] - uv0[0], uv2[1] - uv0[1]
        determinant = du1 * dv2 - du2 * dv1
        if abs(determinant) <= 1.0e-12:
            continue
        inverse = 1.0 / determinant
        tangent = tuple((e1[a] * dv2 - e2[a] * dv1) * inverse for a in range(3))
        bitangent = tuple((e2[a] * du1 - e1[a] * du2) * inverse for a in range(3))
        for vertex_index in (i0, i1, i2):
            for axis in range(3):
                accum_t[vertex_index][axis] += tangent[axis]
                accum_b[vertex_index][axis] += bitangent[axis]

    result = []
    for index, normal in enumerate(normals):
        n = tuple(float(v) for v in normal)
        t = accum_t[index]
        projection = sum(n[a] * t[a] for a in range(3))
        t = tuple(t[a] - n[a] * projection for a in range(3))
        length = math.sqrt(sum(value * value for value in t))
        if length <= 1.0e-10:
            fallback = (1.0, 0.0, 0.0) if abs(n[0]) < 0.8 else (0.0, 0.0, 1.0)
            projection = sum(n[a] * fallback[a] for a in range(3))
            t = tuple(fallback[a] - n[a] * projection for a in range(3))
            length = math.sqrt(sum(value * value for value in t))
        t = tuple(value / length for value in t)
        cross = (
            n[1] * t[2] - n[2] * t[1],
            n[2] * t[0] - n[0] * t[2],
            n[0] * t[1] - n[1] * t[0],
        )
        handedness = -1.0 if sum(cross[a] * accum_b[index][a] for a in range(3)) < 0 else 1.0
        result.append((t[0], t[1], t[2], handedness))
    return result


def _safe_image_name(name: str, index: int, mime: str) -> str:
    stem = re.sub(r"[^a-zA-Z0-9_-]+", "_", name).strip("_") or f"image_{index}"
    extension = {"image/jpeg": ".jpg", "image/png": ".png", "image/webp": ".webp"}.get(mime)
    if extension is None:
        raise ValueError(f"unsupported embedded image MIME type: {mime}")
    return stem + extension


def convert_glb(source: Path, destination: Path) -> dict[str, Any]:
    document, binary = _read_glb(source)
    meshes = document.get("meshes", [])
    nodes = document.get("nodes", [])
    if len(meshes) != 1 or len(nodes) != 1 or nodes[0].get("mesh") != 0:
        raise ValueError(f"{source.name}: expected one mesh attached to one node")
    if any(key in nodes[0] for key in ("matrix", "translation", "rotation", "scale")):
        raise ValueError(f"{source.name}: node transforms must be baked into the mesh")
    primitives = meshes[0].get("primitives", [])
    if len(primitives) != 1:
        raise ValueError(f"{source.name}: expected one mesh primitive")
    primitive = primitives[0]
    if primitive.get("mode", 4) != 4 or "indices" not in primitive:
        raise ValueError(f"{source.name}: only indexed triangle lists are supported")
    attributes = primitive.get("attributes", {})
    if not all(key in attributes for key in ("POSITION", "NORMAL", "TEXCOORD_0")):
        raise ValueError(f"{source.name}: POSITION, NORMAL and TEXCOORD_0 are required")

    positions = _read_accessor(document, binary, attributes["POSITION"], "VEC3")
    normals = _read_accessor(document, binary, attributes["NORMAL"], "VEC3")
    texcoords = _read_accessor(document, binary, attributes["TEXCOORD_0"], "VEC2")
    raw_indices = _read_accessor(document, binary, primitive["indices"], "SCALAR")
    if not (len(positions) == len(normals) == len(texcoords)):
        raise ValueError(f"{source.name}: vertex attribute counts do not match")
    if len(raw_indices) % 3:
        raise ValueError(f"{source.name}: triangle index count is not divisible by 3")
    indices = [int(item[0]) for item in raw_indices]
    if not indices or max(indices) >= len(positions):
        raise ValueError(f"{source.name}: mesh indices are empty or out of range")
    for values in (positions, normals, texcoords):
        if any(not math.isfinite(float(component)) for item in values for component in item):
            raise ValueError(f"{source.name}: mesh contains non-finite attributes")

    tangents = _generate_tangents(positions, normals, texcoords, indices)
    minimum = [min(vertex[axis] for vertex in positions) for axis in range(3)]
    maximum = [max(vertex[axis] for vertex in positions) for axis in range(3)]
    mesh_bytes = bytearray(MESH_HEADER.pack(
        MESH_MAGIC, MESH_VERSION, len(positions), len(indices)
    ))
    for index, position in enumerate(positions):
        tangent = tangents[index]
        vertex = (
            *map(float, position),
            *map(float, normals[index]),
            tangent[0], tangent[1], tangent[2],
            *map(float, texcoords[index]),
            tangent[3],
        )
        mesh_bytes.extend(VERTEX.pack(*vertex))
    for index in indices:
        mesh_bytes.extend(UINT32.pack(index))

    destination.mkdir(parents=True, exist_ok=True)
    _atomic_write(destination / "vehicle.ssmesh", bytes(mesh_bytes))

    images_out = []
    views = document.get("bufferViews", [])
    textures = document.get("textures", [])
    for image_index, image in enumerate(document.get("images", [])):
        view_index = image.get("bufferView")
        if not isinstance(view_index, int) or not 0 <= view_index < len(views):
            raise ValueError(f"{source.name}: external or invalid image is not supported")
        view = views[view_index]
        start = view.get("byteOffset", 0)
        end = start + view.get("byteLength", 0)
        if start < 0 or end > len(binary) or end < start:
            raise ValueError(f"{source.name}: embedded image exceeds buffer bounds")
        mime = image.get("mimeType", "")
        image_name = _safe_image_name(image.get("name", ""), image_index, mime)
        image_path = destination / "textures" / image_name
        _atomic_write(image_path, binary[start:end])
        images_out.append({
            "index": image_index,
            "name": image.get("name", image_name),
            "file": f"textures/{image_name}",
            "mime_type": mime,
        })

    material = {}
    material_index = primitive.get("material")
    materials = document.get("materials", [])
    if material_index is not None:
        if not isinstance(material_index, int) or not 0 <= material_index < len(materials):
            raise ValueError(f"{source.name}: primitive material index is invalid")
        material = materials[material_index]
    pbr = material.get("pbrMetallicRoughness", {})
    def texture_binding(info: Any) -> dict[str, Any] | None:
        if not isinstance(info, dict):
            return None
        texture_index = info.get("index")
        if not isinstance(texture_index, int) or not 0 <= texture_index < len(textures):
            raise ValueError(f"{source.name}: material texture reference is invalid")
        image_index = textures[texture_index].get("source")
        if not isinstance(image_index, int) or not 0 <= image_index < len(images_out):
            raise ValueError(f"{source.name}: texture has no supported embedded image")
        return {
            "texture_index": texture_index,
            "image_index": image_index,
            "file": images_out[image_index]["file"],
        }

    material_out = {
        "name": material.get("name", source.stem),
        "base_color_factor": pbr.get("baseColorFactor", [1.0, 1.0, 1.0, 1.0]),
        "metallic_factor": pbr.get("metallicFactor", 1.0),
        "roughness_factor": pbr.get("roughnessFactor", 1.0),
        "base_color_texture": texture_binding(pbr.get("baseColorTexture")),
        "metallic_roughness_texture": texture_binding(pbr.get("metallicRoughnessTexture")),
        "normal_texture": texture_binding(material.get("normalTexture")),
        "occlusion_texture": texture_binding(material.get("occlusionTexture")),
        "emissive_texture": texture_binding(material.get("emissiveTexture")),
        "images": images_out,
    }
    _atomic_write(
        destination / "material.json",
        (json.dumps(material_out, ensure_ascii=False, sort_keys=True, indent=2) + "\n").encode("utf-8"),
    )

    return {
        "id": source.stem,
        "display_name": source.stem.replace("-", " ").replace("_", " ").title(),
        "source_file": source.name,
        "mesh_file": "vehicle.ssmesh",
        "material_file": "material.json",
        "vertex_count": len(positions),
        "triangle_count": len(indices) // 3,
        "bounds": {"minimum": minimum, "maximum": maximum},
        "suggested_visual_scale": 2.2,
        "license_status": "user_supplied_license_not_included",
    }


def _atomic_write(path: Path, payload: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="wb", dir=path.parent, prefix=path.name + ".", suffix=".tmp", delete=False
        ) as output:
            temporary = output.name
            output.write(payload)
            output.flush()
            os.fsync(output.fileno())
        os.replace(temporary, path)
        temporary = None
    finally:
        if temporary is not None:
            try:
                os.unlink(temporary)
            except FileNotFoundError:
                pass


def import_directory(source_directory: Path, output_directory: Path) -> Path:
    source = source_directory.resolve()
    output = output_directory.resolve()
    if not source.is_dir():
        raise ValueError(f"source directory does not exist: {source}")
    if output == source or source in output.parents:
        raise ValueError("output directory cannot be inside the source directory")
    files = sorted(source.glob("*.glb"), key=lambda path: path.name.lower())
    if not files:
        raise ValueError(f"no .glb vehicle sources found in {source}")
    if len(files) > 256:
        raise ValueError("vehicle source directory contains too many files")

    vehicles = []
    for file_path in files:
        vehicle_id = re.sub(r"[^a-zA-Z0-9_-]+", "-", file_path.stem).strip("-").lower()
        if not vehicle_id:
            raise ValueError(f"could not derive a safe vehicle ID from {file_path.name}")
        vehicles.append(convert_glb(file_path, output / vehicle_id))

    manifest = {
        "format": "ShellShockVehicleAssets",
        "format_version": 1,
        "mesh_format": "SSMESH01",
        "vehicles": vehicles,
    }
    output.mkdir(parents=True, exist_ok=True)
    manifest_path = output / "vehicles.json"
    _atomic_write(
        manifest_path,
        (json.dumps(manifest, ensure_ascii=False, sort_keys=True, indent=2) + "\n").encode("utf-8"),
    )
    return manifest_path


def main() -> int:
    parser = argparse.ArgumentParser(description="Import glTF 2.0 GLB vehicle models.")
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        manifest = import_directory(args.source, args.output)
    except (OSError, ValueError, json.JSONDecodeError, struct.error) as error:
        print(f"vehicle import failed: {error}", file=sys.stderr)
        return 2
    print(f"imported vehicles into {manifest.parent}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
