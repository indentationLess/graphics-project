#include "level-builder.hpp"

#include <stdio.h>
#include <algorithm>

#include "asset-loader.hpp"
#include "components/collider.hpp"
#include "components/mesh-renderer.hpp"
#include "deserialize-utils.hpp"
#include "mesh/mesh-utils.hpp"

// How thick the floor and ceiling boxes are, in world units. Never visible.
static const float SLAB_THICKNESS = 0.5f;

static bool has_symbol(const nlohmann::json& symbols, char symbol) {
    return symbols.contains(std::string(1, symbol));
}

char LevelBuilder::get_cell(int column, int row) const {
    if(column < 0 || column >= column_count || row < 0 || row >= row_count) return ' ';
    return grid[row][column];
}

void LevelBuilder::build(World* world, const nlohmann::json& level, float meters_per_doom_unit) {
    if(!level.is_object()) return; // a scene without a level
    this->world = world;
    this->meters_per_doom_unit = meters_per_doom_unit;
    cell_size = level.value("cellSize", 64.0f) * meters_per_doom_unit;
    wall_height = level.value("wallHeight", 128.0f) * meters_per_doom_unit;
    box_count = 0;
    nlohmann::json walls = level.value("walls", nlohmann::json::object());
    nlohmann::json floors = level.value("floors", nlohmann::json::object());
    nlohmann::json spawns = level.value("spawns", nlohmann::json::object());

    // 1. Read the grid, and fill short rows with spaces so it becomes a full rectangle
    grid = level.value("grid", std::vector<std::string>());
    row_count = (int)grid.size();
    column_count = 0;
    for(const std::string& row : grid) column_count = std::max(column_count, (int)row.size());
    for(std::string& row : grid) row.resize(column_count, ' ');

    // 2. Spawns: put each symbol's prefab in the middle of its cell. The prefab's own position is
    //    kept as an offset from there (a ceiling light hangs at y = 3.9).
    for(int row = 0; row < row_count; row++) {
        for(int column = 0; column < column_count; column++) {
            char symbol = grid[row][column];
            if(symbol == ' ' || has_symbol(walls, symbol) || has_symbol(floors, symbol)) continue;
            if(!has_symbol(spawns, symbol)) {
                printf("Level: unknown symbol '%c' at row %d, column %d\n", symbol, row, column);
                continue;
            }
            nlohmann::json entity = world->expand_prefab({{"prefab", spawns[std::string(1, symbol)]}});
            glm::vec3 position = read_vec3(entity, "position", glm::vec3(0.0f));
            position.x += (column + 0.5f) * cell_size;
            position.z += (row + 0.5f) * cell_size;
            entity["position"] = {position.x, position.y, position.z};
            world->deserialize(nlohmann::json::array({entity}));
        }
    }
    replace_spawns_with_floor(walls, floors);

    // 3. A floor next to nothing is a hole in the level: the player could walk out and fall forever
    for(int row = 0; row < row_count; row++)
        for(int column = 0; column < column_count; column++)
            if(has_symbol(floors, grid[row][column]) &&
               (get_cell(column - 1, row) == ' ' || get_cell(column + 1, row) == ' ' ||
                get_cell(column, row - 1) == ' ' || get_cell(column, row + 1) == ' '))
                printf("Level: the floor at row %d, column %d has no wall beside it\n", row, column);

    // 4. Walls, floors and ceilings: neighboring cells become one box, which means fewer draw
    //    calls and fewer colliders
    for(const CellRectangle& cells : merge_cells(walls))
        add_box("wall", cells, 0.0f, wall_height, walls[std::string(1, cells.symbol)].get<std::string>());
    for(const CellRectangle& cells : merge_cells(floors)) {
        const nlohmann::json& floor = floors[std::string(1, cells.symbol)];
        if(floor.contains("floor"))
            add_box("floor", cells, -SLAB_THICKNESS, 0.0f, floor["floor"].get<std::string>());
        if(floor.contains("ceiling"))
            add_box("ceiling", cells, wall_height, wall_height + SLAB_THICKNESS, floor["ceiling"].get<std::string>());
    }
    printf("Built a %dx%d level from %d boxes\n", column_count, row_count, box_count);
}

