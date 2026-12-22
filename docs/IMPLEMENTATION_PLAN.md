# Implementation Plan: Phases 2 & 3

**Game:** a retro corridor shooter in the Doom style, on our own engine, using **Doom-compatible art from Freedoom** (textures, flats, sprites, sounds). Freedoom is a complete replacement for the Doom asset set under the 3-clause BSD license, unlike the original id Software WADs, which are copyrighted. BSD allows use in a closed-source project; the conditions are listed in 3C. It is also the asset set ViZDoom ships by default, which means the pretrained agents in section 4 were trained on exactly these visuals.

**Priorities:** the grading notes say the focus is **graphics**. Enemy AI beyond a plain state machine earns no rendering marks, so it sits behind an interface with an ordinary state-machine fallback and never blocks a graded requirement.

---

## 1. Shared foundations

### 1.1 Dependencies (vendor them like glfw/glad)

| Library                   | Use                                                     | Rendering-related? |
| ------------------------- | ------------------------------------------------------- | ------------------ |
| `glm`                     | vectors, matrices, quaternions                          | math only, allowed |
| `nlohmann/json`           | scene and config files                                  | no                 |
| `stb_image`               | texture decoding (decoding only; we do the GL upload)   | decoding only      |
| `tinyobjloader`           | loading `.obj` models                                   | parsing only       |
| `Dear ImGui` _(optional)_ | debug panel, light tweaking, AI activity viewer         | debug only         |
| `onnxruntime`             | running the pretrained pixel-based policy (section 4.3) | no                 |

### 1.2 Layout

```
source/
  main.cpp                      # picks the config file, runs Application
  common/
    application.{hpp,cpp}       # window, main loop, state switching, live reload
    input/keyboard.hpp          # (mouse.hpp when the player controller needs it)
    shader/shader.{hpp,cpp}
    mesh/{mesh.hpp, mesh-utils.cpp}       # OBJ loading
    texture/{texture2d,sampler,texture-utils}.{hpp,cpp}
    material/{pipeline-state,material}.{hpp,cpp}
    asset-loader.{hpp,cpp}      # AssetLoader<T> singletons: name -> asset
    ecs/{world,entity,component,transform}.{hpp,cpp}
    components/  camera, mesh-renderer, free-camera-controller, movement,
                 light, collider, health, player, enemy, brain, ...
    systems/     forward-renderer, free-camera-controller, movement,
                 collision, player-controller, weapon, enemy-ai, game-logic
    ai/          enemy-brain interface, fsm, mlp, (optional) onnx and connectome brains
    deserialize-utils.hpp       # json <-> glm helpers
  states/  menu-state (menu, win and game-over), play-state
assets/
  shaders/  models/  textures/  sprites/  brains/
  freedoom/                     # COPYING.adoc + CREDITS copied from the Freedoom repo
  freedoom-manifest.json        # which Freedoom textures, flats and actors we import
third_party/
  freedoom/                     # git submodule of github.com/freedoom/freedoom, pinned to a release tag
config/
  phase2-test.json   phase3-lighting.json   phase3b-game.json
tools/                          # all offline; outputs are committed, so building the game needs no Python
  make_test_tiles.py            # the 5-map tile set for config/phase3-lighting.json
  import_freedoom.py            # Freedoom repo -> RGBA textures, flats, sky, sprite atlases (3C)
  make_pbr_maps.py              # albedo -> specular, roughness, AO, emissive + material JSON (3C)
  sprite_to_mesh.py             # sprite -> extruded OBJ for pickups and weapons (3D)
  import_blend.py               # Blender props (panels-and-things.blend) -> OBJ, textures, materials
  grid_to_udmf.py               # our level grid -> ViZDoom WAD, for training (4.5)
  train_policy.py               # offline, MLP enemy training and distillation
  extract_connectome.py         # offline, fly brain only
```

- CMake: `ASSETS_DIR` and `CONFIG_DIR` defines, the same way `SHADER_DIR` works now, so the game runs from any working directory.
- `main.cpp` takes the config path as `argv[1]`, so a scene can change without recompiling (a Phase 2 requirement).
- Stay on **OpenGL 3.3 core** (already in use) and enable `GL_DEBUG_OUTPUT` when the driver supports it, which makes debugging much easier.

---

## 2. Phase 2: Simple Game Engine

Goal: a scene fully described by JSON, built from ECS entities, drawn by a forward renderer with sky and post-processing, and explored with a free camera.

### Code conventions: follow the labs (`docs/Labs`)

Everything in this plan is written in the style the labs teach, so the code matches what was covered and is easy to explain at the discussion:

- plain `struct`s that own GL handles, with explicit `create()` / `draw()` / `destroy()` (no RAII destructors), and no namespaces;
- `snake_case` names: `get_uniform_location`, `get_model_matrix`, `add_entity`, `get_view_projection_matrix`;
- uniforms are sent with direct `glUniform*` calls after `glUseProgram`; the standard uniform names are `MVP` and `tint`, and the fragment output is `fragColor`;
- `Vertex` uses the lab's `Color {uint8_t r, g, b, a}`; meshes use `uint16_t` indices with `GL_UNSIGNED_SHORT`;
- `Material` has a pure virtual `setup()` (Lab 8); `Entity` has `position`, a `glm::quat rotation`, `scale`, `parent` and a recursive `get_model_matrix()` = parent × T·R·S (Labs 6 and 8);
- CMake lists every `.cpp` explicitly in `add_executable` (Lab 1).

Where the plan below uses other names (e.g. `getComponent<T>()`), use the snake_case form.

### Step 1: GPU resource wrappers

Port and extend the Phase 1 code (`Mesh`, `load_shader` and `load_program` in `main.cpp`).

- **Shader**: the lab struct, `{ GLuint program; create(vs, fs); destroy(); get_uniform_location(name); }` built on Phase 1's `load_shader` / `load_program`.
- **Mesh**: the lab struct (`create(vertices, indices)`, `draw()`, `destroy()`), with a vertex of `position, color, tex_coord, normal`. Normals are needed now even though lighting comes in Phase 3. `uint16_t` indices, so at most 65536 unique vertices per mesh.
- **mesh-utils**: `load_obj(path)` via tinyobjloader, with vertex deduplication into an index buffer.
- **Texture2D**: `create()` wraps `glTexImage2D`, plus `generate_mipmap()`, `bind()`, `destroy()`. `texture-utils::load_texture(path)` uses stb_image with a vertical flip.
- **Sampler**: a GL sampler object; `set(parameter, value)` for min/mag filter, wrap S/T and border color, plus `set_max_anisotropy()`. Set from JSON once the asset loaders exist (Step 3).
- _Checkpoint:_ draw a textured OBJ with a hard-coded MVP.

### Step 2: Materials and pipeline state

