# Scene file format

A config file describes a window and a scene. Nothing about the scene is in the C++ code: changing this file and restarting the game changes the scene, with no recompile.

```
game [config.json]        (default: config/phase2-test.json)
```

While the game runs, saving the file reloads the scene (or press F5, which also picks up changed shaders, textures and models). The camera (and the player) stays where it was. If the saved file has a syntax error, the game prints it and keeps the current scene.

The file is JSON. `//` and `/* */` comments are allowed. If the file has a syntax error, the game prints the line and column and stops. A misspelled asset name, component type or OpenGL enum prints a message and is skipped, so one typo doesn't crash the game.

**Paths** (shaders, textures, models) are relative to the `assets/` folder, e.g. `"textures/sky.png"`. Absolute paths also work.

**Angles** are in degrees in the file.

## Top level

```jsonc
{
  "window": { ... },   // the game window
  "firstState": "menu", // what to start with: "play" (default), "menu", "win" or "game-over"
  "screens": { ... },  // the menu, win and game-over pages
  "scene":  {
    "assets":   { ... },  // everything that gets loaded: shaders, textures, samplers, meshes, materials
    "prefabs":  { ... },  // entity templates
    "level":    { ... },  // a map drawn as text, turned into walls, floors and prefabs
    "metersPerDoomUnit": 0.03125, // the size of one texture pixel in the level (default 1/32)
    "renderer": { ... },  // how the forward renderer draws: clear color, sky, post-processing
    "hud":      [ ... ],  // what is drawn over the picture
    "world":    [ ... ]   // the entities (a full scene graph)
  }
}
```

## `window`

| Key | Type | Default | Meaning |
|---|---|---|---|
| `title` | string | `"SWGCG301"` | window title |
| `size` | `[width, height]` | `[1280, 720]` | window size in pixels (ignored when fullscreen) |
| `fullscreen` | bool | `false` | fullscreen on the main monitor at its current resolution |

## `screens`

The pages around the game: `menu`, `win` and `game-over`. `assets` is an assets block (see below) that every page loads; it needs a `ui` shader (`shaders/ui.vert` + `shaders/textured.frag`) and a font called `small`. Without a `win` or `game-over` page, the scene simply goes on after winning or dying; without a `menu`, ESC quits the game instead of going there.

| Key of a page | Default | Meaning |
|---|---|---|
| `background` | none (black) | texture that covers the screen |
| `backgroundTint` | `[1, 1, 1, 1]` | multiplied with it, e.g. to darken it |
| `texts` | `[]` | lines of text: `{ "text", "position", "scale" (1), "color" ([1, 1, 1, 1]) }` |
| `options` | `[]` | what the player can choose: `{ "text", "action" }`. The action is the state to switch to (`play`, `menu`, `win`, `game-over`) or `quit` |
| `optionsPosition` | `[0, 100]` | the first option; the others are below it |
| `cursor` | none | texture drawn next to the selected option |
| `escape` | `"quit"` | the action of the ESC key |

The screen is always 180 units high. Positions are `[X from the middle, Y from the top]`, and text is centered on its position.

## `scene.assets`

Every asset has a **name** (its key), and the rest of the file refers to it by that name. `"include": ["freedoom/materials.json"]` first reads more assets blocks from files in `assets/`. The scene's own entries win over included ones, down to single settings: `"materials": { "startan3": { "tint": [1, 0, 0, 1] } }` only changes the tint of an included material. `freedoom/materials.json` is generated from `assets/freedoom-manifest.json` (see `tools/make_pbr_maps.py`) and needs the scene to define the `lit` shader.

They are loaded in this order: shaders, textures, samplers, meshes, sprites, fonts, materials. Materials come last because they refer to the others.

### `shaders`

```json
"textured": { "vs": "shaders/textured.vert", "fs": "shaders/textured.frag" }
```

### `textures`

The path of an image (PNG, JPG, BMP, TGA...). It is loaded as RGBA with mipmaps.

```json
"checker": "textures/checker.png"
```

### `samplers`

How a texture is filtered and wrapped. Only the listed settings change; the rest keep OpenGL's defaults.

