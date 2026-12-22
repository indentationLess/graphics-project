"""Converts the props in assets/models/panels-and-things.blend to files the game can load.

Our engine reads .obj files, and draws one mesh with one material. So for every model below:
  assets/models/<name>.obj            the mesh in meters, standing on y = 0 at the origin, facing +Z
  assets/textures/props/<name>_*.png  one texture with all the model's pictures side by side, made
                                      smaller to fit the pixel look, plus the lighting maps guessed
                                      by make_pbr_maps.py
and assets/models/props.json with their meshes, textures and materials, which scenes load with
  "assets": { "include": ["models/props.json"] }.

Blender itself is not needed: a .blend file describes its own data structures (the "DNA" block), so
this reads the meshes and the packed pictures directly. Modifiers (bevels) and text objects are not
converted. Only works for uncompressed files saved by Blender 3.0.

Usage (needs NumPy and Pillow): python3 tools/import_blend.py [file.blend]
"""
import io
import json
import re
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

from make_pbr_maps import make_maps

ROOT = Path(__file__).resolve().parent.parent
MODELS, TEXTURES = ROOT / "assets/models", ROOT / "assets/textures/props"

# Object in the .blend file -> our name, its width in meters, the width of its pictures in pixels
PROPS = {
    "audio-panel": ("audio_rack", 1.7, 192),
    "server-rack": ("server", 1.4, 192),
    "radio-panel": ("radio", 0.5, 96),
    "psu": ("power_supply", 0.4, 64),
    "keyboard": ("keyboard", 0.7, 128),
}
SURFACE = {"roughness": 0.5, "specular": 0.4}  # painted metal and plastic
SMOOTH_ANGLE = 30  # edges sharper than this many degrees stay sharp
PADDING = 4        # pixels around each picture, so small mipmaps don't mix neighbors


class BlendFile:
    FORMATS = {"float": "f", "int": "i", "short": "h", "char": "b", "uchar": "B", "double": "d"}

    def __init__(self, path):
        self.data = path.read_bytes()
        if not self.data.startswith(b"BLENDER-v300"):
            sys.exit(f"{path} is not an uncompressed file saved by 64-bit Blender 3.0")
        # The file is a list of blocks: raw memory that Blender wrote with its old address, which
        # is how pointers inside other blocks find it
        self.blocks, self.by_address, offset = [], {}, 12
        while True:
            code, size, address, struct_index, count = struct.unpack_from("<4siQii", self.data, offset)
            offset += 24
            block = {"code": code.rstrip(b"\0").decode("latin1"), "offset": offset, "size": size,
                     "struct": struct_index, "count": count}
            self.blocks.append(block)
            self.by_address[address] = block
            if block["code"] == "DNA1": self.read_dna(offset)
            if block["code"] == "ENDB": break
            offset += size

    def read_dna(self, start):
        """The names, sizes and fields of every C struct in the file"""
        def align(offset): return start + ((offset - start + 3) & ~3)
        def strings(offset):
            count, = struct.unpack_from("<i", self.data, offset)
            offset += 4
            result = []
            for _ in range(count):
                end = self.data.index(b"\0", offset)
                result.append(self.data[offset:end].decode("latin1"))
                offset = end + 1
            return result, align(offset)

        names, offset = strings(start + 8)
        types, offset = strings(offset + 4)
        lengths = struct.unpack_from(f"<{len(types)}H", self.data, offset + 4)
        offset = align(offset + 4 + 2 * len(types)) + 4
        count, = struct.unpack_from("<i", self.data, offset)
        offset += 4
        self.structs = []
        for _ in range(count):
            type_index, field_count = struct.unpack_from("<HH", self.data, offset)
            offset += 4
            fields, position = {}, 0
            for _ in range(field_count):
                field_type, name_index = struct.unpack_from("<HH", self.data, offset)
                offset += 4
                name = names[name_index]
                array = int(np.prod([int(n) for n in re.findall(r"\[(\d+)\]", name)] or [1]))
                pointer = "*" in name
                fields[re.sub(r"\[.*|[*()]", "", name)] = (types[field_type], pointer, array, position)
                position += (8 if pointer else lengths[field_type]) * array
            self.structs.append({"name": types[type_index], "size": lengths[type_index], "fields": fields})
        self.structs_by_name = {s["name"]: s for s in self.structs}

    def items(self, address):
        """The structs a pointer points at, as (offset, struct)"""
        block = self.by_address.get(address) if address else None
        if not block: return []
        kind = self.structs[block["struct"]]
        return [(block["offset"] + i * kind["size"], kind) for i in range(block["count"])]

    def get(self, item, path):
        """A field's value, e.g. get(object, "id.name")"""
        offset, kind = item
        for name in path.split("."):
            field_type, pointer, array, position = kind["fields"][name]
            offset += position
            kind = self.structs_by_name.get(field_type)
        if pointer: values = struct.unpack_from(f"<{array}Q", self.data, offset)
        elif field_type == "char" and array > 1:
            return self.data[offset:offset + array].split(b"\0")[0].decode("latin1")
        else: values = struct.unpack_from(f"<{array}{self.FORMATS[field_type]}", self.data, offset)
        return values if array > 1 else values[0]

    def linked(self, address):
        """A linked list, following each item's "next" """
        while address:
            item = self.items(address)[0]
            yield item
            address = self.get(item, "next")

    def all(self, code):
        return [(b["offset"], self.structs[b["struct"]]) for b in self.blocks if b["code"] == code]


