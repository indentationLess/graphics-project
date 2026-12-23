cmake_minimum_required(VERSION 3.20)
project(GraphicsProject VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_USE_HYBRID_HPG ON CACHE BOOL "" FORCE)     # Use the high performance GPU if available
add_subdirectory(vendor/glfw EXCLUDE_FROM_ALL)

# Added a new .cpp file? Add it to this list, CMake only compiles files it knows about.
add_executable(game
   source/main.cpp
   source/common/application.cpp
   source/states/play-state.cpp
   source/common/shader/shader.cpp
   source/common/mesh/mesh-utils.cpp
   source/common/texture/texture-utils.cpp
   source/common/material/pipeline-state.cpp
   source/common/material/material.cpp
   source/common/asset-loader.cpp
   source/common/sprite/sprite-atlas.cpp
   source/common/ai/fsm-brain.cpp
   source/common/ui/font.cpp
   source/common/systems/postprocess.cpp
   source/common/systems/hud-renderer.cpp
   source/common/ui/canvas.cpp
   source/states/menu-state.cpp
   source/common/systems/combat.cpp
   source/common/systems/enemy-ai.cpp
   source/common/systems/projectile.cpp
   source/common/level-builder.cpp
   source/common/ecs/entity.cpp
   source/common/ecs/world.cpp
   source/common/components/component-registry.cpp
   source/common/systems/free-camera-controller.cpp
   source/common/systems/player-controller.cpp
   source/common/systems/collision.cpp
   source/common/systems/door.cpp
   source/common/systems/weapon.cpp
   source/common/systems/game-logic.cpp
   source/common/systems/forward-renderer.cpp
   vendor/glad/src/gl.c
)
target_include_directories(game PRIVATE
   source
   vendor/glfw/include
   vendor/glad/include
   vendor/glm              # math: vectors, matrices, quaternions
   vendor/stb              # stb_image: decodes PNG/JPG files
   vendor/tinyobjloader    # parses .obj model files
   vendor/json             # nlohmann/json: reads the scene and config files
)
target_link_libraries(game PRIVATE glfw)
target_compile_definitions(game PRIVATE
   _CRT_SECURE_NO_WARNINGS
   GL_SILENCE_DEPRECATION
   ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets/"   # Absolute paths, so the game runs from any working directory
   CONFIG_DIR="${CMAKE_SOURCE_DIR}/config/"
)
