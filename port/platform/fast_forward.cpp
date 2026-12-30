#include <kf/platform/fast_forward.h>

namespace kf {

bool fast_forward_update(FastForward *state, const FastForwardInput &input) {
    if (!input.pad_bound) {
        *state = {};
        return input.held;
    }
    if (state->pad_down && !input.pad_held)
        state->toggled = !state->toggled;
    state->pad_down = input.pad_held;
    return input.held || state->toggled;
}

void fast_forward_cancel_press(FastForward *state) {
    state->pad_down = false;
}

} // namespace kf