def read_picture(blend, image):
    """Decodes the picture file that is packed inside the .blend"""
    link = next(blend.linked(blend.get(image, "packedfiles.first")))
    packed = blend.items(blend.get(link, "packedfile"))[0]
    start = blend.by_address[blend.get(packed, "data")]["offset"]
    return Image.open(io.BytesIO(blend.data[start:start + blend.get(packed, "size")])).convert("RGB")


def read_material(blend, address):
    """Returns the picture a material uses and whether it glows"""
    material = blend.items(address)[0]
    name = blend.get(material, "id.name")[2:]
    tree = blend.items(blend.get(material, "nodetree"))[0]
    for node in blend.linked(blend.get(tree, "nodes.first")):
        pointed = blend.items(blend.get(node, "id"))
        if pointed and pointed[0][1]["name"] == "Image":
            return pointed[0], "emissive" in name or "display" in name
    sys.exit(f"Material {name} has no picture")


def smooth_normals(positions, faces):
    """One normal per face corner: the average of the faces around that vertex that are at most
    SMOOTH_ANGLE apart, so round knobs look round and boxes keep their edges"""
    face_normals = np.zeros((len(faces), 3))
    around = [[] for _ in positions]
    for i, face in enumerate(faces):
        points = positions[face]
        # Newell's method: works for polygons with any number of corners. Its length is twice the area.
        face_normals[i] = np.cross(points, np.roll(points, -1, 0)).sum(0)
        for vertex in face: around[vertex].append(i)
    unit = face_normals / np.maximum(np.linalg.norm(face_normals, axis=1, keepdims=True), 1e-12)
    limit = np.cos(np.radians(SMOOTH_ANGLE))
    result = []
    for i, face in enumerate(faces):
        for vertex in face:
            neighbors = around[vertex]
            close = unit[neighbors] @ unit[i] >= limit
            normal = face_normals[neighbors][close].sum(0) if close.any() else unit[i]
            result.append(normal / max(np.linalg.norm(normal), 1e-12))
    return np.array(result)


def rotation_matrix(angles):
    (cx, cy, cz), (sx, sy, sz) = np.cos(angles), np.sin(angles)
    x = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    y = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    z = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return z @ y @ x


def build_texture(tiles, width):
    """Puts the pictures side by side. A glowing copy of a picture is its own tile, so the emissive
    map can be black everywhere else. Returns the albedo, the emissive map and each tile's place."""
    small = [(picture.resize((width, round(width * picture.height / picture.width)), Image.LANCZOS), glows)
             for picture, glows in tiles]
    size = (sum(p.width + 2 * PADDING for p, _ in small), max(p.height for p, _ in small) + 2 * PADDING)
    albedo, emissive, places, x = Image.new("RGB", size), Image.new("RGB", size), [], 0
    for picture, glows in small:
        # The padding repeats the picture's edge pixels
        padded = Image.fromarray(np.pad(np.asarray(picture), ((PADDING, PADDING), (PADDING, PADDING), (0, 0)), "edge"))
        albedo.paste(padded, (x, 0))
        if glows: emissive.paste(padded, (x, 0))
        places.append((x + PADDING, PADDING, picture.width, picture.height))
        x += padded.width
    return albedo, emissive, places


def write_obj(path, source, positions, uvs, normals, faces):
    """Writes every different vertex, UV and normal once, and returns how many different corners
    there are (the engine needs one vertex for each, at most 65536)"""
    def unique(values, digits):
        return np.unique(np.round(values, digits) + 0.0, axis=0, return_inverse=True)
    (v, vi), (vt, ti), (vn, ni) = unique(positions, 5), unique(uvs, 5), unique(normals, 3)
    corners = np.column_stack([vi.ravel()[np.concatenate(faces)], ti.ravel(), ni.ravel()]) + 1
    lines = [f"# Generated by tools/import_blend.py from {source}"]
    lines += ["v {:g} {:g} {:g}".format(*p) for p in v]
    lines += ["vt {:g} {:g}".format(*p) for p in vt]
    lines += ["vn {:g} {:g} {:g}".format(*p) for p in vn]
    start = 0
    for face in faces:
        lines.append("f " + " ".join("{}/{}/{}".format(*c) for c in corners[start:start + len(face)]))
        start += len(face)
    path.write_text("\n".join(lines) + "\n")
    return len(np.unique(corners, axis=0))


