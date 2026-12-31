#ifndef KF_PLATFORM_FAST_FORWARD_H
#define KF_PLATFORM_FAST_FORWARD_H
// When the game runs fast (Action::fast_forward). A key or a mouse button
// holds it: fast while it is down. A pad button toggles it, since holding a
// stick in while steering with it is awkward.
//
// The pad toggles on release, not on press: with R3 bound, R3 then L3 is the
// menu chord, and opening the menu cancels the press before it ends.
namespace kf {

struct FastForward {
    bool toggled = false;    // a pad press left it on
    bool pad_down = false;   // a pad press is under way
};

struct FastForwardInput {
    bool held;        // by a key, a mouse button or a mod
    bool pad_held;
    bool pad_bound;   // some pad control has the action
};

// Whether the game runs fast with this input; call it once a poll. With no pad
// control left to turn the toggle off again, it is off.
[[nodiscard]] bool fast_forward_update(FastForward *state, const FastForwardInput &input);
// Forgets a pad press under way, whose release will not be seen. The toggle stays.
void fast_forward_cancel_press(FastForward *state);

} // namespace kf
#endif
