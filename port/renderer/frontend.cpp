#include <kf/renderer/backend.h>
#include <kf/renderer/frontend.h>

#include "batch_thread.h"
#include "frame_batch.h"
#include "light_sets.h"
#include "view_smoothing.h"
#include "world_to_picture.h"

#include <cstdio>
#include <span>
#include <utility>
#include <vector>

namespace kf {
namespace {
constexpr int maximum_scale = 16;

// What an update brings besides its faces, kept while they are batched.
struct UpdateExtras {
    FrameStyle style;
    std::optional<CameraPose> camera;
    SVECTOR look_applied{0, 0, 0};
    std::vector<GameLight> lights;
    std::vector<LightSet> light_sets;
    std::vector<PartMove> parts;
};

struct Frontend {
    std::unique_ptr<RenderBackend> backend;
    PictureOptions options;            // as the settings asked; drawn_options() is what draws
    TextureStore textures;
    std::uint64_t textures_seen = 0;   // TextureStore::generation the layers were decoded from
    bool layers_lost = true;           // the backend holds no layers yet
    BatchThread batching;
    UpdateExtras batched_extras;       // of the update batching holds
    ViewSmoothing smoothing;
    std::vector<GameLight> lights;
    std::vector<LightSet> light_sets;
    std::vector<u16> light_set_parts;   // light_set_parts of the last update
    int logical_width = render_width;
    int scale = 1;
    WaitTick wait_tick = nullptr;
    std::uint64_t picture_ns = 0;      // the frame being presented, for renderer_world_to_picture
    SVECTOR picture_look{};
};
Frontend frontend;

PictureOptions drawn_options() { return frontend.backend->drawable(frontend.options); }

// The depth cue of a world update; a 2D one has none to apply.
DepthCue depth_cue(const std::optional<CameraPose> &camera) {
    DepthCue cue;
    if (!camera)
        return cue;
    cue.world = true;
    cue.slope = static_cast<float>(render_fog_slope(camera->projection));
    cue.projection_distance = static_cast<float>(camera->projection.distance);
    cue.reach = camera->projection.reach;
    const LightColor &fog = camera->fog_color;
    cue.far_color = {static_cast<float>(fog.r), static_cast<float>(fog.g), static_cast<float>(fog.b)};
    return cue;
}

// Sub-pixel pictures see the world through the exact view rotation; whole-pixel
// ones keep the game's own, as drawn, unless smoothing reprojects them anyway.
ShownView shown_view(const PictureOptions &options, std::uint64_t now_ns, const SVECTOR &pending_look) {
    if (options.smoothing)
        return frontend.smoothing.view_at(now_ns, pending_look);
    if (render_subpixel)
        return frontend.smoothing.view_exact();
    return frontend.smoothing.view_as_drawn();
}

PictureCamera picture_camera_of(const ShownView &view) {
    PictureCamera camera;
    camera.world = view.world;
    camera.camera_to_world = view.camera_to_world;
    camera.camera_world = {view.camera_world[0], view.camera_world[1], view.camera_world[2]};
    camera.projection_distance = view.projection_distance;
    camera.center_x = view.center_x;
    camera.center_y = view.center_y;
    return camera;
}

void upload_new_layers(std::span<const LayerUpload> uploads) {
    for (const LayerUpload &upload : uploads) {
        Image texels{};
        const auto &words = frontend.textures.words;
        if (!texture_decode(&texels, upload.source, words.data(), words.size())) {
            std::fprintf(stderr, "[renderer] cannot decode texture page %u,%u\n", upload.source.x, upload.source.y);
            continue;
        }
        frontend.backend->upload_layer(upload.layer, texels);
    }
}

// The batched update becomes the one every present draws, as received at at_ns.
void show_update(const BatchResult &result, std::uint64_t at_ns) {
    const UpdateExtras &extras = frontend.batched_extras;
    upload_new_layers(result.uploads);
    frontend.backend->upload_frame(result.batch.vertices, result.batch.runs, extras.style, depth_cue(extras.camera));
    frontend.smoothing.take_update(extras.camera, extras.look_applied, extras.parts, at_ns);
    frontend.lights = extras.lights;
    frontend.light_sets = extras.light_sets;
    frontend.light_set_parts = result.light_set_parts;
}

// Shows the batched update once it is ready: received now, as the frames shown keep their rhythm.
void show_update_if_batched(std::uint64_t now_ns) {
    if (std::optional<BatchResult> result = frontend.batching.take_if_done())
        show_update(*result, now_ns);
}

// Waits for the update being batched, if any, and shows it as received at at_ns.
void show_update_when_batched(std::uint64_t at_ns) {
    if (std::optional<BatchResult> result = frontend.batching.finish())
        show_update(*result, at_ns);
}

// While an update is batched, the one shown is the one before it: it turns by
// the look the batched one took too, or the view would step back until it shows.
SVECTOR look_beyond_shown(const SVECTOR &pending_look) {
    if (!frontend.batching.in_hand())
        return pending_look;
    const SVECTOR &taken = frontend.batched_extras.look_applied;
    return {static_cast<s16>(pending_look.vx + taken.vx), static_cast<s16>(pending_look.vy + taken.vy),
            static_cast<s16>(pending_look.vz + taken.vz)};
}
} // namespace

bool renderer_start(std::unique_ptr<RenderBackend> backend) {
    if (!backend)
        return false;
    frontend.batching.finish();   // its layers were for the backend before
    frontend.backend = std::move(backend);
    frontend.backend->set_wait_tick(frontend.wait_tick);
    frontend.layers_lost = true;
    frontend.backend->set_options(drawn_options());
    return frontend.backend->set_target(frontend.logical_width, frontend.scale);
}

void renderer_set_wait_tick(WaitTick tick) {
    frontend.wait_tick = tick;
    if (frontend.backend)
        frontend.backend->set_wait_tick(tick);
}

void renderer_stop() {
    frontend.batching.finish();
    frontend.backend.reset();
}

Tier renderer_tier() { return frontend.backend ? frontend.backend->tier() : Tier::Classic; }

std::string renderer_description() {
    if (!frontend.backend)
        return "none";
    return std::string(frontend.backend->name()) + ": " + frontend.backend->gpu();
}

void renderer_set_options(const PictureOptions &options) {
    frontend.options = options;
    if (frontend.backend)
        frontend.backend->set_options(drawn_options());
}

bool renderer_set_target(int logical_width, int scale) {
    if (logical_width < render_width || scale < 1 || scale > maximum_scale)
        return false;
    logical_width += logical_width & 1;   // the original columns stay centred
    if (frontend.backend && !frontend.backend->set_target(logical_width, scale))
        return false;
    frontend.logical_width = logical_width;
    frontend.scale = scale;
    return true;
}

int renderer_extra_columns() { return (frontend.logical_width - render_width) / 2; }

PresentRect renderer_present_rect(int window_width, int window_height) {
    return letterbox(frontend.logical_width, window_width, window_height);
}

TextureStore &renderer_textures() { return frontend.textures; }

void renderer_set_occluders(std::span<const u8> solid, int columns, int rows, float tile_size) {
    if (frontend.backend)
        frontend.backend->set_occluders(solid, columns, rows, tile_size);
}

void renderer_submit(const GameFrame &frame, std::uint64_t at_ns) {
    if (!frontend.backend)
        return;
    show_update_when_batched(at_ns);   // the update before, if no present showed it yet
    const bool layers_stale = frontend.layers_lost || frontend.textures.generation != frontend.textures_seen;
    frontend.layers_lost = false;
    frontend.textures_seen = frontend.textures.generation;
    const PictureOptions options = drawn_options();
    BatchRules rules;
    rules.initial_blend = frame.style.initial_blend;
    rules.depth_buffer = options.depth_buffer;
    if (frame.camera)
        rules.near_clip = frame.camera->projection;
    rules.subpixel = render_subpixel;
    rules.part_count = frame.parts.size();
    rules.light_set_count = options.pixel_lighting ? frame.light_sets.size() : 0;
    UpdateExtras &extras = frontend.batched_extras;
    extras.style = frame.style;
    extras.camera = frame.camera;
    extras.look_applied = frame.look_applied;
    extras.lights.assign(frame.lights.begin(), frame.lights.end());
    extras.light_sets.assign(frame.light_sets.begin(), frame.light_sets.begin() + rules.light_set_count);
    extras.parts.assign(frame.parts.begin(), frame.parts.end());
    frontend.batching.start({frame.faces, frame.parts, rules, layers_stale});
    // A smoothed world update is shown by the first present after it is batched;
    // any other is the very next picture, so it is waited for.
    if (!options.smoothing || !frame.camera)
        show_update_when_batched(at_ns);
}

void renderer_begin_picture(std::uint64_t now_ns, const SVECTOR &pending_look) {
    if (frontend.backend)
        show_update_if_batched(now_ns);
    frontend.picture_ns = now_ns;
    frontend.picture_look = look_beyond_shown(pending_look);
}

std::optional<std::array<double, 2>> renderer_world_to_picture(const std::array<double, 3> &world) {
    if (!frontend.backend)
        return std::nullopt;
    // Worked out on demand: a frame with no mod asking should not build the shown view twice.
    return world_to_picture(picture_camera_of(shown_view(drawn_options(), frontend.picture_ns, frontend.picture_look)), world);
}

void renderer_present(std::uint64_t now_ns, const SVECTOR &pending_look, int window_width, int window_height,
                      const verdite::ui::Frame *ui) {
    if (!frontend.backend)
        return;
    show_update_if_batched(now_ns);
    const PictureOptions options = drawn_options();
    const ShownView shown = shown_view(options, now_ns, look_beyond_shown(pending_look));
    std::vector<RenderLight> lights;
    if (options.dynamic_lights)
        lights = shown_lights(frontend.lights, options.light_strength, shown.motions.front(), now_ns);
    const std::span<const u16> parts = shown.reproject ? std::span<const u16>{frontend.light_set_parts} : std::span<const u16>{};
    const std::vector<ShownLightSet> light_sets = shown_light_sets(frontend.light_sets, parts, shown.motions);
    const FrameView view{shown.motions,  shown.carry,    shown.reproject,       !render_subpixel, shown.projection_distance,
                         shown.center_x, shown.center_y, shown.camera_to_world, shown.camera_world, light_sets};
    frontend.backend->present(view, lights, window_width, window_height, ui);
}

std::optional<Image> renderer_capture() {
    if (!frontend.backend)
        return std::nullopt;
    return frontend.backend->capture();
}

bool renderer_restore(const Image &picture) { return frontend.backend && frontend.backend->restore(picture); }

void renderer_release_window() {
    if (frontend.backend)
        frontend.backend->release_window();
}
} // namespace kf