def main():
    source = Path(sys.argv[1]) if len(sys.argv) > 1 else MODELS / "panels-and-things.blend"
    blend = BlendFile(source)
    TEXTURES.mkdir(parents=True, exist_ok=True)
    block = {"meshes": {}, "textures": {}, "materials": {}}

    objects = {blend.get(o, "id.name")[2:]: o for o in blend.all("OB")}
    for object_name, (name, width, picture_width) in PROPS.items():
        obj = objects[object_name]
        mesh = blend.items(blend.get(obj, "data"))[0]
        positions = np.array([blend.get(v, "co") for v in blend.items(blend.get(mesh, "mvert"))])
        loops = [blend.get(l, "v") for l in blend.items(blend.get(mesh, "mloop"))]
        uvs = np.array([blend.get(l, "uv") for l in blend.items(blend.get(mesh, "mloopuv"))])
        polygons = [(blend.get(p, "loopstart"), blend.get(p, "totloop"), blend.get(p, "mat_nr"))
                    for p in blend.items(blend.get(mesh, "mpoly"))]
        slots = blend.by_address[blend.get(mesh, "mat")]["offset"]
        materials = [read_material(blend, address) for address in
                     struct.unpack_from(f"<{blend.get(mesh, 'totcol')}Q", blend.data, slots)]

        # Blender: Z up, the front looks to -Y. The game: Y up, the front looks to +Z.
        positions = positions @ rotation_matrix(np.array(blend.get(obj, "rot"))).T
        positions = positions[:, [0, 2, 1]] * [1, 1, -1]
        low, high = positions.min(0), positions.max(0)
        origin = np.array([(low[0] + high[0]) / 2, low[1], (low[2] + high[2]) / 2])
        positions = (positions - origin) * width / (high[0] - low[0])

        # One tile per picture, and one more for its glowing parts
        keys = sorted({(image[0], glows) for image, glows in materials})
        pictures = {image[0]: read_picture(blend, image) for image, _ in materials}
        albedo, emissive, places = build_texture([(pictures[o], glows) for o, glows in keys], picture_width)

        faces, new_uvs = [], []
        for start, count, slot in polygons:
            faces.append(loops[start:start + count])
            x, y, w, h = places[keys.index((materials[slot][0][0], materials[slot][1]))]
            u, v = np.clip(uvs[start:start + count], 0, 1).T
            new_uvs.append(np.column_stack([(x + u * w) / albedo.width, 1 - (y + (1 - v) * h) / albedo.height]))
        count = write_obj(MODELS / f"{name}.obj", source.name, positions, np.concatenate(new_uvs),
                          smooth_normals(positions, faces), faces)
        if count > 65536: sys.exit(f"{name} has {count} vertices, more than the engine's 65536")

        pixels = np.dstack([np.asarray(albedo) / 255.0, np.ones(albedo.size[::-1])])
        maps = {"albedo": albedo}
        for map_name, values in make_maps(pixels, SURFACE).items():
            maps[map_name] = Image.fromarray((values * 255).round().astype(np.uint8))
        if emissive.getbbox(): maps["emissive"] = emissive
        material = {"type": "lit", "shader": "lit", "sampler": "pixel"}
        for map_name, picture in maps.items():
            picture.save(TEXTURES / f"{name}_{map_name}.png")
            block["textures"][f"{name}_{map_name}"] = f"textures/props/{name}_{map_name}.png"
            material["ambientOcclusion" if map_name == "ao" else map_name] = f"{name}_{map_name}"
        material["pipelineState"] = {"faceCulling": {"enabled": True}, "depthTesting": {"enabled": True}}
        block["meshes"][name] = f"models/{name}.obj"
        block["materials"][name] = material
        size = positions.max(0) - positions.min(0)
        print(f"{name}: {sum(len(f) - 2 for f in faces)} triangles, {count} vertices, "
              f"{size[0]:.2f} x {size[1]:.2f} x {size[2]:.2f} m, texture {albedo.width}x{albedo.height}")

    (MODELS / "props.json").write_text("// Generated by tools/import_blend.py. Needs the \"lit\" shader, and the \"pixel\" sampler of\n"
                                       "// freedoom/materials.json.\n" + json.dumps(block, indent=2) + "\n")


if __name__ == "__main__":
    main()
