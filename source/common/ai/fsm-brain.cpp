#include "fsm-brain.hpp"

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

static const float CLOSE_ENOUGH = 3.0f; // world units: no need to walk closer to a visible player
static const float FREE_WHISKER = 0.4f; // a whisker shorter than this means the way is blocked
static const float CLEAR_WHISKER = 0.8f; // and longer than this, that a detour is over
static const float DETOUR_TIME = 1.0f;   // seconds
static const float WHISKER_ANGLE = glm::two_pi<float>() / WHISKER_COUNT;

// Can the body walk at this angle? Asks the whisker nearest to it.
static bool is_free(const BrainInput& input, float angle, float needed = FREE_WHISKER) {
    int index = (int)std::round(angle / WHISKER_ANGLE) % WHISKER_COUNT;
    if(index < 0) index += WHISKER_COUNT;
    return input.whiskers[index] > needed;
}

BrainOutput FSMBrain::think(const BrainInput& input, float delta_time) {
    // 1. Which state are we in now?
    if(!input.target_known) state = State::IDLE;
    else if(input.can_attack) state = State::ATTACK;
    else state = State::CHASE;

    // 2. What does that state do?
    BrainOutput output;
    if(state == State::IDLE) return output;

    // Both others turn to the player: at full speed, slowing down for the last few degrees
    output.turn = glm::clamp(input.target_bearing * 6.0f, -1.0f, 1.0f);
    if(state == State::ATTACK) {
        output.attack = std::abs(input.target_bearing) < glm::radians(10.0f);
        return output;
    }
    float angle;
    bool arrived = input.target_visible && input.target_distance < CLOSE_ENOUGH;
    if(!arrived && find_way(input, delta_time, angle)) {
        output.forward = std::cos(angle);
        output.strafe = -std::sin(angle); // positive angles are to the left, positive strafe to the right
    }
    return output;
}

bool FSMBrain::find_way(const BrainInput& input, float delta_time, float& angle) {
    angle = input.target_bearing;
    detour_time -= delta_time;
    if(!is_free(input, angle)) detour_time = DETOUR_TIME; // start one, or keep going
    // During a detour the direct way must be clear for longer. With a single limit, it would turn
    // back at a corner as soon as the way opens, be blocked again by that step, and never get past.
    if(is_free(input, angle, detour_time > 0.0f ? CLEAR_WHISKER : FREE_WHISKER)) {
        detour_time = 0.0f;
        detour_side = 0;
        return true;
    }

    // Try angles further and further from the target. A new detour takes the side that needs the
    // smaller turn; one that already started keeps its side.
    for(int step = 1; step <= WHISKER_COUNT / 2; step++) {
        for(int side : {1, -1}) {
            if(detour_side != 0 && side != detour_side) continue;
            angle = input.target_bearing + side * step * WHISKER_ANGLE;
            if(!is_free(input, angle)) continue;
            detour_side = side;
            return true;
        }
    }
    return false;
}
