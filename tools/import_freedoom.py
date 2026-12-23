"""Imports the Freedoom art listed in assets/freedoom-manifest.json into assets/freedoom/.

  textures/<name>_albedo.png   walls (assembled from their patches) and flats; skies are <name>.png
  sprites/<actor>_albedo.png   every frame of an actor packed into one atlas
  sprites/<actor>.json         where each frame is in the atlas (see import_actor)
  graphics/<name>.png          HUD digits, icons and menu backgrounds
  graphics/stcfn.png, .json    Doom's small font in one texture (see import_font), and
  graphics/sttnum.png, .json   the status bar's big digits
  COPYING.adoc, CREDITS        Freedoom's license asks us to ship these with the art

Everything is converted from Doom's 256-color palette to RGBA. The outputs are committed, so only
someone changing the manifest runs this. It deletes the old outputs (including the generated maps
of make_pbr_maps.py), so always run all three, from the project root (needs Pillow and NumPy):

  git submodule update --init
  python3 tools/import_freedoom.py
  python3 tools/make_pbr_maps.py
  python3 tools/sprite_to_mesh.py
"""
import json
import re
import shutil
import sys
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
FREEDOOM = ROOT / "third_party/freedoom"
OUT = ROOT / "assets/freedoom"
PADDING = 4  # empty pixels between atlas frames, so small mipmaps don't mix neighbors


def read_config_lines(path):
    """The lines of a Freedoom config file, without comments. They use C's #ifdef to pick between
    game versions; nothing is defined here, which gives the Doom 2 version of every texture."""
    active = [True]
    for line in path.read_text().splitlines():
        line = line.split(";")[0].strip()
        if line.startswith("#"):
            word = line[1:].split()[0]
            if word == "ifdef": active.append(False)
            elif word == "ifndef": active.append(True)
            elif word == "else": active[-1] = not active[-1]
            elif word == "endif": active.pop()
        elif line and all(active):
            yield line


def read_wall_definitions():
    """textures.cfg -> { name: (width, height, [(patch, x, y), ...]) }"""
    walls = {}
    for line in read_config_lines(FREEDOOM / "lumps/textures/textures.cfg"):
        words = line.split()
        if words[0] == "*":
            patches.append((words[1], int(words[2]), int(words[3])))
        else:
            patches = []
            walls[words[0]] = (int(words[1]), int(words[2]), patches)
    return walls


def read_sprite_offsets():
    """buildcfg.txt -> { "POSSA1": (22, 53), ... }: the pixel of each sprite that sits on the
    entity's origin (between the feet), counted from the image's top-left corner."""
    offsets = {}
    in_sprites = False
    for line in read_config_lines(FREEDOOM / "buildcfg.txt"):
        if line.startswith("["):
            in_sprites = line.lower() == "[sprites]"
        elif in_sprites:
            words = line.split()
            if len(words) >= 3: offsets[words[0].upper()] = (int(words[1]), int(words[2]))
    return offsets


def load(folder, name):
    return Image.open(FREEDOOM / folder / f"{name.lower()}.png").convert("RGBA")


def fill_transparent_colors(image):
    """Spreads the edge colors into the transparent pixels around them (alpha stays 0).
    Mipmaps average neighbors, so black transparent pixels would give far sprites a dark outline."""
    pixels = np.asarray(image).astype(np.float32)
    color, known = pixels[..., :3].copy(), pixels[..., 3] > 0
    color[~known] = 0
    for _ in range(2 * PADDING):
        total, count = np.zeros_like(color), np.zeros(known.shape, np.float32)
        for shift, axis in ((1, 0), (-1, 0), (1, 1), (-1, 1)):
            neighbor = np.roll(known, shift, axis)
            total += np.roll(color, shift, axis) * neighbor[..., None]
            count += neighbor
        new = ~known & (count > 0)
        color[new] = total[new] / count[new][:, None]
        known = known | new
    return Image.fromarray(np.dstack([color, pixels[..., 3]]).round().astype(np.uint8))