```json
"pixel": {
  "MAG_FILTER": "GL_NEAREST",               // GL_NEAREST | GL_LINEAR
  "MIN_FILTER": "GL_NEAREST_MIPMAP_LINEAR", // also GL_LINEAR_MIPMAP_LINEAR, GL_NEAREST, GL_LINEAR, ...
  "WRAP_S": "GL_REPEAT",                    // GL_REPEAT | GL_MIRRORED_REPEAT | GL_CLAMP_TO_EDGE | GL_CLAMP_TO_BORDER
  "WRAP_T": "GL_REPEAT",
  "BORDER_COLOR": [0, 0, 0, 1],             // used by GL_CLAMP_TO_BORDER
  "MAX_ANISOTROPY": 16                      // sharper textures at steep angles (ignored if the GPU lacks it)
}
```

### `meshes`

The path of an `.obj` file. Faces are triangulated, and faces without normals get a flat normal. At most 65536 unique vertices per mesh (16-bit indices, as in the labs).

```json
"cube": "models/cube.obj"
```

### `sprites`

The path of a sprite's `.json` file, which says where each of its pictures is in the atlas texture. Made by `tools/import_freedoom.py`.

```json
"poss": "freedoom/sprites/poss.json"
```

### `fonts`

The path of a font's `.json` file, which names its texture and says where each letter is. `freedoom/graphics/stcfn.json` is Doom's small font (capitals only), made by `tools/import_freedoom.py`.

```json
"small": "freedoom/graphics/stcfn.json"
```

### `materials`

`type` picks the kind of material. Every material has these keys:

| Key | Meaning |
|---|---|
| `type` | `"tinted"`, `"textured"` or `"lit"` |
| `shader` | shader name |
| `pipelineState` | OpenGL state used while drawing with this material (below) |
| `transparent` | `true` = drawn after the opaque objects and the sky, sorted far to near |

`tinted` adds `tint` (`[r, g, b, a]`, multiplied into the color). `textured` adds `texture` and `sampler` (names), plus `alphaThreshold`: pixels whose alpha is below it are discarded, which is used for cut-outs like grates and sprites.

`lit` is lit by the scene's lights (use it with the `lit.vert` / `lit.frag` shader). It keeps `tint` and `alphaThreshold`, and replaces the single texture with five maps:

| Key | Meaning | If left out |
|---|---|---|
| `albedo` | base color and opacity | white |
| `specular` | color and strength of highlights | white |
| `roughness` | red channel: 0 = small sharp highlight, 1 = wide dull one | mid-gray (0.5) |
| `ambientOcclusion` | red channel: how much ambient light reaches the surface | white (fully open) |
| `emissive` | light the surface gives off by itself | black (none) |
| `sampler` | sampler used by every map that doesn't name its own | the texture's own settings |

Each map is a texture name, or `{ "texture": "name", "sampler": "name" }` to give it its own sampler.

```json
"brick": {
  "type": "lit",
  "shader": "lit",
  "sampler": "pixel",
  "albedo": "brick_albedo",
  "roughness": "brick_roughness",
  "ambientOcclusion": "brick_ao",
  "emissive": { "texture": "brick_emissive", "sampler": "smooth" },
  "pipelineState": { "faceCulling": { "enabled": true }, "depthTesting": { "enabled": true } }
}
```

```json
"glass": {
  "type": "tinted",
  "shader": "tinted",
  "tint": [0.3, 0.6, 1.0, 0.4],
  "transparent": true,
  "pipelineState": {
    "faceCulling":  { "enabled": true, "culledFace": "GL_BACK", "frontFace": "GL_CCW" },
    "depthTesting": { "enabled": true, "function": "GL_LEQUAL" },
    "blending": {
      "enabled": true,
      "equation": "GL_FUNC_ADD",
      "sourceFactor": "GL_SRC_ALPHA",
      "destinationFactor": "GL_ONE_MINUS_SRC_ALPHA",
      "constantColor": [0, 0, 0, 0]
    },
    "colorMask": [true, true, true, true],
    "depthMask": false
  }
}
```

Anything left out of `pipelineState` keeps OpenGL's default: culling, depth test and blending off, depth function `GL_LESS`, all masks on. OpenGL constants are written by name (`"GL_BACK"`).

## `scene.renderer`

Every part is optional.

```json
"renderer": {
  "clearColor": [0.1, 0.1, 0.15, 1.0],
  "ambient": { "sky": [0.10, 0.11, 0.16], "ground": [0.04, 0.03, 0.03] },
  "sky": { "mesh": "sphere", "material": "sky" },
  "postprocess": [ { "shader": "vignette", "uniforms": { "strength": 0.7, "radius": 0.3 } } ]
}
```

