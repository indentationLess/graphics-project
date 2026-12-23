#pragma once

#include <string>

#include "../ecs/component.hpp"

// Creates an empty component from its scene-file "type" (e.g. "Mesh Renderer").
// Returns nullptr (and prints a message) for an unknown type. The caller owns the result.
// To add a new component type, add one line to the table in component-registry.cpp.
Component* create_component(const std::string& type);