- **PipelineState** `{face_culling{enabled, culled_face, front_face}, depth_testing{enabled, function}, blending{enabled, equation, source_factor, destination_factor, constant_color}, color_mask, depth_mask}`, with `setup()` that issues the GL calls and `deserialize(json)`. JSON keys are camelCase and GL enums are written by name (`"culledFace": "GL_BACK"`), read by `read_gl_enum` in `deserialize-utils.hpp`.
- **Material** (Lab 8, abstract): `Shader* shader`, `PipelineState pipeline_state`, `bool transparent`, pure virtual `setup()`, virtual `deserialize()`, `get_uniform_location()`, virtual destructor.
  - **TintedMaterial** (Lab 8's StandardMaterial): plus `vec4 tint`. Its `setup()` applies the pipeline state, uses the shader and sends `tint`.
  - **TexturedMaterial** (extends TintedMaterial): plus `Texture2D*`, `Sampler*`, `alpha_threshold` (for alpha-tested sprites and decals; the shader `discard`s below it). Texture and sampler go on unit 0.
- Factory: `create_material("tinted" | "textured" | "lit")` creates the matching class.
- Asset names in the material JSON (`"shader"`, `"texture"`, `"sampler"`) are resolved by the asset loaders in Step 3.
- _Checkpoint:_ `config/step2-materials.json` draws an opaque tinted cube, a textured cube, an alpha-tested grate and a blended glass panel.

### Step 3: Asset loaders

- `AssetLoader<T>`: one loader per type (all members static), holding `std::unordered_map<std::string, T*> assets`, with `deserialize(json)`, `add(name, asset)`, `get(name)` (prints a message and returns nullptr for an unknown name) and `clear()`.
- Each asset reads its own entry with a `deserialize(json)` member, as the project document asks: `Shader` (`{"vs", "fs"}`), `Texture2D` and `Mesh` (a path string), `Sampler` (`{"MAG_FILTER", "MIN_FILTER", "WRAP_S", "WRAP_T", "BORDER_COLOR", "MAX_ANISOTROPY"}`). `AssetLoader<Material>` is specialized: the entry's `"type"` picks the class through `create_material()`.
- Materials find their `"shader"`, `"texture"` and `"sampler"` through `AssetLoader<T>::get()`, so `deserialize_all_assets()` loads shaders, textures, samplers, meshes, then materials last. `clear_all_assets()` frees them all (materials first).
- File paths in scene files are relative to the `assets/` folder (`"textures/wall.png"`), resolved by `asset_path()`.
- The JSON `"assets"` block is loaded once per state enter and cleared on exit.
- _Checkpoint:_ `config/phase2-test.json` loads 2 shaders, 2 textures, 2 samplers, 2 meshes (cube, sphere) and 5 materials; a typo in a name prints a message instead of crashing.

### Step 4: ECS core

Built on Lab 8's `Entity` / `World`:

- **Entity** `{name, world*, parent*, position, glm::quat rotation, scale, vector<Component*> components}`. `get_model_matrix()` is Lab 8's recursive `parent->get_model_matrix() * T*R*S`. `add_component<T>()`, `get_component<T>()` (dynamic_cast) and `delete_component<T>()`; the entity deletes its components.
- **Component** (abstract) `{Entity* owner}`, with `virtual deserialize(json)` and a virtual destructor.
- **World** (Lab 8): `vector<Entity*> entities`, `add_entity()`, `remove_entity()` (children are adopted by the grandparent, with the lab's delete/erase bug fixed), plus `mark_for_removal()` and `delete_marked_entities()` so enemies can die mid-frame safely, and `clear()`. `deserialize(json, parent)` recurses into `"children"` for a full scene graph.
- Entity JSON: `{"name", "position", "rotation" (degrees, applied Z, then X, then Y), "scale", "components": [...], "children": [...]}`.
- Component registry: `create_component("Mesh Renderer")` looks the `"type"` up in a table of factory functions (`components/component-registry.cpp`); adding a component type is one line there.
- **MeshRendererComponent** `{Mesh*, Material*}`, resolved through the AssetLoaders, is done here (not in Step 5) so the checkpoint has something to draw.
- _Checkpoint:_ the `"world"` block of `config/phase2-test.json` is Lab 8's island (water, island, sand, tree with 4 leaves, plus a textured crate, a sphere and a glass panel), 17 entities, loaded from JSON and drawn with Lab 8's draw loop.

### Step 5: Core components and simple systems

- **CameraComponent** (Lab 6's Camera as a component) `{camera_type: perspective|orthographic, fov, orthographic_height, near, far}`, with `get_view_matrix()` built with `glm::lookAt` from the owner's model matrix (the camera looks down its local -Z, up is +Y), `get_projection_matrix(viewport_size)` and Lab 6's `get_view_projection_matrix(viewport_size)`. JSON: `{"type": "Camera", "cameraType", "fovY" (degrees), "orthographicHeight", "near", "far"}`.
- **FreeCameraControllerComponent** `{mouse_sensitivity, normal_movement_speed, run_movement_speed, pitch, yaw}` + **FreeCameraControllerSystem** (Lab 6's CameraController: `setup(window)` once, `update(world, delta_time)` every frame). Hold the LEFT mouse button to look (cursor locked); WASD moves, Q/E up/down, Shift runs, and unlike Lab 6 the keys work without holding the button. Pitch/yaw are read from the entity's rotation when the button is pressed, and the lab's direction is written back with `glm::quatLookAt`.
- **MovementComponent** `{linear_velocity, angular_velocity}` + **MovementSystem**: constant velocities scaled by `delta_time`, the turn applied on the left like Lab 8's island. Gives cheap "3D motion" for spinning pickups. JSON: `{"type": "Movement", "linearVelocity": [...], "angularVelocity": [...] (degrees/s)}`.
- `euler_to_quaternion()` (Z, then X, then Y) is shared by entity rotations and angular velocity.
- _Checkpoint:_ the camera entity, its controller and the island's spin all come from `config/phase2-test.json`; `main` has no scene data left.

### Step 6: Forward renderer, the core of Phase 2

`ForwardRenderer` (`systems/forward-renderer.{hpp,cpp}`): `initialize(config)` once, `render(world, framebuffer_size)` every frame, `destroy()` at the end. Each frame:

1. Collect the first `CameraComponent` and every `MeshRendererComponent`. Split them into **opaque** and **transparent** `RenderCommand`s `{local_to_world, center, mesh, material}` using `material->transparent`.
2. Sort transparent commands **far to near** by projecting the center onto the camera's forward vector.
3. If post-processing is on, bind the offscreen framebuffer: a `GL_RGBA8` color texture and a `GL_DEPTH_COMPONENT24` depth texture, recreated whenever the window size changes.
4. Clear, with `glColorMask` and `glDepthMask` forced on first (otherwise the clear silently fails after a transparent material).
5. Draw opaque objects: `material->setup()`, then `MVP = VP * M`, then `mesh->draw()`.
6. **Sky:** a sphere mesh centered on the camera, drawn with a normal material whose pipeline state is `depthTesting.function = GL_LEQUAL` and `faceCulling.culledFace = GL_FRONT` (we're inside it). `sky.vert` writes `gl_Position = pos.xyww` so the sky sits exactly at depth 1.0; `sky.frag` turns the view direction into equirectangular UVs (`u` from `atan(x, -z)`, `v` from `asin(y)`) and samples with `textureLod(..., 0)` so the `u` wrap-around behind the camera leaves no seam.
7. Draw transparent objects (their materials turn blending on and depth writing off).
8. **Post-process:** bind the default framebuffer and draw one full-screen triangle (an empty VAO, corners from `gl_VertexID`) with the post shader reading the color texture through a linear, clamp-to-edge sampler. Shipped effects: `postprocess/vignette.frag` (`strength`, `radius`) and `postprocess/chromatic-aberration.frag` (`strength`).

- Renderer settings come from the scene file's `"renderer"` block: `{ "clearColor": [...], "sky": {"mesh": "sphere", "material": "sky"}, "postprocess": {"shader": "vignette", "uniforms": {"strength": 0.7, "radius": 0.3}} }`. The sky's texture, shader, sampler and pipeline state are an ordinary material; the post shader is an ordinary shader asset, and `"uniforms"` sets its float uniforms.
- `assets/textures/sky.png` is generated (gradient, sun, wrap-around clouds), so no outside art is needed in Phase 2.
- Write the renderer so it can draw **any camera into any render target**. The game needs this anyway for post-processing, and it is what makes the "enemy vision" option in section 4.3 possible.
- _Checkpoint:_ three overlapping colored glass panels listed nearest-first in the file render identically to the same panels listed farthest-first (and differently with the sort removed); vignette and chromatic aberration swap by changing one shader name.

### Step 7: Scene file format

The full reference is `docs/SCENE_FORMAT.md`. Layout:

```jsonc
{
  "window": { "title": "Untitled Shooter", "size": [1280, 720], "fullscreen": false },
  "scene": {
    "renderer": {
      "clearColor": [0.1, 0.1, 0.15, 1.0],
      "sky": { "mesh": "sphere", "material": "sky" },
      "postprocess": { "shader": "vignette", "uniforms": { "strength": 0.7, "radius": 0.3 } }
    },
    "assets": {
      "shaders":   { "textured": { "vs": "shaders/textured.vert", "fs": "shaders/textured.frag" } },
      "textures":  { "wall": "textures/wall_albedo.png" },
      "samplers":  { "pixel": { "MAG_FILTER": "GL_NEAREST", "MIN_FILTER": "GL_NEAREST_MIPMAP_LINEAR" } },
      "meshes":    { "pillar": "models/pillar.obj" },
      "materials": {
        "wall": {
          "type": "textured", "shader": "textured", "texture": "wall", "sampler": "pixel",
          "pipelineState": { "faceCulling": { "enabled": true }, "depthTesting": { "enabled": true } }
        }
      }
    },
    "world": [
      {
        "name": "player",
        "position": [0, 1.6, 0],
        "components": [ { "type": "Camera", "fovY": 90 }, { "type": "Free Camera Controller" } ],
        "children": [
          { "name": "gun", "position": [0.3, -0.25, -0.5],
            "components": [ { "type": "Mesh Renderer", "mesh": "shotgun", "material": "gun" } ] }
        ]
      }
    ]
  }
}
```

The gun as a child of the camera demonstrates the scene graph requirement, and the game uses it directly.

- The file may contain `//` and `/* */` comments. A syntax error prints its line and column; a missing block (`scene`, `renderer`, `assets`...) is simply empty.
- Paths are relative to `assets/`; angles are in degrees.
- _Checkpoint:_ `config/phase2-test.json` uses this layout, with 3 OBJ models (cube, sphere, torus), and the window title, size and fullscreen come from the file.

### Step 8: Application and states

- **`Application`** (`common/application.{hpp,cpp}`) owns the window (from the config's `"window"`), the config, a `Keyboard` (`common/input/keyboard.hpp`: `is_pressed`, `just_pressed`, `just_released`) and the game loop. It holds named states: `register_state<T>("name")`, then `change_state("name")`, which takes effect at the start of the next frame so a state never destroys itself mid-frame.
- **`State`**: `on_initialize()`, `on_draw(delta_time)`, `on_destroy()`, and `on_reload()` (default: destroy, then initialize).
- **`PlayState`** (`states/play-state.{hpp,cpp}`): load the assets, deserialize the world, set up the renderer; each frame run the systems in order (camera controller, movement, renderer).
- `main.cpp` only picks the config file, registers the states and calls `run`.
- **Live reload:** F5, or saving the config file (checked twice a second), re-reads the file and reloads the current state, including shaders, textures and models. A file with a syntax error is reported and the running scene is kept. `PlayState` keeps the camera's position and rotation across a reload. The frame after loading gets `delta_time = 0` so nothing jumps.
- Keys for every state: ESC quits, F5 reloads.
- _Checkpoint:_ editing `config/phase2-test.json` while the game runs updates the scene within half a second, from the same viewpoint.

### Phase 2 definition of done

- [x] `./game config/phase2-test.json` opens a scene with at least 3 OBJ models, both tinted and textured materials, a parent/child hierarchy, at least 1 transparent object sorted correctly, a sky and one post effect.
- [x] Editing the JSON (e.g. moving an entity or swapping a sampler to `GL_NEAREST`) changes the scene with **no recompile** (and, with live reload, without restarting).
- [x] Free camera navigation works, and ESC quits (there is no menu yet).
- [x] Every class has short doc comments (graded).

---

## 3. Phase 3: Lighting and Game

### 3A. Lighting (required)

**Status: done.** `LightComponent`, `lit.vert`/`lit.frag`, `LitMaterial` and the renderer integration are in; `config/phase3-lighting.json` is the checkpoint scene (its tile maps come from `tools/make_test_tiles.py`). One change from the text below: the specular term uses **normalized** Blinn-Phong (`(shininess + 8) / (8π)`), otherwise rough surfaces got highlights as bright as smooth ones.

**Step 1: LightComponent**

```jsonc
{ "type": "Light", "lightType": "point" | "directional" | "spot",
  "color": [1, 0.8, 0.6], "intensity": 3.0,
  "attenuation": [1, 0.09, 0.032],             // constant, linear, quadratic
  "cone": { "inner": 15, "outer": 25 } }       // spot only, degrees
```

The position and direction come **from the owning entity's world matrix** (the spec says so explicitly). Direction = `M * vec4(0,0,-1,0)`.

**Step 2: Lit shader** (`lit.vert` / `lit.frag`)

- The vertex shader outputs world position, world normal (with the normal matrix `transpose(inverse(M))` computed on the CPU), UVs and the view vector.
- The fragment shader uses `uniform Light lights[MAX_LIGHTS]` (16 is plenty) plus `uniform int light_count`, and loops over them:
  - directional: no attenuation
  - point: `1 / (c + l*d + q*d^2)`
  - spot: point attenuation times `smoothstep(cos(outer), cos(inner), dot(-L, dir))`
- Shading model: **Blinn-Phong with roughness mapped to shininess** (`shininess = 2/roughness^4 - 2`). It's simple, easy to explain at the discussion and covers every map the spec asks for. (Cook-Torrance GGX is an upgrade that needs no data changes.)
- Ambient: a sky/ground hemisphere ambient (`mix(groundColor, skyColor, n.y*0.5+0.5)`) times the AO map.
- Final color = `emission + ambient*albedo*ao + sum((diffuse*albedo + specular*specMap) * radiance)`.

**Step 3: LitMaterial** (extends TexturedMaterial or Material)

- Maps: `albedo`, `specular`, `roughness`, `ambient_occlusion`, `emissive`, bound to texture units 0-4 with a sampler each. Missing maps fall back to 1x1 default textures (white / black / mid-gray), so artists can skip maps.

**Step 4: Renderer integration**

- Collect `LightComponent`s every frame alongside the meshes. For lit materials, upload `light_count`, the light array, `camera_position` and the sky ambient colors.
- Transparent lit objects use the same path, still sorted far to near.

_Checkpoint:_ a test room with 1 directional, 3 colored point lights and 1 spot light on rotating lit models, with all 5 maps visibly contributing.

### 3B. The game

**Concept.** A small facility with 1-2 levels. Find the **keycard**, reach the **exit door** and survive the enemies. Health/armor/ammo pickups. Win = reach the exit holding the card. Lose = health reaches 0.

**Requirement coverage**

| Spec requirement               | How we satisfy it                                                                                                                                                                                                                                                                   |
| ------------------------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 3D models                      | weapons and pickups as OBJ meshes extruded from Freedoom sprites (3D), electronics props modeled in Blender (`assets/models/panels-and-things.blend`, converted by `tools/import_blend.py`). **Decided:** enemies stay billboarded sprites (3D); the 3D-model requirement is covered by everything else |
| Multiple lights                | ceiling point lights, flickering red alarm lights, **muzzle-flash point light** (shown for ~50 ms), player **flashlight** (spot light parented to the camera), emissive exit sign                                                                                                   |
| Texture types in lit materials | every level surface, sprite and model uses a LitMaterial. Freedoom only provides albedo, so `make_pbr_maps.py` derives the specular, roughness, AO and emissive maps (3C)                                                                                                           |
| Sky                            | Freedoom sky textures with cylindrical mapping (3C), visible through outdoor courtyards and windows                                                                                                                                                                                 |
| Post-processing (at least 1)   | **damage flash** (red vignette whose strength is passed as a uniform from health), **pixelation + color quantization** for the retro look, optional CRT scanlines; several chained FBO passes if time allows                                                                        |
| 3D motion                      | player movement and jumping, enemy movement, projectiles, bobbing/spinning pickups, opening doors                                                                                                                                                                                   |
| Collision detection            | AABB-vs-AABB (player and enemies vs walls, keeping per-axis slide), **ray-picking** for hitscan weapons (ray vs AABB/sphere, nearest hit wins), sphere triggers for pickups and the exit                                                                                            |
| Game logic                     | health/ammo/armor, keycard and door, enemy aggression, win/lose states, menu                                                                                                                                                                                                        |
| Scene deserialization          | levels are JSON. Map layout is an ASCII grid inside the JSON (see below), which a `LevelBuilder` turns into wall/floor entities at load time. That counts as data, not hard-coded scene content                                                                                     |

**Level format idea** (fast to author, so we don't spend time on art):

```jsonc
"level": {
  "cellSize": 64, "wallHeight": 128,                          // in Doom units
  "walls":  { "#": "startan3" },                              // symbol -> material
  "floors": { ".": { "floor": "floor4_8", "ceiling": "ceil3_5" },
              ",": { "floor": "flat5_4" } },                  // no ceiling: open to the sky
  "spawns": { "D": "door_red", "P": "player", "E": "enemy_imp", "K": "keycard", "X": "exit", "L": "ceiling_light" },
  "grid": [
    "##########",
    "#P..L...E#",
    "#..####..#",
    "#K.D..X..#",
    "##########" ]
}
```

Wall and floor symbols name a material. Each spawn symbol names an **entity prefab** defined elsewhere in the same JSON (components plus materials). The builder places the prefab in the middle of its cell and merges adjacent wall cells into larger boxes, which cuts both draw calls and collider count.

**Systems to add** (in update order):

1. `PlayerControllerSystem`: mouse look, WASD, gravity and jump, and proposes a velocity.
2. `EnemyAISystem`: builds each enemy's observation, asks its `IEnemyBrain` (section 4) for an action, and writes the proposed velocity and attack intent.
3. `CollisionSystem`: resolves the proposed movement axis by axis against static AABBs (a uniform grid makes this cheap), then fires trigger events.
4. `WeaponSystem`: fire rate, ammo, hitscan ray-pick, muzzle light toggle, recoil (an animated gun child transform).
5. `ProjectileSystem`: enemy fireballs, which are emissive spheres carrying a point light. Looks great, and it shows off multi-light rendering.
6. `GameLogicSystem`: health, pickups, keycard and door, win/lose, so the state switches to GameOver or Win.
7. `ForwardRenderer`, then a `HUDRenderer` that draws an orthographic camera pass of textured quads for health/ammo digits and the crosshair (reusing the Phase 1 style 2D drawing).

### 3B steps

Each step ends in something runnable, like Phase 2's steps. The order puts the foundations first (moving, colliding, art, levels), then the features that use them. All steps share one config, `config/phase3b-game.json`: each step adds its features to that scene instead of making a new file. Steps 3 and 8 are mostly offline Python and can run in parallel with the C++ steps.

**Step 1: Mouse input and player controller**

- `input/mouse.hpp`, in the style of `Keyboard`: cursor position and per-frame `delta`, `is_pressed` / `just_pressed` for buttons, `lock()` / `unlock()` of the cursor. `Application` owns it like the keyboard.
- **PlayerComponent** `{move_speed, run_speed, jump_speed, gravity, eye_height, mouse_sensitivity, velocity, on_ground}`. JSON: `{"type": "Player", "moveSpeed": 4, "runSpeed": 7, "jumpSpeed": 5, ...}`.
- The player is a **body entity** (it turns left/right) with the **camera as a child** (it pitches up/down). The gun and the flashlight are later children of the camera, so they follow the view.
- **PlayerControllerSystem**: mouse look (pitch clamped to ±89°), WASD relative to the body's yaw, Shift runs, Space jumps, gravity. It only writes `velocity`; moving the entity is Step 2's job. Until then it moves directly and clamps to a floor at `y = 0`.
- The cursor is locked while playing, and the free camera stays available for debugging (a scene uses one controller or the other).
- _Checkpoint:_ `config/phase3b-game.json`, which starts as the lighting test room with a player instead of the free camera: walk, run, jump and look around.

**Step 2: Collision**

- **ColliderComponent** `{shape: box | sphere, size / radius, offset, is_static, is_trigger}`. JSON: `{"type": "Collider", "shape": "box", "size": [1, 2, 1], "static": true}`. Boxes are axis-aligned (AABBs), taken from the entity's world position and the collider's size, not from its rotation.
- **CollisionSystem**, run after the controllers:
  1. Static colliders go into a **uniform grid** (rebuilt only when the level loads), so each moving collider tests only nearby cells.
  2. Movement is resolved **one axis at a time** (X, then Z, then Y): the move is cut short at the first static box in the way, and that velocity component is zeroed. This gives sliding along walls for free, and the Y pass sets `on_ground`. (Limiting the move, rather than moving and pushing back out, means a slow frame can't carry a body through a thin wall.)
  3. **Triggers** don't block: overlaps are collected into a per-frame list of `(trigger, other)` events that `GameLogicSystem` reads (pickups, exit, door switches).
- `raycast(world, origin, direction, max_distance, ignore)` → nearest hit `{entity, point, distance}` against boxes (slab test) and spheres. It's shared by the weapon (hitscan), the enemy senses and line-of-sight checks.
- _Checkpoint:_ in a room of crates, the player can't walk through walls, slides along them, can stand on a crate, and a debug key prints what the center of the screen is pointing at.

**Step 3: Freedoom import and generated maps (3C)**

- Pin the submodule to a release tag (`git -C third_party/freedoom checkout v0.13.0`, then commit the pointer). It's `shallow` in `.gitmodules`, so others who init it don't download Freedoom's history. Only someone re-running the import needs it: the outputs are committed.
- `assets/freedoom-manifest.json`: the first batch is ~10 wall textures, ~5 flats, 1 sky, 1-2 monsters (e.g. `POSS`, `TROO`), the pickups and the HUD digits.
- `tools/import_freedoom.py` and `tools/make_pbr_maps.py` as described in 3C, writing `assets/freedoom/...` plus a generated materials JSON block.
- **Sky:** add `"mapping": "cylindrical"` to the renderer's `"sky"` settings and the matching branch in `sky.frag` (3C).
- _Checkpoint:_ the room in `config/phase3b-game.json` retextured with Freedoom walls and floors, all 5 maps visible, under a Freedoom sky.

**Step 4: Prefabs and the level builder**

- Scene JSON gains a `"prefabs"` block: named entity templates (components and children). An entity can say `"prefab": "crate"` and override fields, and the level's `"spawns"` point at prefabs.
- **LevelBuilder** reads the `"level"` block (format above) when the scene loads:
  - floor and ceiling entities for every walkable cell, using the floor/ceiling flats;
  - wall cells merged greedily into the largest rectangles (fewer draw calls and colliders), each with a static box collider;
  - spawn markers (`P`, `E`, `K`, `X`, `L`...) instantiate their prefab at the cell center;
  - the UVs of a merged wall are scaled with its size so the texture keeps its pixel density (a generated mesh per box, whose UVs come from world positions, so textures also continue from one box to the next).
- `"metersPerDoomUnit"` scales `cellSize`, sprites and extruded meshes (3C).
- _Checkpoint:_ the `"level"` block in `config/phase3b-game.json` builds a small walkable map from its ASCII grid with ceiling lights, and the player collides with its walls.

**Step 5: Doors**

- **DoorComponent** `{required_key, open_offset, speed, state}` + **DoorSystem**: a door is a `kinematic` box collider (blocks like a static one, but may move) that slides (up like Doom by default; `openOffset` in the scene decides, and level 1's doors sink into the floor so they don't show above the courtyard walls) when the player presses Use nearby, or by itself if `required_key` is empty. Its collider moves with it.
- Locked doors print/flash "need the red keycard" (a HUD message comes in Step 11).
- _Checkpoint:_ in level 1 a door opens and closes, and blocks the player while closed.

**Step 6: Weapon and flashlight**

- `tools/sprite_to_mesh.py` (3D) turns the side view of the gun (the `SHOT` pickup sprite; the first-person sprites are seen from behind and would extrude into a flat cut-out) into an OBJ; the gun is a child of the camera.
- **WeaponComponent** `{damage, fire_rate, ammo_type, range, spread, muzzle_light}` + **WeaponSystem**: left click fires if the cooldown and ammo allow, then `raycast` from the camera picks the nearest hit; a target with a `HealthComponent` takes damage.
- **Muzzle flash:** a point light child of the gun, switched on for ~50 ms per shot (a light's `intensity` set to 0 when off). **Recoil:** the gun's local position/rotation kicks back and eases home.
- **Flashlight:** a spot light child of the camera, toggled with F.
- **HealthComponent** `{health, max_health, armor}` is added here (the damage target), used by everything after.
- _Checkpoint:_ shooting a crate with a `Health` component destroys it after a few hits; each shot visibly lights the walls; the flashlight works in a dark corridor.

**Step 7: Pickups and game logic, part 1**

- Pickups (health, armor, ammo, keycard) are extruded meshes (`sprite_to_mesh.py`) with a trigger collider, a spin (`Movement`) and a **bob** (`bobHeight` and `bobTime` on `Movement`).
- **PickupComponent** `{kind, name, amount}` (`name` is which ammo or key) + **GameLogicSystem** reads the trigger events: applies the pickup, then `mark_for_removal`. The player's inventory (ammo, keys) lives on `PlayerComponent`.
- The keycard opens the matching locked door (Step 5).
- _Checkpoint:_ pick up ammo and the keycard, open the locked door with it.

**Step 8: Sprite enemies (3D)**

- **SpriteRendererComponent** `{atlas, material, animations, animation, time}`, using the atlas and JSON sidecar from Step 3 (loaded as a `SpriteAtlas` asset).
- Renderer: sprites are drawn as camera-facing, Y-locked quads with the lit shader (normal toward the camera, alpha-tested, `sprite.vert` building the quad from the entity position and the camera's right vector).
- **8-way rotation** choice from the angle between the enemy's facing and the direction to the camera, with the mirror flag (3D).
- **SpriteAnimationSystem:** per-state frame lists (`walk`, `attack`, `pain`, `death`) from the prefab, advanced on a timer.
- _Checkpoint:_ a zombie sprite standing in level 1 plays its walk animation, shows its side and back as you walk around it, and is lit by the ceiling lights and the flashlight.

**Step 9: Enemy AI and combat**

- **EnemyComponent** `{action, sight_range, attack_range, attack_cooldown, move_speed, turn_speed}` and the **IEnemyBrain** interface (4.1), with **FSMBrain** only for now: idle → chase (line of sight via `raycast`) → attack. Pain and death are not decisions, so the EnemyAISystem handles them for every brain.
- **EnemyAISystem** builds `BrainInput` (bearing, distance, visibility, whisker rays), calls the brain, writes the velocity; enemies use the same `CollisionSystem` as the player.
- Attacks: hitscan for zombies, **ProjectileSystem** for imps: an emissive fireball with a point light that damages what it hits. It casts a ray along each frame's step instead of using a trigger collider, because triggers don't report walls and a fast projectile could jump over a thin one.
- Pain and death drive the sprite animations; dead enemies drop their collider and stay as a corpse sprite.
- _Checkpoint:_ in level 1 enemies notice the player, chase, shoot and throw lit fireballs, flinch when hit and die.

**Step 10: Win, lose and states**

- GameLogicSystem: health 0 → the `game-over` state; the exit trigger (an `Exit` component) with the keycard → the `win` state.
- **MenuState** shows the menu (start, quit, credits line for Freedoom), game-over and win pages (restart, back to menu). One class registered three times: what a page shows is its block in the config's `"screens"`. Drawn with a 2D `Canvas` (textured quads and Doom's font), which the HUD in Step 11 reuses.
- _Checkpoint:_ the full loop: menu → level 1 → die or win → menu, with no restart of the program.

**Step 11: HUD and post-processing chain**

- **HUDRenderer:** after the 3D pass and the post-processing, an orthographic pass of textured quads, listed in the scene's `"hud"`: health/armor/ammo with the Freedoom digit graphics, the keycard icon, the crosshair, a one-line message area.
- **Post-processing chain:** `"postprocess"` becomes a list of passes drawn through two ping-pong framebuffers (the current single pass is the one-element case).
  - **pixelation + palette quantization** (the retro look),
  - **damage flash:** a red vignette whose `strength` uniform is set each frame from recent damage. Post uniforms can be bound to game values (e.g. `"strength": "player.damage_flash"`), not only constants.
- _Checkpoint:_ the HUD tracks health and ammo; getting hit flashes the screen red; post passes can be reordered and removed in the JSON.

**Step 12: Content and polish**

- Level 1 finished (and level 2 if time allows), with all the light kinds from the coverage table: ceiling lights, **flickering alarm lights** (a `Flicker` component changing a light's intensity), fireballs, muzzle flash, the flashlight and an emissive exit sign.
- Check the Phase 3 definition of done: no scene data in `source/`, 60 FPS on an iGPU with 8+ lights (check the light upload and draw-call counts first if not), the report, screenshots and the Freedoom credits.

The AI work in section 4 builds on Step 9 (the `IEnemyBrain` interface and `FSMBrain`), and only starts once Steps 1-11 work.

### 3C. Art pipeline: Freedoom

**Getting the assets.** Add `github.com/freedoom/freedoom` as a git submodule in `third_party/freedoom`, pinned to a release tag. No WAD is needed: the repo already holds every asset as an individual PNG.

The checkout is heavy (~60 MB, plus its history), but our repo only stores a pointer to it, and the submodule is marked `shallow = true` in `.gitmodules`. Nobody needs it to build or run the game, because the imported assets are committed; only someone re-running `import_freedoom.py` runs `git submodule update --init`.

| Repo folder                   | Contents                                    | Format notes                                                                                            |
| ----------------------------- | ------------------------------------------- | ------------------------------------------------------------------------------------------------------- |
| `patches/`                    | wall pieces                                 | indexed (8-bit palette) PNGs                                                                            |
| `lumps/textures/textures.cfg` | how patches combine into wall textures      | `NAME width height`, then `* PATCH xoff yoff` lines. Many textures are a single patch, some are several |
| `flats/`                      | 64x64 floor and ceiling textures            | indexed PNGs                                                                                            |
| `sprites/`                    | monsters, pickups, projectiles, decorations | indexed PNGs, transparency via a `tRNS` chunk, sprite origin in `buildcfg.txt` (only some PNGs also have it in a `grAb` chunk)               |
| `graphics/`                   | HUD digits, status bar, menu graphics       | indexed PNGs                                                                                            |
| `lumps/playpal/`              | the 256-color palette                       |                                                                                                         |
| `sounds/`                     | sound effects                               | only if audio gets done                                                                                 |

**`tools/import_freedoom.py`** (Python with Pillow; run once, output committed):

1. Read `assets/freedoom-manifest.json`, which lists only what we use (about 20-40 wall textures, 10-20 flats, 1-2 skies, 3-4 monster types, pickups, the HUD font). Importing the whole repo would bloat the project with about 2000 files we never load.
2. **Walls:** build each listed texture from `textures.cfg` by pasting its patches at their offsets onto a transparent canvas of the given size.
3. **Palette to RGBA:** convert every image to 32-bit RGBA PNG. stb_image could read indexed PNGs directly, but converting once keeps the runtime simple and lets the PBR script work on real colors.
4. **Sprites:** for each actor (e.g. `POSS`, the zombie trooper), collect its frames. Freedoom filenames follow Doom's convention `NAME` + frame letter + rotation: `possa1` is frame A seen from rotation 1 (front), `possh0` is frame H seen the same from every angle (death frames). Some actors use mirrored pairs (e.g. `a2a8`: one image used for rotation 2 and, flipped, for rotation 8). Read each frame's offset from `buildcfg.txt`, pack all frames into **one atlas per actor**, and write a JSON sidecar listing for each (frame, rotation): UV rectangle, pixel size, origin offset and a mirror flag.
5. **Credits:** copy `COPYING.adoc` and `CREDITS` into `assets/freedoom/`.

**`tools/make_pbr_maps.py`** (Python with NumPy and Pillow). For each imported albedo it writes the other four maps, named `<name>_{albedo,specular,roughness,ao,emissive}.png`:

- **Material classes:** a small table in the manifest gives each texture a class (metal, concrete, brick, rock, tech panel, wood, flesh, liquid) with base roughness, base specular and emissive settings. Doom texture names usually say what the surface is (`BRICK1`, `METAL2`, `COMPTALL`), so a name-prefix rule covers most entries and only a few need hand overrides.
- **Roughness:** class base value, raised where local luminance variance is high (rough stone), lowered on flat bright areas (polished metal).
- **Specular:** class base value scaled by luminance (dark grout and gaps get almost none).
- **AO:** a cavity map, `ao = clamp(1 - k * (blur(lum) - lum), 0, 1)`. Pixels darker than their blurred surroundings are treated as grooves and mortar lines. Cheap, and it looks right on Doom-style brickwork.
- **Emissive:** off by default. For textures and sprites tagged emissive in the manifest (light fixtures, computer screens, exit signs, fireballs, the plasma/BFG projectiles) it keeps pixels above a brightness or saturation threshold and blacks out the rest. GZDoom's "brightmaps" do the same job and can serve as a reference for which pixels should glow. Hand-painted overrides go in `assets/textures/overrides/` and win over generated maps.
- **Material JSON:** it also writes the `"materials"` asset block (one `lit` material per texture), so nobody hand-writes 50 material entries. The level and prefab JSON only reference materials by name.
- **Sampling:** all Freedoom textures use a `GL_NEAREST` mag filter and nearest-mipmap-linear min filter to keep the pixel-art look. No upscaling by default (suggestion 5 covers the optional learned upscale).

**Sky.** Doom skies are wide strips (e.g. 256x128) meant to wrap around the horizon, not equirectangular images. The sky shader therefore uses **cylindrical mapping**: `u = atan(dir.z, dir.x) / (2*pi) * repeats`, `v` from `dir.y` over a limited vertical range, fading into a flat color sampled from the strip's top and bottom rows above and below that range. A `"mapping": "cylindrical" | "equirectangular"` setting in the renderer's `"sky"` JSON keeps both options.

**Scale.** One sprite or texture pixel is one Doom map unit. A single `"metersPerDoomUnit"` setting in the config (Doom's player is 56 units tall, so ~1/32 gives a sensible human height) is applied to sprite quads, extruded meshes and the grid `cellSize` (64 units = one wall texture width is a natural cell).

**License (BSD 3-clause, from `COPYING.adoc`).** It allows use in a closed-source, even commercial, project, provided:

- any distributed source keeps the copyright notice;
- any distributed binary reproduces the copyright notice, the license conditions and the disclaimer in its documentation, which means shipping `assets/freedoom/COPYING.adoc` and `CREDITS`, mentioning them in the README, and adding a credits line in the game's menu;
- the Freedoom name and contributors' names are not used to endorse or promote the game. Don't call the game "Freedoom" or brand it with their logo.
  If the project is later open-sourced, nothing changes: the submodule simply points at the public Freedoom repo.

### 3D. Sprites in a 3D engine

**Enemies as billboards.**

- Each enemy is an entity with a `SpriteRendererComponent { "atlas": "poss", "material": "poss_lit", "animation": "walk" }`. The quad is **Y-axis-locked** (cylindrical billboard): it turns to face the camera horizontally but stays upright, as in Doom. The vertex shader builds it from the entity position and the camera's right vector, so the CPU only submits one point per sprite.
- **Rotation choice:** take the angle between the enemy's facing direction and the direction from the enemy to the camera, split it into 8 sectors of 45 degrees, and use that sector's rotation image (or the mirrored image with flipped U when the sidecar says so). The player then sees the side or back of an enemy that isn't facing them, which also makes the AI's movement readable.
- **Animation:** frame letters map to states in the prefab JSON, following Doom's convention for these actors: walk = A-D, attack = E-F, pain = G, death = H onwards. A small `SpriteAnimationSystem` advances frames on a per-state timer, driven by the brain's output and the game logic (pain on hit, death at 0 health).
- **Origin:** the sidecar's offset puts the sprite's feet on the floor and centers it on the entity, so sprites with different sizes don't float or slide.
- **Lighting:** sprites use the same `LitMaterial` (albedo + generated maps) with the normal pointing back toward the camera, so ceiling lights, the flashlight and muzzle flashes light them like the walls. Fireball sprites use their emissive map and carry a point light.
- **Transparency:** alpha-tested (`alphaThreshold`, `discard` in the shader) rather than blended, so sprites write depth and need no far-to-near sort. Blending is kept for real transparent things (glass, smoke).
- **Collision and hit tests:** sprites get a vertical cylinder or AABB collider from the prefab, never per-pixel tests. Hitscan ray-picking uses that collider.
- **AI view:** the enemy-view pass (4.3) always draws sprites, including a marine sprite for the player, whatever the main view shows.

**Weapons and pickups as extruded meshes (`tools/sprite_to_mesh.py`).**

- Turns a sprite into a real 3D OBJ: every opaque pixel becomes a voxel one pixel deep (or N pixels for weapons), neighboring faces between opaque pixels are removed, and coplanar faces are merged into larger quads. UVs point back into the sprite image, so the mesh uses the same albedo and generated maps.
- Use it for pickups (keycard, health, ammo, armor) that bob and spin, and for the first-person weapon, which is a child entity of the camera as in Phase 2. This keeps the Doom look and still satisfies the 3D models requirement with real geometry that is lit and casts specular highlights.
- Not used for enemies: an extruded sprite looks like a cardboard cutout from the side. The 3D-model fallback for enemies is a CC0 low-poly model retextured with a Freedoom-style palette.

### Phase 3 definition of done

- [ ] Every row in the requirement coverage table can be demoed in under 3 minutes.
- [ ] No scene data in C++: grep for hard-coded positions and colors in `source/`.
- [ ] Runs at 60 FPS on a laptop iGPU with at least 8 lights.
- [ ] The report PDF and 3 screenshots are in `docs/`.

---

## 4. Enemy AI

### 4.1 One interface, several brains

```cpp
struct BrainInput  { bool target_known, target_visible; float target_bearing, target_distance;
                     bool can_attack;
                     float whiskers[WHISKER_COUNT]; // free distances around the body, normalized 0..1
                     float health, damage_taken; };
struct BrainOutput { float turn, forward, strafe; bool attack; }; // to flee: a negative forward

struct IEnemyBrain { virtual BrainOutput think(const BrainInput&, float delta_time) = 0; };
struct FSMBrain       : public IEnemyBrain { /* idle -> chase -> attack */ };
class MLPBrain        : public IEnemyBrain { /* small dense net, weights from a file */ };
class PixelPolicyBrain: public IEnemyBrain { /* optional: pretrained CNN on a rendered view */ };
class ConnectomeBrain : public IEnemyBrain { /* optional: fly brain LIF simulation */ };
```

- `BrainComponent { "type": "Brain", "kind": "fsm" | "mlp" | "pixel" | "connectome", "weights": "assets/brains/grunt.bin", ... }`. The choice sits in the scene file, which keeps the "no hard-coded data" rule, and lets different enemy types in the same level use different brains.
- The senses are computed by `EnemyAISystem` with **ray casts against the collision grid** (a fan of 8-16 whiskers plus a line-of-sight ray to the player). That reuses the collision code.
- The game logic stays in control: brains only propose movement and an attack intent; damage, range checks and cooldowns are applied by the game systems, so a misbehaving brain can't break the game.
- `FSMBrain` is built first and is the fallback for every other kind.

### 4.2 What exists as open-source pretrained FPS models

Searched for open models trained on first-person shooters. Summary of what is usable:

| Source                                                                                                                                                                                                                                                                   | What it is                                                                               | Input / output                                                                                                                              | Fit for us                                                                                                                                                                                                |
| ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | ---------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| **Sample Factory ViZDoom checkpoints** on Hugging Face, e.g. `andrewzhang505/doom_deathmatch_bots`, `andrewzhang505/doom-duel-selfplay`, and community uploads from the HF Deep RL course (`RyanAA/rl_course_vizdoom_doom_deathmatch_bots`, `MattStammers/vizdoom_duel`) | APPO agents trained on Doom deathmatch / duel via ViZDoom. PyTorch, MIT-licensed library | **128x72 RGB frames** -> `convnet_simple` conv encoder -> 512-unit GRU -> discrete action heads (move, strafe, turn, attack, weapon select) | Best-trained FPS policies available. Pixel input means we must render the enemy's view (see 4.3). Trained in ViZDoom, which uses Freedoom art by default, so with Freedoom assets the visual gap is small |
| **Arnold** (Lample & Chaplot, AAAI 2017; PyTorch reimplementation with 5 pretrained models, including ViZDoom competition winners)                                                                                                                                       | DQN/DRQN agent with separate navigation and combat networks                              | pixel frames (+ game features during training) -> Doom actions                                                                              | Same pixel-input and domain-gap issues, older code                                                                                                                                                        |
| **Hugging Face Snowball Fight** (Unity ML-Agents, ONNX)                                                                                                                                                                                                                  | 1v1 shooter-style multi-agent environment with a trained policy                          | **ray-cast sensors** + small MLP -> discrete move/rotate/shoot                                                                              | Closest in input form to our whisker rays, but the observation layout is tied to Unity's ray sensor, so the weights can't be dropped in as-is                                                             |
| IntelAct, F1 (ViZDoom 2016 winners)                                                                                                                                                                                                                                      | competition agents                                                                       | pixels                                                                                                                                      | no public weights found                                                                                                                                                                                   |

Conclusion: there is **no pretrained shallow MLP for a shooter whose observation format matches our engine**. The pretrained options are pixel CNNs tied to Doom visuals. Since we are using Freedoom art, we do both: run a Sample Factory policy directly (option A, 4.3) and train our own shallow MLP (option B, 4.4), with A acting as a teacher for B (4.5).

Before using any checkpoint: check its license on the model card, load `.pth` files only once inside a throwaway Python environment (they are pickle files and can execute code), and convert to ONNX there. The game only ever loads the ONNX file.

### 4.3 Option A: pretrained Sample Factory policy with "enemy vision"

- **Render the enemy's view**: each pixel-brain enemy owns a hidden camera; every ~100 ms (Sample Factory Doom agents use frameskip, so ~10 decisions per second matches their training) the renderer draws that camera into a **128x72 FBO**. This reuses the render-to-texture path we already need for post-processing, so it is a graphics feature in its own right.
- Read the pixels back with a **pixel buffer object** (async `glReadPixels` into a PBO, mapped a frame later) so the GPU never stalls.
- Run the network with **ONNX Runtime (C++ API)** on a worker thread. Keep the GRU hidden state per enemy. Map the discrete action heads to `BrainOutput` (turn left/right, forward/back, strafe, attack) and ignore weapon-select.
- Round-robin: only 1-2 enemies think per frame. A small conv net plus a 512 GRU is a few milliseconds on CPU.
- **Debug view**: show the 128x72 "what the enemy sees" texture as a picture-in-picture quad on the HUD. Good presentation material.
- **AI view render pass**: the enemy-view render does not have to match what the player sees. It uses a separate, simpler pass that is as close to ViZDoom's output as possible: Freedoom textures, Doom-style flat sector lighting instead of our lit shader, the 8-bit palette applied as a post step, and the **player drawn as a Freedoom marine sprite** (the agents were trained against other marines). The player's own view keeps the full lighting and post-processing.
- **Remaining gap**: our geometry (grid walls, 3D props, real perspective with looking up/down) is still not Doom's renderer. Check it early: render a few enemy views, put them next to ViZDoom frames, and run the policy in a test room. If it behaves badly, fine-tune it in ViZDoom on our own levels (4.5).
- **Movement matching**: the policy's actions assume Doom's movement. Set enemy move speed, strafe speed and turn rate in the prefab JSON to Doom's values (scaled to our units), otherwise its learned aiming and dodging won't line up.

### 4.4 Option B: our own shallow MLP

- **Network**: observation (16 rays + bearing sin/cos + distance + visible + health + damage, about 22 floats) -> 64 tanh -> 64 tanh -> outputs (turn, forward, strafe as tanh; attack and flee as sigmoid). Roughly 6k parameters.
- **Runtime**: the forward pass is two matrix-vector products in plain C++ (~40 lines, no dependency). Weights live in `assets/brains/*.bin` or JSON, referenced from the scene file. Cheap enough to run every frame for every enemy.
- **Training** (`tools/train_policy.py`), in order of effort:
  1. **Behavior cloning**: log `(BrainInput, BrainOutput)` pairs from `FSMBrain` and from our own play sessions (a "record" key writes the player's input as the action), then fit the MLP with plain supervised learning. A few minutes on a laptop. Mixing in human data gives enemies less robotic movement than the FSM.
  2. **Distillation from option A**: see 4.5. This is the main overlap between the two options.
  3. **Reinforcement learning in ViZDoom**: fine-tune the MLP with PPO on vector observations built from ViZDoom's game state (4.5), starting from the cloned/distilled weights. Reward: damage dealt, staying alive, penalty for wall bumps and for standing in the open. This replaces writing our own Python mirror of the game.
  4. **Neuroevolution** (no Python at all): run many headless matches in the engine, mutate weights, keep the best. Slower, but needs nothing beyond the C++ we already have.
- **Variants for free**: different weight files give different enemy personalities (aggressive rusher vs cautious strafer) from the same code, configured per prefab in JSON.

### 4.5 Where A and B overlap: ViZDoom as the shared training ground

Using Freedoom assets means ViZDoom can serve as the training and evaluation environment for both options, and A can teach B.

- **Shared observation format.** ViZDoom exposes, per step, the screen, a **depth buffer**, a **labels buffer** (per-object IDs with screen bounding boxes), the object list with world positions, and game variables (health, ammo, position, angle). From these, a Python wrapper builds exactly our `BrainInput`:
  - whisker rays: sample the depth buffer along the screen's center row at N columns (or cast rays against the map lines from the object positions, which also covers directions behind the agent),
  - target bearing/distance/visible: from the target's position relative to the agent and whether it appears in the labels buffer,
  - health and damage taken: from game variables.
- **Shared action format.** `BrainOutput` is defined to map one-to-one onto ViZDoom buttons: `MOVE_FORWARD/BACKWARD`, `MOVE_LEFT/RIGHT`, `TURN_LEFT_RIGHT_DELTA`, `ATTACK`. Both brains then speak the same action space as the engine.
- **Teacher-student distillation (A -> B).** Run the pretrained Sample Factory agent in ViZDoom. At every step, log our vector `BrainInput` alongside the action the teacher picked from pixels. Train the MLP on those pairs. Then iterate with **DAgger**: let the MLP drive, keep asking the teacher what it would have done in the states the MLP actually reaches, add those to the dataset, retrain. The result is a ~6k-parameter MLP that imitates a ~1M-parameter pixel CNN, which runs every frame for every enemy for free.
- **Our levels inside ViZDoom.** `grid_to_udmf.py` converts our ASCII grid levels into UDMF (Doom's text map format) with Freedoom textures, so A can be fine-tuned and B can be distilled and trained on the exact layouts the game ships. Optional: start on ViZDoom's built-in deathmatch maps and only add this if transfer to our levels is poor.
- **Shared evaluation.** The same test maps and the same metrics (kills, damage dealt, deaths, time stuck on walls) for FSM, A and B, in ViZDoom and in our engine. That comparison table, plus the enemy-view picture-in-picture, is the AI part of the presentation.
- **Not required to overlap.** A can run in the game without ever training B, and B can be trained purely from behavior cloning on our own recordings. The overlap is the cheapest way to get a good B, not a dependency.

### 4.6 Option C: fruit fly connectome brain (experimental)

- The full adult fly connectome (FlyWire) is about **140k neurons and ~50M synapses**. Published whole-brain models (e.g. Shiu et al., _Nature_ 2024, a leaky integrate-and-fire model in Brian2) run far slower than real time, so the whole brain is out of reach at 60 FPS.
- Instead: an **offline-extracted sub-circuit** (sensory inputs -> a few hops -> descending motor neurons, pruned by synapse count to ~1-5k neurons), simulated as **LIF neurons in C++** on a worker thread, with one brain shared by all connectome enemies (or 2-3 instances, round-robin).
- **Offline pipeline** (`tools/extract_connectome.py`, run once, binary committed):
  1. Download the FlyWire connectivity and annotation tables from Codex (free account; **check the data license and cite it** in the README and report).
  2. Input groups: left/right visual projection neurons (or mechanosensory groups) driven with Poisson spikes. Left/right imbalance encodes the player's bearing; wall rays drive "obstacle" groups.
  3. Output groups: published descending-neuron candidates, e.g. **DNa02** (steering), **P9** (forward walking), **MDN** (backward walking), **Giant Fiber** (escape, used as flee/dodge). Verify the exact cell IDs in Codex; don't trust names from memory.
  4. Keep neurons on paths of at most 3 hops between inputs and outputs, prune connections under 5 synapses, sign each neuron excitatory/inhibitory from its neurotransmitter prediction.
  5. Export a binary **CSR** file (`row_ptr, col_idx, weight`) plus input/output neuron indices.
- **Runtime**: LIF update at `dt = 0.5-1 ms` with event-driven propagation (only spiking neurons push their outgoing row). 20-50 brain steps per game frame on a `std::thread`; the main thread reads the latest `BrainOutput` through an atomic double buffer, so a slow brain never drops frames.
- **Readout**: output-group firing rates low-pass filtered (~100 ms), then `turn = k*(rate_R - rate_L)`, `forward = rate_P9 - rate_MDN`, `flee = rate_GF > threshold`.
- **Debug view** (ImGui): a raster plot of the output groups next to the enemy's actual movement.
- Ships only if an enemy visibly turns toward the player and moves sensibly in a test room; otherwise it stays as a test-room showcase.

### 4.7 Player "demo mode"

Any brain can drive the player: attach it with the targets set to the **nearest enemy or pickup**, writing into a virtual input instead of the keyboard. Toggle with `F1`. It doubles as an attract mode on the menu screen, and is a quick way to compare brains side by side.

---

## 5. Suggestions: other ways to bring modern AI into the game

Ordered by how much they help the grade versus how much they cost.

1. **Neural post-processing pass (graphics-graded).** Train a tiny image-to-image CNN offline (e.g. three 3x3 conv layers, 8 channels) for a stylization effect, such as "make our render look like a dithered retro palette" or a learned 2x upscaler for a low-res render target. Bake the trained weights into GLSL constants and run each layer as a fullscreen fragment-shader pass over ping-pong FBOs. It satisfies the post-processing requirement, exercises multi-pass FBO rendering, and is a strong discussion topic. Low risk: if it looks bad, the hand-written pixelation effect is still there.
2. **Enemy vision from the render pipeline** (section 4.3). Even without a neural policy, rendering a low-res view per enemy and using it for a cheap visibility test (count player-colored pixels in an ID buffer) is a graphics-based "perception" system that is easy to demo.
3. **Learned enemies via behavior cloning** (section 4.4). Small, self-contained, and easy to explain: "the enemies were trained on recordings of us playing."
4. **Procedural levels from a language model (offline).** Prompt an LLM to produce levels in our ASCII grid format, then run a validator script (flood fill: player can reach the keycard, the door and the exit; enemy count and light count within limits). Valid levels are committed as normal JSON, so nothing changes at runtime. Gives more content for little effort.
5. **AI-assisted PBR maps (offline).** Freedoom textures are small, palettized albedo images. A learned upscaler (2x or 4x) plus a material-map estimator can produce better roughness/AO/specular maps than the heuristic script. Credit the tools in the README and check the license on their outputs; the heuristic `make_pbr_maps.py` stays as the fallback.
6. **On-device LLM enemy chatter (fun, but last).** A small local model (0.5-1B parameters via llama.cpp) generating short radio barks from game events ("lost sight of target", "taking fire"), produced asynchronously with canned lines as fallback, shown on the HUD with a bitmap font. Adds a large dependency and model file to the submission, so only if everything else is done.

---

## 6. Risks

| Risk                                                      | Mitigation                                                                                                                                                                                    |
| --------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Scope creep (art, audio, levels, AI)                      | grid levels, CC0 assets, max 2 levels, audio only if everything else is done                                                                                                                  |
| Learned or connectome AI behaves badly                    | `FSMBrain` is built first and is the default in every level; other brains are opt-in per prefab                                                                                               |
| Pretrained checkpoints are unsafe or unlicensed           | load pickles only in a throwaway environment, convert to ONNX, check the model card license, credit in the README                                                                             |
| Asset licensing                                           | use Freedoom (BSD 3-clause), never the original id WADs; ship `COPYING.adoc` and `CREDITS`, credit in the README, report and in-game credits; don't use the Freedoom name to promote the game |
| Sprite enemies questioned under the 3D models requirement | ask the TA early; a 3D enemy model can replace the sprite in the main view while the AI view keeps sprites                                                                                    |
| Pixel policy doesn't transfer to our renderer             | AI view pass mimics ViZDoom; fine-tune on our levels in ViZDoom; the distilled MLP (B) and the FSM remain as fallbacks                                                                        |
| Pixel policy costs frame time                             | round-robin enemy views, async PBO readback, inference on a worker thread                                                                                                                     |
| Each student graded individually                          | everyone makes their own commits on the features they build, and the report lists contributions                                                                                               |
| Transparency/blending bugs                                | dedicated test scene, and depth mask off for transparent objects                                                                                                                              |

---

## References

- Sample Factory and its Hugging Face integration: https://huggingface.co/docs/hub/sample-factory
- Sample Factory paper (Petrenko et al., 2020): https://arxiv.org/abs/2006.11751
- Sample Factory deathmatch config (128x72, `convnet_simple`, GRU 512): https://huggingface.co/andrewzhang505/doom_deathmatch_bots/blob/main/cfg.json
- HF Deep RL course, Sample Factory on Doom: https://huggingface.co/deep-rl-course/unit8/hands-on-sf
- Arnold paper: https://ojs.aaai.org/index.php/AAAI/article/view/10534 , code: https://github.com/puzhao8/arnold
- Snowball Fight (ML-Agents): https://huggingface.co/ThomasSimonini/ML-Agents-SnowballFight-1vs1
- ViZDoom FAQ (ships freedoom2.wad as default assets): https://vizdoom.farama.org/faq/
- ViZDoom default scenarios: https://vizdoom.farama.org/environments/default/
- Freedoom (3-clause BSD): https://github.com/freedoom/freedoom , https://doomwiki.org/wiki/Freedoom
- Doom sprite naming (frames, rotations, mirroring): https://doomwiki.org/wiki/Sprite
- Doom wall texture composition: https://doomwiki.org/wiki/TEXTURE1_and_TEXTURE2