- **`ambient`**: the light that reaches `lit` materials from everywhere (default black). Surfaces facing up get `sky`, surfaces facing down get `ground`, and the ones in between get a blend of the two. It is multiplied by the material's ambient occlusion map.
- **Lights**: every `"Light"` component in the world lights every `lit` material, up to 16 lights. If more are switched on, only the 16 nearest to the camera are used (directional lights always are).
- **`sky`**: a mesh and a material, drawn around the camera after the opaque objects. The material should use the `sky` shader, depth function `GL_LEQUAL` and `culledFace: "GL_FRONT"` (the camera is inside the sphere). `mapping` says how its texture is wrapped:
  - `"equirectangular"` (default): the image covers every direction (u around the horizon, v from straight down to straight up).
  - `"cylindrical"`: the image is a strip around the horizon, like Doom's skies, fading into a flat color above and below. `repeats` (4) is how many times it goes around, `horizon` (0.22) is how high up in the image the horizon is (0 = bottom, 1 = top).
- **`postprocess`**: a list of passes, applied in order (a single pass may be written without the list). Each one is a shader whose vertex shader is `shaders/postprocess/fullscreen.vert`. The scene is drawn into an offscreen image; every pass reads the picture so far as `uniform sampler2D tex`, and the last one draws into the window. `uniforms` sets float uniforms of that shader: a number, or the name of a game value to follow (see `scene.hud`). Available effects:
  - `postprocess/vignette.frag` (`strength`, `radius`)
  - `postprocess/chromatic-aberration.frag` (`strength`)
  - `postprocess/retro.frag` (`rows`: how many pixels high the picture looks, `levels`: shades per color channel)
  - `postprocess/damage-flash.frag` (`strength`, made to follow `"player.damage_flash"`)

  Leave `postprocess` out to draw straight to the window.

## `scene.hud`

A list of elements drawn over the picture, after the post-processing. Needs the `ui` shader (`shaders/ui.vert` + `shaders/textured.frag`).

```json
"hud": [
  { "size": [7, 1], "anchor": [0.5, 0.5], "showIf": "player.alive" },
  { "text": "{player.health}%", "font": "digits", "color": [1, 0.2, 0.1, 1], "anchor": [0, 1], "position": [8, -6] },
  { "texture": "stkeys2", "scale": 2, "anchor": [1, 1], "position": [-56, -9], "showIf": "player.key.red" }
]
```

| Key | Default | Meaning |
|---|---|---|
| `text` / `texture` / `size` | | what it is: a line of text, a picture, or a plain rectangle of this size |
| `font` | `"small"` | for texts |
| `scale` | 1 | for texts and pictures |
| `color` | `[1, 1, 1, 1]` | multiplied with the picture |
| `anchor` | `[0, 0]` | the point of the screen it hangs on: `[0, 0]` = top-left, `[1, 1]` = bottom-right. The same point of the element is placed there |
| `position` | `[0, 0]` | moves it from there. The screen is 180 units high, Y points down |
| `showIf` | always | only shown while this game value isn't 0 |

**Game values** can be used in texts as `{name}` (rounded up), in `showIf`, and as post-processing uniforms: `player.health`, `player.armor`, `player.alive` (1 or 0), `player.damage_flash` (1 right after a hit, fading to 0), `player.ammo.<type>` and `player.key.<name>` (1 if held). `{message}` is the current message, such as "Picked up 8 shells".

## `scene.world`

An array of entities. Each entity's transform is **relative to its parent**, and `children` nests entities to any depth.

```json
{
  "name": "island",
  "position": [0, 0, 0],
  "rotation": [0, 45, 0],
  "scale": [1, 1, 1],
  "components": [ { "type": "Movement", "angularVelocity": [0, 45, 0] } ],
  "children": [ { "name": "tree", ... } ]
}
```

| Key | Default | Meaning |
|---|---|---|
| `name` | `""` | for finding the entity from code |
| `position` | `[0, 0, 0]` | translation relative to the parent |
| `rotation` | `[0, 0, 0]` | degrees around X, Y and Z. The Z rotation is applied first, then X, then Y |
| `scale` | `[1, 1, 1]` | |
| `components` | `[]` | what the entity is (below). An entity with no components is an invisible group |
| `children` | `[]` | entities that move with this one |
| `prefab` | none | start from this entry of `scene.prefabs` (below) |

