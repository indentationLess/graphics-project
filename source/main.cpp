// Starts the game: picks the config file and runs the application in its first state.
//
// Usage: game [config.json]   (defaults to config/phase2-test.json; format: docs/SCENE_FORMAT.md)
// Controls: F5 reloads the config file (saving it also reloads), ESC quits,
//           P prints what the center of the screen points at (debug).
//   Player scenes:      the mouse looks around, WASD to walk, Shift to run, Space to jump, E to use (locked doors),
//                       left mouse button to shoot, F for the flashlight.
//   Free camera scenes: hold the LEFT mouse button to look around, WASD to move, Q/E up/down, Shift to run.

#include "common/application.hpp"
#include "states/play-state.hpp"

int main(int argc, char** argv) {
    const char* config_path = argc > 1 ? argv[1] : CONFIG_DIR "phase2-test.json";

    Application application;
    application.register_state<PlayState>("play");
    return application.run(config_path, "play");
}
