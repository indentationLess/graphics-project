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

add_executable(game main.cpp vendor/glad/src/gl.c)
target_include_directories(game PRIVATE
   vendor/glfw/include
   vendor/glad/include
)
target_link_libraries(game PRIVATE glfw)
target_compile_definitions(game PRIVATE
   _CRT_SECURE_NO_WARNINGS
   GL_SILENCE_DEPRECATION
   SHADER_DIR="${CMAKE_SOURCE_DIR}/shaders/"   # Absolute path, so the game runs from any working directory
)