### Prefabs

`scene.prefabs` holds entity templates by name. An entity with `"prefab": "name"` starts as a copy of the template, and its own settings go on top:

- simple settings (`name`, `position`, `scale`...) replace the prefab's;
- components are merged by `type`: `{ "type": "Light", "intensity": 5 }` only changes the intensity of the prefab's light. A type the prefab doesn't have is added;
- children are added to the prefab's children.

A prefab can itself be based on another prefab.

```json
"prefabs": {
  "crate":     { "components": [ { "type": "Mesh Renderer", "mesh": "cube", "material": "crate1" } ] },
  "big_crate": { "prefab": "crate", "scale": [2, 2, 2] }
},
"world": [ { "prefab": "big_crate", "position": [3, 1, 0] } ]
```

### Level

`scene.level` draws a map as text, seen from above. Columns go toward +X and rows toward +Z, the top-left corner is the world's origin, and the top of the floor is at y = 0.

```json
"level": {
  "cellSize": 64,
  "wallHeight": 128,
  "walls":  { "#": "startan3" },
  "floors": { ".": { "floor": "floor4_8", "ceiling": "ceil3_5" }, ",": { "floor": "flat5_4" } },
  "spawns": { "P": "player", "L": "ceiling_light" },
  "grid": [ "#######",
            "#..L..#",
            "#..P..#",
            "#######" ]
}
```

| Key | Meaning |
|---|---|
| `cellSize`, `wallHeight` | in Doom units (texture pixels), multiplied by `metersPerDoomUnit`. Defaults 64 and 128 |
| `walls` | symbol -> material of a solid wall cell |
| `floors` | symbol -> `floor` and `ceiling` materials of a walkable cell. Without `ceiling` it is open to the sky |
| `spawns` | symbol -> prefab, placed in the middle of the cell. The prefab's own `position` is added to that. The floor of a neighboring cell continues under it |
| `grid` | the map. A space is nothing |

Walls, floors and ceilings get static colliders. Neighboring cells with the same symbol are merged into bigger boxes, and textures keep their size (one pixel = one Doom unit) whatever the box's size. Unknown symbols and floors with no wall beside them print a message.

### Components