def import_font(name, letters):
    """Puts the pictures of a font's letters ({ letter: graphic }) in rows of 16.
    They are red; made white here, so the game can draw them in any color."""
    letters = {letter: load("graphics", graphic) for letter, graphic in letters.items()}
    cell = max(max(image.size) for image in letters.values()) + 3
    height = max(image.height for image in letters.values())
    atlas = Image.new("RGBA", (16 * cell, (len(letters) + 15) // 16 * cell))
    glyphs = {}
    for i, (letter, image) in enumerate(letters.items()):
        pixels = np.asarray(image).astype(np.float32)
        brightness = pixels[..., :3].max(-1)
        white = np.dstack([brightness * 255 / brightness.max()] * 3 + [pixels[..., 3]]).round().astype(np.uint8)
        x, y = i % 16 * cell, i // 16 * cell
        atlas.paste(Image.fromarray(white), (x, y))
        glyphs[letter] = {"width": image.width, "uv": [x / atlas.width, 1 - (y + height) / atlas.height,
                                                       (x + image.width) / atlas.width, 1 - y / atlas.height]}
    atlas.save(OUT / f"graphics/{name}.png")
    description = {"texture": f"freedoom/graphics/{name}.png", "height": height, "spaceWidth": 4, "glyphs": glyphs}
    (OUT / f"graphics/{name}.json").write_text(json.dumps(description, indent=1) + "\n")


def import_wall(name, definitions):
    width, height, patches = definitions[name]
    wall = Image.new("RGBA", (width, height))
    for patch, x, y in patches:
        image = load("patches", patch)
        wall.paste(image, (x, y), image)  # the image is its own mask: transparent pixels keep what's below
    return wall


def pack(images, width):
    """Shelf packing: places the images left to right, starting a new row when one is full.
    Returns each image's position and the total height, or None if an image is too wide."""
    positions, x, y, row_height = {}, PADDING, PADDING, 0
    for key in sorted(images, key=lambda key: -images[key].height):
        image = images[key]
        if image.width + 2 * PADDING > width: return None
        if x + image.width + PADDING > width:
            x, y, row_height = PADDING, y + row_height + PADDING, 0
        positions[key] = (x, y)
        x += image.width + PADDING
        row_height = max(row_height, image.height)
    return positions, y + row_height + PADDING


def import_actor(actor, offsets):
    """Packs an actor's frames into an atlas and describes them:

      { "size": [512, 512], "frames": { "A": [ view, ... ], "H": [ view ] } }

    A frame has 8 views (seen from the front, then every 45 degrees around the actor) or a single
    one that is used from everywhere. A view is
      "uv":     [left, bottom, right, top] in the atlas, with v = 0 at the BOTTOM (as OpenGL)
      "size":   [width, height] in pixels
      "offset": [x, y] of the actor's origin, in pixels from the frame's top-left corner
      "mirror": true = draw it flipped left-right (x of the offset is still for the unflipped image)
    """
    # File names are ACTOR + frame letter + rotation, e.g. possa1. Rotation 0 = seen from everywhere.
    # A second pair means the same image, flipped, is another view: trooa2a8.
    images, views = {}, {}
    pattern = re.compile(actor.lower() + r"([a-z\[\]\\])([0-8])(?:([a-z\[\]\\])([0-8]))?$")
    for path in sorted((FREEDOOM / "sprites").glob(actor.lower() + "*.png")):
        match = pattern.match(path.stem)
        if not match: continue
        images[path.stem] = load("sprites", path.stem)
        frame, rotation, mirrored_frame, mirrored_rotation = match.groups()
        views[frame.upper(), int(rotation)] = (path.stem, False)
        if mirrored_frame: views[mirrored_frame.upper(), int(mirrored_rotation)] = (path.stem, True)
    if not images: sys.exit(f"Freedoom has no sprites for actor {actor}")

    # The smallest power-of-two width that gives an atlas no taller than it is wide
    width = 32
    while not (packed := pack(images, width)) or packed[1] > width: width *= 2
    positions, height = packed
    atlas = Image.new("RGBA", (width, height))
    for key, position in positions.items(): atlas.paste(images[key], position)

    def describe(key, mirror):
        (x, y), (w, h) = positions[key], images[key].size
        if key.upper() not in offsets: sys.exit(f"{key} has no offset in buildcfg.txt")
        return {"uv": [x / width, 1 - (y + h) / height, (x + w) / width, 1 - y / height],
                "size": [w, h], "offset": list(offsets[key.upper()]), "mirror": mirror}

    frames = {}
    for letter in sorted({letter for letter, _ in views}):
        rotations = [0] if (letter, 0) in views else range(1, 9)
        missing = [r for r in rotations if (letter, r) not in views]
        if missing: sys.exit(f"{actor} frame {letter} has no rotation {missing}")
        frames[letter] = [describe(*views[letter, r]) for r in rotations]
    return atlas, {"size": [width, height], "frames": frames}


def main():
    if not (FREEDOOM / "sprites").is_dir():
        sys.exit("third_party/freedoom is empty: run git submodule update --init")
    manifest = json.loads((ROOT / "assets/freedoom-manifest.json").read_text())

    for folder in ("textures", "sprites", "graphics"):
        shutil.rmtree(OUT / folder, ignore_errors=True)
        (OUT / folder).mkdir(parents=True)

    definitions = read_wall_definitions()
    for name in manifest["walls"]:
        fill_transparent_colors(import_wall(name, definitions)).save(OUT / f"textures/{name.lower()}_albedo.png")
    for name in manifest["flats"]:
        load("flats", name).save(OUT / f"textures/{name.lower()}_albedo.png")
    for name in manifest["skies"]:
        import_wall(name, definitions).save(OUT / f"textures/{name.lower()}.png")

    offsets = read_sprite_offsets()
    for actor in manifest["actors"]:
        atlas, description = import_actor(actor, offsets)
        fill_transparent_colors(atlas).save(OUT / f"sprites/{actor.lower()}_albedo.png")
        (OUT / f"sprites/{actor.lower()}.json").write_text(json.dumps(description, indent=1) + "\n")

    for name in manifest["graphics"]:
        load("graphics", name).save(OUT / f"graphics/{name.lower()}.png")

    # Doom's small font: the number in a graphic's name is the letter's ASCII code
    import_font("stcfn", {chr(code): f"stcfn{code:03d}" for code in range(33, 96)})
    # The status bar's big digits
    import_font("sttnum", {**{str(digit): f"sttnum{digit}" for digit in range(10)}, "%": "sttprcnt"})

    for name in ("COPYING.adoc", "CREDITS"): shutil.copyfile(FREEDOOM / name, OUT / name)
    print(f"Imported {len(manifest['walls'])} walls, {len(manifest['flats'])} flats, {len(manifest['skies'])} skies, "
          f"{len(manifest['actors'])} actors, {len(manifest['graphics'])} graphics. Now run make_pbr_maps.py and sprite_to_mesh.py")


if __name__ == "__main__":
    main()
