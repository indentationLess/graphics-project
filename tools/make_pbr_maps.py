"""Guesses the lighting maps Freedoom doesn't have, from the colors of each imported texture.

For every <name>_albedo.png made by tools/import_freedoom.py it writes, next to it:
  <name>_roughness.png  the material class's roughness, higher where the surface is uneven
  <name>_specular.png   the class's specular, lower in the dark gaps
  <name>_ao.png         darker where a pixel is darker than its surroundings (grooves, mortar)
  <name>_emissive.png   the pixels that glow; only for textures with "emissive" in the manifest
and assets/freedoom/materials.json: the texture entries and one lit material per texture, which
scenes load with  "assets": { "include": ["freedoom/materials.json"] }.

The classes, and which texture belongs to which, are in assets/freedoom-manifest.json.
A hand-painted assets/textures/overrides/<name>_<map>.png replaces a generated map.

Usage (from anywhere, after import_freedoom.py; needs NumPy and Pillow): python3 tools/make_pbr_maps.py
"""
import json
import shutil
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets/freedoom"
OVERRIDES = ROOT / "assets/textures/overrides"


def blur(values, mask, sigma=2.5):
    """Gaussian blur that ignores transparent pixels (mask 0). It wraps around the edges,
    because the textures repeat."""
    radius = int(3 * sigma)
    def blur_1d(a, axis):
        return sum(np.exp(-0.5 * (i / sigma) ** 2) * np.roll(a, i, axis) for i in range(-radius, radius + 1))
    total = blur_1d(blur_1d(values * mask, 0), 1)
    weight = blur_1d(blur_1d(mask, 0), 1)
    return total / np.maximum(weight, 1e-6)


def make_maps(albedo, material_class):
    """albedo: float RGBA in 0..1. Returns the roughness, specular and AO maps."""
    mask = (albedo[..., 3] > 0.5).astype(float)
    luminance = albedo[..., :3] @ [0.299, 0.587, 0.114]
    # 1 = as bright as the texture's brightest areas, so dark textures get highlights too
    brightness = np.clip(luminance / max(np.percentile(luminance[mask > 0], 95), 0.05), 0, 1)

    average = blur(brightness, mask)
    unevenness = np.sqrt(np.maximum(blur(brightness ** 2, mask) - average ** 2, 0))
    bumpy = np.clip(unevenness / 0.25, 0, 1)

    roughness = material_class["roughness"] + 0.25 * bumpy - 0.15 * average * (1 - bumpy)
    specular = material_class["specular"] * brightness
    ao = 1 - 1.5 * (average - brightness)  # above 1 for bright pixels: clipped when saving
    return {"roughness": np.clip(roughness, 0.05, 1), "specular": specular, "ao": np.clip(ao, 0.2, 1)}


def make_emissive(albedo, rule):
    """Keeps the pixels that pass every test of the manifest's rule, blacks out the rest."""
    color = albedo[..., :3]
    value, lowest = color.max(-1), color.min(-1)
    saturation = (value - lowest) / np.maximum(value, 1e-6)
    glows = (albedo[..., 3] > 0.5) & (value >= rule.get("min_value", 0)) & (saturation >= rule.get("min_saturation", 0))
    if "hue" in rule:  # in degrees: 0 red, 120 green, 240 blue
        hue = np.asarray(Image.fromarray((color * 255).round().astype(np.uint8)).convert("HSV"))[..., 0] * (360.0 / 255.0)
        glows &= (hue >= rule["hue"][0]) & (hue <= rule["hue"][1])
    if not glows.any(): sys.exit(f"The emissive rule {rule} keeps no pixels")
    return color * glows[..., None]


def find_class(name, entry, manifest):
    """The entry's own "class", or the one of the longest prefix its name starts with"""
    if "class" in entry: return entry["class"]
    prefixes = [prefix for prefix in manifest["class_prefixes"] if name.startswith(prefix)]
    if not prefixes: sys.exit(f"{name} matches no class prefix: give it a \"class\" in the manifest")
    return manifest["class_prefixes"][max(prefixes, key=len)]


def main():
    manifest = json.loads((ROOT / "assets/freedoom-manifest.json").read_text())
    textures, materials, sprites = {}, {}, {}

    entries = [("textures", name, entry) for group in ("walls", "flats") for name, entry in manifest[group].items()]
    entries += [("sprites", name, entry) for name, entry in manifest["actors"].items()]
    for folder, name, entry in entries:
        material_class = manifest["classes"][find_class(name, entry, manifest)]
        name = name.lower()
        if name in materials: sys.exit(f"{name} is in the manifest twice")
        albedo = np.asarray(Image.open(OUT / folder / f"{name}_albedo.png").convert("RGBA")) / 255.0

        maps = make_maps(albedo, material_class)
        if "emissive" in entry: maps["emissive"] = make_emissive(albedo, entry["emissive"])
        for map_name in ("roughness", "specular", "ao", "emissive"):
            path = OUT / folder / f"{name}_{map_name}.png"
            override = OVERRIDES / path.name
            if override.exists():
                shutil.copyfile(override, path)
                maps[map_name] = None  # so the material below lists it
            elif map_name in maps:
                Image.fromarray((maps[map_name] * 255).round().astype(np.uint8)).save(path)

        material = {"type": "lit", "shader": "lit", "sampler": "pixel", "albedo": f"{name}_albedo"}
        if folder == "sprites" and name.upper() not in manifest["meshes"]:
            # Drawn as a flat animated sprite, not as an extruded model
            material["shader"] = "sprite"
            sprites[name] = f"freedoom/sprites/{name}.json"
        for map_name, key in (("specular", "specular"), ("roughness", "roughness"),
                              ("ao", "ambientOcclusion"), ("emissive", "emissive")):
            if map_name in maps: material[key] = f"{name}_{map_name}"
        for map_name in ("albedo", *maps): textures[f"{name}_{map_name}"] = f"freedoom/{folder}/{name}_{map_name}.png"
        if folder == "sprites": material["alphaThreshold"] = 0.5
        # Sprites are flat and may be mirrored, so both of their sides are drawn
        material["pipelineState"] = {"faceCulling": {"enabled": folder != "sprites"}, "depthTesting": {"enabled": True}}
        materials[name] = material

    for name in manifest["skies"]: textures[name.lower()] = f"freedoom/textures/{name.lower()}.png"

    samplers = {"pixel": {"MAG_FILTER": "GL_NEAREST", "MIN_FILTER": "GL_NEAREST_MIPMAP_LINEAR",
                          "WRAP_S": "GL_REPEAT", "WRAP_T": "GL_REPEAT", "MAX_ANISOTROPY": 16}}
    block = {"samplers": samplers, "textures": textures, "sprites": sprites, "materials": materials}
    (OUT / "materials.json").write_text("// Generated by tools/make_pbr_maps.py: don't edit, change assets/freedoom-manifest.json\n"
                                        "// or override single settings in the scene that includes this file.\n"
                                        + json.dumps(block, indent=2) + "\n")
    print(f"Wrote the maps and materials of {len(materials)} textures")


if __name__ == "__main__":
    main()
