"""Generates the 5-map tile texture set used by config/phase3-lighting.json to test LitMaterial.

Writes tiles_{albedo,specular,roughness,ao,emissive}.png (128x128, a 4x4 grid of tiles):
  albedo     two tile colors in a checkerboard, dark grout
  specular   tiles 0.5, grout almost none
  roughness  tile columns go from smooth (left) to rough (right), grout fully rough
  ao         dark grout, tile edges slightly darker (a bevel)
  emissive   a glowing cyan dot on the diagonal tiles, black elsewhere

Usage (from the project root; needs NumPy and Pillow):
  python3 tools/make_test_tiles.py [output folder, default assets/textures]
"""
import sys
import numpy as np
from PIL import Image
out = sys.argv[1] if len(sys.argv) > 1 else "assets/textures"
N, TILE, GROUT = 128, 32, 3
y, x = np.mgrid[0:N, 0:N]
lx, ly = x % TILE, y % TILE
col, row = x // TILE, y // TILE
grout = (lx < GROUT) | (ly < GROUT)
# distance from tile edge, for a bevel
edge = np.minimum(np.minimum(lx - GROUT, TILE - 1 - lx), np.minimum(ly - GROUT, TILE - 1 - ly)).clip(0, None)
rng = np.random.default_rng(7)
noise = rng.normal(0, 0.03, (N, N))

checker = (col + row) % 2 == 0
albedo = np.where(checker[..., None], [0.80, 0.78, 0.72], [0.45, 0.55, 0.70]) + noise[..., None]
albedo[grout] = [0.25, 0.24, 0.22]
spec = np.where(grout, 0.03, 0.5)
rough = np.where(grout, 1.0, 0.12 + col * 0.22)          # smooth on the left columns, rough on the right
ao = np.where(grout, 0.15, 0.55 + 0.45 * np.clip(edge / 4.0, 0, 1))
cx, cy = lx - (GROUT + TILE) / 2, ly - (GROUT + TILE) / 2
glow = ((col == row) & (cx * cx + cy * cy < 36))       # a glowing dot on the diagonal tiles
emissive = np.zeros((N, N, 3)); emissive[glow] = [0.2, 1.0, 0.9]

def save(name, a):
    a = np.clip(a, 0, 1)
    if a.ndim == 2: a = np.repeat(a[..., None], 3, axis=2)
    Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGB").save(f"{out}/tiles_{name}.png")
save("albedo", albedo); save("specular", spec); save("roughness", rough); save("ao", ao); save("emissive", emissive)
