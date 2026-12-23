#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "ecs/world.hpp"

// Turns a level drawn as text (the scene file's "level" block) into entities:
//
//   "level": {
//     "cellSize": 64, "wallHeight": 128,                      // in Doom units (texture pixels)
//     "walls":  { "#": "startan3" },                          // symbol -> material
//     "floors": { ".": { "floor": "floor4_8", "ceiling": "ceil3_5" },
//                 ",": { "floor": "floor7_1" } },             // no ceiling: open to the sky
//     "spawns": { "P": "player", "L": "ceiling_light" },      // symbol -> prefab
//     "grid": [ "#######",
//               "#..L..#",
//               "#..P..#",
//               "#######" ]
//   }
//
// The grid is a map seen from above: columns go toward +X, rows toward +Z, and its top-left corner
// is the world's origin. A space is nothing at all. The floor's top is at y = 0.
struct LevelBuilder {
    // Creates the level's entities. Call after the assets are loaded and world->prefabs is set.
    void build(World* world, const nlohmann::json& level, float meters_per_doom_unit);

private:
    // A rectangle of cells, from (column, row), that all have the same symbol
    struct CellRectangle {
        char symbol;
        int column, row, width, depth;
    };

    World* world = nullptr;
    float meters_per_doom_unit = 1.0f;
    float cell_size = 0.0f, wall_height = 0.0f; // in world units
    std::vector<std::string> grid; // every row has the same length
    int column_count = 0, row_count = 0;
    int box_count = 0; // to give every generated mesh its own name

    // The symbol of a cell, or ' ' outside the grid
    char get_cell(int column, int row) const;
    // Replaces every spawn symbol with the floor symbol next to it, so the floor continues under it
    void replace_spawns_with_floor(const nlohmann::json& walls, const nlohmann::json& floors);
    // Covers all the cells whose symbol is a key of `symbols` with as few rectangles as it can easily find
    std::vector<CellRectangle> merge_cells(const nlohmann::json& symbols) const;
    // Adds a static box with a collider over a rectangle of cells, between two heights
    void add_box(const std::string& name, const CellRectangle& cells, float bottom, float top, const std::string& material_name);
};