void LevelBuilder::replace_spawns_with_floor(const nlohmann::json& walls, const nlohmann::json& floors) {
    // Each pass resolves the spawns that touch a floor. Spawns that only touch other spawns get
    // theirs in the next pass, so repeat until a pass changes nothing.
    bool changed = true;
    while(changed) {
        changed = false;
        for(int row = 0; row < row_count; row++) {
            for(int column = 0; column < column_count; column++) {
                char& symbol = grid[row][column];
                if(symbol == ' ' || has_symbol(walls, symbol) || has_symbol(floors, symbol)) continue;
                const char neighbors[4] = {get_cell(column - 1, row), get_cell(column + 1, row),
                                           get_cell(column, row - 1), get_cell(column, row + 1)};
                for(char neighbor : neighbors) {
                    if(!has_symbol(floors, neighbor)) continue;
                    symbol = neighbor;
                    changed = true;
                    break;
                }
            }
        }
    }
}

std::vector<LevelBuilder::CellRectangle> LevelBuilder::merge_cells(const nlohmann::json& symbols) const {
    std::vector<CellRectangle> rectangles;
    std::vector<std::string> remaining = grid; // cells that were already covered become ' '
    for(int row = 0; row < row_count; row++) {
        for(int column = 0; column < column_count; column++) {
            char symbol = remaining[row][column];
            if(symbol == ' ' || !has_symbol(symbols, symbol)) continue;

            // Grow to the right as far as the symbol continues...
            int width = 1;
            while(column + width < column_count && remaining[row][column + width] == symbol) width++;
            // ...then down, as long as the whole next row of the rectangle has the symbol too
            int depth = 1;
            while(row + depth < row_count &&
                  remaining[row + depth].compare(column, width, std::string(width, symbol)) == 0) depth++;

            for(int i = 0; i < depth; i++) remaining[row + i].replace(column, width, std::string(width, ' '));
            rectangles.push_back({symbol, column, row, width, depth});
        }
    }
    return rectangles;
}

// The size in pixels of a material's main texture (0 if it has none)
static glm::vec2 get_texture_size(const Material* material) {
    const Texture2D* texture = nullptr;
    if(auto lit = dynamic_cast<const LitMaterial*>(material)) texture = lit->albedo.texture;
    else if(auto textured = dynamic_cast<const TexturedMaterial*>(material)) texture = textured->texture;
    return texture ? glm::vec2(texture->width, texture->height) : glm::vec2(0.0f);
}

void LevelBuilder::add_box(const std::string& name, const CellRectangle& cells, float bottom, float top, const std::string& material_name) {
    glm::vec3 min = glm::vec3(cells.column * cell_size, bottom, cells.row * cell_size);
    glm::vec3 max = glm::vec3((cells.column + cells.width) * cell_size, top, (cells.row + cells.depth) * cell_size);
    Material* material = AssetLoader<Material>::get(material_name);

    // One texture pixel is one Doom unit, whatever the box's size
    glm::vec2 texture_size = get_texture_size(material) * meters_per_doom_unit;
    if(texture_size.x <= 0.0f || texture_size.y <= 0.0f) texture_size = glm::vec2(cell_size);

    // Every box has its own mesh. The AssetLoader owns it, so it is freed with the other assets.
    Mesh* mesh = new Mesh();
    *mesh = create_box(min, max, texture_size);
    AssetLoader<Mesh>::add("level_box_" + std::to_string(box_count++), mesh);

    Entity* entity = world->add_entity();
    entity->name = name + " (" + material_name + ")";
    entity->position = (min + max) * 0.5f;
    MeshRendererComponent* renderer = entity->add_component<MeshRendererComponent>();
    renderer->mesh = mesh;
    renderer->material = material;
    ColliderComponent* collider = entity->add_component<ColliderComponent>();
    collider->size = max - min;
    collider->is_static = true;
}