| `type` | Keys | Meaning |
|---|---|---|
| `"Mesh Renderer"` | `mesh`, `material` (names), `uvScale` ([1, 1]) | draws the entity. `uvScale` repeats the textures over the mesh, e.g. `[3, 1]` for a wall three textures wide (`lit` materials only). `visible` (true): `false` hides it |
| `"Sprite Renderer"` | `atlas`, `material` (names), `pixelSize` (1/32 units), `standing` (true: a picture that reaches below the origin is lifted onto the floor; false for flying things), `animation` (the one to start with), `animations` (name -> `{ "frames": "ABCD", "frameTime": 0.15, "loop": true }`) | draws the entity as a flat animated picture that turns toward the camera but stays upright. It shows the side the camera sees: the entity faces its own -Z axis, and its origin is between the feet. The material must be `lit` with the `sprite` shader (`shaders/sprite.vert` + `shaders/lit.frag`), like the generated ones. The entity's `scale` is ignored |
| `"Enemy"` | `sightRange` (20), `attackRange` (15), `attackCooldown` (1.5 s), `attackDelay` (0.25 s from the start of the attack animation to the shot), `moveSpeed` (2), `turnSpeed` (180 degrees/s), `gravity` (15), `damage` (8) and `spread` (4 degrees) of its bullets, `projectile` (a prefab to throw instead of shooting bullets), `eyeHeight` (1.5), `painChance` (0.75), `memory` (8 s) | an enemy that hunts the player. It notices the player in front of it with nothing in between, or when it is hit, and searches the place where it last saw the player. Needs a `"Brain"`, a `"Health"` and a moving box `"Collider"`, and must be a root. Its sprite plays `idle`, `walk`, `attack`, `pain` and `death`; a dead enemy stays as a corpse without a collider |
| `"Brain"` | `kind` (`"fsm"`) | what makes the enemy's decisions |
| `"Exit"` | `requiredKey` (none) | the player wins by touching it, if they have the key: the game switches to the `win` screen. Needs a `trigger` `"Collider"` |
| `"Projectile"` | `speed` (9), `damage` (12), `lifetime` (5 s) | for prefabs thrown by enemies: flies straight, damages the first collider in its way and plays its sprite's `explode` animation. Needs no `"Collider"`. Give it a `"Light"` to light up what it passes |
| `"Camera"` | `cameraType` (`"perspective"` / `"orthographic"`), `fovY` (degrees, default 60), `orthographicHeight` (default 10), `near` (0.1), `far` (100) | the first camera in the world is the one the renderer uses. It looks down the entity's -Z axis, with +Y up |
| `"Free Camera Controller"` | `mouseSensitivity` (0.01 radians per pixel), `normalMovementSpeed` (1), `runMovementSpeed` (5) | hold the left mouse button to look; WASD move, Q/E up/down, Shift runs |
| `"Player"` | `moveSpeed` (4), `runSpeed` (7), `jumpSpeed` (5), `gravity` (15), `eyeHeight` (1.6), `mouseSensitivity` (0.002 radians per pixel), `keys` ([], the keycards held at the start), `ammo` ({}, e.g. `{ "shells": 20 }`), `deathDelay` (2 seconds from dying to the `game-over` screen) | the player's body, with its origin at the feet. Give it a child with a `"Camera"`, which is placed at `eyeHeight`. The mouse looks (the cursor is locked), WASD walk, Shift runs, Space jumps, F switches a spot `"Light"` that is a child of the camera (the flashlight). The body's Y rotation is the starting heading, the camera's X rotation the starting tilt. Use this or the free camera in a scene, not both. The entity must be a root and needs a `"Collider"` |
| `"Health"` | `health` (100), `maxHealth` (100, or `health` if higher), `armor` (0), `maxArmor` (100, or `armor` if higher), `removeOnDeath` (false) | can be damaged. Armor takes a third of each hit until it runs out. `removeOnDeath` deletes the entity at 0 health (crates) |
| `"Weapon"` | `damage` (10, per pellet), `pellets` (1), `spread` (0 degrees), `range` (50), `fireRate` (2 per second), `ammoType` (none = endless), `muzzle` (child name), `flashTime` (0.05 s), `recoilDistance` (0.05), `recoilAngle` (10 degrees) | a gun, on a child of the player's camera. The left mouse button fires `pellets` rays from the camera, which damage the first collider they hit if it has `"Health"`. The child named `muzzle` has its light and mesh switched on during the flash |
| `"Pickup"` | `kind` (`"health"` / `"armor"` / `"ammo"` / `"key"`), `amount` (1), `name` (which ammo or key) | collected by the player on touch, then deleted. Health and armor stay if the player is already full. Needs a `trigger` `"Collider"` |
| `"Door"` | `requiredKey` (none), `openOffset` ([0, 4, 0]), `speed` (5 units/s), `openDistance` (1.5), `closeDelay` (2 seconds) | a sliding door that moves by `openOffset` to open. Without a `requiredKey` it opens when a body comes within `openDistance`; with one, when the player presses E there and has the key. It closes `closeDelay` seconds after nobody needs it, and opens again rather than close on somebody. Needs a `kinematic` box `"Collider"`, and must be a root |
| `"Collider"` | `shape` (`"box"` / `"sphere"`, default box), `size` ([1, 1, 1], box only), `radius` (0.5, sphere only), `offset` ([0, 0, 0]), `static` (false), `kinematic` (false), `trigger` (false) | a solid shape for collisions and ray-picking, centered on the entity's position plus `offset`. **Sizes are in world units: the entity's `scale` and `rotation` don't change them.** `static` blocks moving bodies (walls, floors) and must not move. `kinematic` blocks them too, but may move (doors). `trigger` blocks nothing but reports the bodies inside it. None of them = a moving body, like the player and the enemies; bodies also block each other. A static sphere blocks movement as the box around it; triggers and rays use the exact sphere |
| `"Movement"` | `linearVelocity` (units/s), `angularVelocity` (degrees/s) | moves and spins the entity every frame. `bobHeight` (0) and `bobTime` (2 seconds) make it float up and down |
| `"Light"` | `lightType` (`"point"` / `"directional"` / `"spot"`, default point), `color` ([1, 1, 1]), `intensity` (1), `attenuation` ([constant, linear, quadratic], default [1, 0, 0]; point and spot), `cone` (`{ "inner": 15, "outer": 25 }` in degrees; spot only), `enabled` (true) | a light source. Its position and direction come from the entity: it sits at the entity's origin and shines down its -Z axis |

A new component type is registered with one line in `source/common/components/component-registry.cpp`.
