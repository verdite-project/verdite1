// The quick slots' cards on the HUD (kf/platform/hands.h): the menu's gold frame round the item's own
// model, or round one of the game's effect sprites for a spell, whose disc pictures are only text.
#include "hands_state.h"

#include <kf/game/game.h>
#include <kf/game/graphics.h>
#include <kf/game/menu.h>
#include <kf/game/menu_text.h>
#include <kf/game/player.h>
#include <kf/game/render.h>
#include <kf/game/resource_file.h>
#include <kf/lib/fixed_math.h>
#include <kf/lib/render_face.h>
#include <kf/lib/tmd.h>
#include <kf/platform/coop.h>
#include <kf/platform/host.h>
#include <kf/platform/hud_fade.h>
#include <kf/platform/language_runtime.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace kf {
namespace {

using ext::CardLook;
using ext::CardRect;

constexpr float frame_edge_px = 4;            // of the menu's option box, whose gold line is 3 wide
constexpr float frame_plain_px = 8;           // the slice its long sides are stretched from
constexpr float inside_shade = 0.35f;         // the box's blue, darkened behind the picture
constexpr float inside_opacity = 0.8f;
constexpr float frame_shade = 0.75f;          // as the menus draw it
constexpr float number_shade = 0.9f;
constexpr float picture_margin_px = 1;
constexpr s32 ambient_light = 60;             // the game's own, before a floor sets one
constexpr std::size_t model_capacity = 1 << 20;
constexpr float hud_full_brightness = static_cast<float>(static_cast<int>(KF_HUD_DEFAULT_BRIGHTNESS));

// A long, thin item is laid corner to corner; the rest stand, tipped a little toward the player.
constexpr float long_item_ratio = 1.8f;
constexpr s16 tip_angle = 300, side_angle = 200, diagonal_angle = KF_ANGLE_QUARTER_TURN / 2;

// Its part of the effect page (COM/MIX.TIM), which stays loaded in play, by KfEffectKind.
struct SpritePart {
    u8 u, v, width, height;
};
constexpr std::array<SpritePart, KF_MAGIC_PLAYER_COUNT> spell_sprites = {{
    {0x30, 0x30, 47, 47},   // Healing: the green sphere
    {0x00, 0x30, 47, 47},   // Dispoison: the green ring
    {0x60, 0x60, 47, 47},   // Resist Fire: the red ring
    {0x00, 0x90, 47, 47},   // Bless: the blue light
    {0xe0, 0x48, 23, 92},   // Lightning Bolt: the yellow bolt
    {0x00, 0x00, 47, 47},   // Fire Ball: its own fire
    {205, 37, 36, 36},      // Fire Wall: the flames
    {0xc8, 0x48, 23, 92},   // Wind Cutter: the pale bolt
    {0x00, 0x60, 47, 47},   // Light Needle: the yellow light
}};

// What a card shows, its faces in a square one across and centred on 0, the nearest first: of faces at
// one depth the host draws the last submitted first.
struct CardPicture {
    HandValue shows;
    std::vector<DrawFace> faces;
};
std::array<CardPicture, hand_kind_count> pictures;

struct Colour {
    float r = 1, g = 1, b = 1;
};

DrawFace quad_at(const CardRect &at, const FaceMaterial &material, const std::array<float, 4> &uv, Colour colour) {
    DrawFace face{};
    face.shape = FaceShape::Quad;
    face.material = material;
    for (std::size_t i = 0; i < face.vertices.size(); ++i) {
        const bool right = (i & 1) != 0, bottom = (i & 2) != 0;
        Vertex &vertex = face.vertices[i];
        vertex.x = right ? at.right : at.left;
        vertex.y = bottom ? at.bottom : at.top;
        vertex.u = (right ? uv[2] : uv[0]) / texture_uv_scale;
        vertex.v = (bottom ? uv[3] : uv[1]) / texture_uv_scale;
        vertex.r = colour.r;
        vertex.g = colour.g;
        vertex.b = colour.b;
        vertex.a = 1;
    }
    return face;
}

// Lays the face over the picture so far by its opacity, on the HUD's layer.
void submit(DrawFace face, float opacity) {
    face.depth = MENU_HUD_OT_DEPTH;
    const u8 before = render_model_keep;
    render_model_keep = static_cast<u8>(std::lround(std::clamp(opacity, 0.0f, 1.0f) * 255));
    host_enqueue_face(face);
    render_model_keep = before;
}

// ---- the pictures ----

std::vector<DrawFace> sprite_picture(u8 spell) {
    const SpritePart part = spell_sprites[spell];
    const float longest = std::max(part.width, part.height);
    const float half_width = static_cast<float>(part.width) / longest / 2;
    const float half_height = static_cast<float>(part.height) / longest / 2;
    const std::array<float, 4> uv = {static_cast<float>(part.u), static_cast<float>(part.v),
                                     static_cast<float>(part.u + part.width), static_cast<float>(part.v + part.height)};
    return {quad_at({-half_width, -half_height, half_width, half_height}, game_graphics_runtime.floor_item_material, uv, {})};
}

using Point = std::array<float, 3>;
struct Bounds {
    Point low, high;
    float size(std::size_t axis) const { return high[axis] - low[axis]; }
    float middle(std::size_t axis) const { return (high[axis] + low[axis]) / 2; }
};

Bounds bounds_of(std::span<const Point> points) {
    Bounds bounds{points.front(), points.front()};
    for (const Point &point : points)
        for (std::size_t axis = 0; axis < point.size(); ++axis) {
            bounds.low[axis] = std::min(bounds.low[axis], point[axis]);
            bounds.high[axis] = std::max(bounds.high[axis], point[axis]);
        }
    return bounds;
}

std::vector<Point> turned(std::span<const SVECTOR> vertices, const MATRIX &rotation) {
    std::vector<Point> points;
    points.reserve(vertices.size());
    for (const SVECTOR &vertex : vertices) {
        Point point{};
        for (std::size_t row = 0; row < point.size(); ++row)
            point[row] = static_cast<float>(rotation.m[row][0] * vertex.vx + rotation.m[row][1] * vertex.vy +
                                            rotation.m[row][2] * vertex.vz) / KF_FIXED12_ONE;
        points.push_back(point);
    }
    return points;
}

MATRIX card_pose(std::span<const SVECTOR> vertices) {
    MATRIX upright{};
    matrix_set_rotation_xyz(SVECTOR{0, 0, 0, 0}, upright);
    const Bounds front = bounds_of(turned(vertices, upright));
    const auto [shorter, longer] = std::minmax(front.size(0), front.size(1));
    const bool laid_across = longer > long_item_ratio * shorter;
    MATRIX pose{};
    matrix_set_rotation_xyz(SVECTOR{tip_angle, side_angle, laid_across ? diagonal_angle : s16{0}, 0}, pose);
    return pose;
}

// The menus' light on an item (menu_preview_light_source), turned with it.
MATRIX card_lights(const MATRIX &pose) {
    MATRIX source{};
    for (std::size_t column = 0; column < 3; ++column)
        source.m[0][column] = source.m[1][column] = -KF_FIXED12_ONE;
    MATRIX lights{};
    matrix_multiply_rotation(source, pose, lights);
    return lights;
}

// A model's face as the card shows it, and how far it is; nothing when it faces away.
struct ModelFace {
    DrawFace face;
    float depth;
};
struct ModelView {
    std::span<const Point> points;
    Bounds bounds;
    KfTmdBytes normals;
    MATRIX lights;
    LightingEnvironment lighting;
};

std::optional<ModelFace> model_face(const KfTmdPacket &packet, const ModelView &view) {
    const KfTmdFaceData data = tmd_decode_face(packet, static_cast<u32>(view.points.size()));
    const u8 mode = kf_enum_encode<u8>(tmd_opaque_mode(packet.mode));
    const bool quad = (mode & 8) != 0, textured = (mode & 4) != 0, gouraud = (mode & 16) != 0;
    ModelFace out{};
    out.face.shape = quad ? FaceShape::Quad : FaceShape::Triangle;
    out.face.shading = gouraud ? FaceShading::Gouraud : FaceShading::Flat;
    if (textured)
        out.face.material = render_texture_material(data.texture_page, data.palette);
    const CVECTOR base = textured ? CVECTOR{128, 128, 128, 0} : data.color;
    const float divisor = textured ? texture_color_unity : color8_scale;
    const float across = std::max({view.bounds.size(0), view.bounds.size(1), 1.0f});
    const std::size_t corners = quad ? 4 : 3;
    for (std::size_t i = 0; i < corners; ++i) {
        const Point &point = view.points[data.vertices[i]];
        const CVECTOR lit = render_light_normal(view.lighting, view.lights,
                                                tmd_read_normal(view.normals, data.normals[gouraud ? i : 0]), base);
        Vertex &vertex = out.face.vertices[i];
        vertex.x = (point[0] - view.bounds.middle(0)) / across;
        vertex.y = (point[1] - view.bounds.middle(1)) / across;
        vertex.r = static_cast<float>(lit.r) / divisor;
        vertex.g = static_cast<float>(lit.g) / divisor;
        vertex.b = static_cast<float>(lit.b) / divisor;
        vertex.a = 1;
        if (textured)
            render_face_uv(&out.face, static_cast<unsigned>(i), data.uv[i]);
        out.depth += point[2] / static_cast<float>(corners);
    }
    const auto &[a, b, c, d] = out.face.vertices;
    const float winding = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    return winding > 0 ? std::optional(out) : std::nullopt;
}

std::vector<u8> read_model(u8 item) {
    std::vector<u8> bytes;
    if (item >= KF_ITEM_COUNT || item_model_files[item].size == 0)
        return bytes;
    DataFile file{};
    FileResult result = resource_file_open(&file, item_model_files[item].path.data());
    if (result == FileResult::Ok)
        result = data_file_read(&file, bytes, model_capacity);
    data_file_close(&file);
    if (result != FileResult::Ok) {
        data_file_report_error(result, item_model_files[item].path.data());
        bytes.clear();
    }
    return bytes;
}

std::vector<DrawFace> model_picture(u8 item) {
    const std::vector<u8> bytes = read_model(item);
    if (bytes.empty())
        return {};
    // A context of its own: the game's current model stays selected.
    KfTmdResource resource = tmd_resource_view(bytes.data(), bytes.size());
    std::span<const SVECTOR> vertices;
    const KfTmdContext context{{&resource, 1}, resource, vertices, game_graphics_runtime.tmd_projected_vertices};
    tmd_select_object_vertices(context, 0);
    const KfTmdObject object = tmd_read_object(context, 0);
    if (vertices.empty())
        return {};
    const MATRIX pose = card_pose(vertices);
    const std::vector<Point> points = turned(vertices, pose);
    ModelView view{points, bounds_of(points), tmd_normal_bytes(context, object), card_lights(pose),
                   game_graphics_runtime.render_state.lighting};
    view.lighting.color_matrix = color_matrix_table[kf_enum_encode<s32>(KF_GAME_COLOR_DEFAULT)];
    view.lighting.ambient = {ambient_light, ambient_light, ambient_light};   // not the room's, which may be dark now
    std::vector<ModelFace> faces;
    for (KfTmdPrimitiveStream stream = tmd_primitive_stream(context, object); stream.remaining != 0;)
        if (const auto face = model_face(tmd_next_packet(stream), view))
            faces.push_back(*face);
    std::ranges::stable_sort(faces, {}, &ModelFace::depth);
    std::vector<DrawFace> picture;
    picture.reserve(faces.size());
    for (const ModelFace &face : faces)
        picture.push_back(face.face);
    return picture;
}

const CardPicture &picture_of(HandKind kind, HandValue value) {
    CardPicture &picture = pictures[static_cast<std::size_t>(kind)];
    if (picture.shows == value)
        return picture;
    picture = {value, {}};
    if (value.holds == HandHolds::Item)
        picture.faces = model_picture(value.id);
    else if (value.holds == HandHolds::Magic && value.id < spell_sprites.size())
        picture.faces = sprite_picture(value.id);
    return picture;
}

// ---- the cards ----

Colour frame_colour(const CardLook &look, float brightness) {
    const float shade = frame_shade * brightness;
    const float calm = 1 - look.refusal;
    return {shade * (1 + 0.6f * look.glow + 0.6f * look.refusal), shade * (1 + 0.3f * look.glow) * calm, shade * calm};
}

// The menu's option box cut in nine: the corners as they are, the sides and the middle stretched.
void draw_frame(const CardRect &card, float scale, const CardLook &look, float brightness) {
    const MenuSpriteDef &box = menu_resources().assets.option_background;
    const float edge = frame_edge_px * scale;
    const auto u = static_cast<float>(box.u), v = static_cast<float>(box.v);
    const auto width = static_cast<float>(box.width), height = static_cast<float>(box.height);
    // Each slice's place and its part of the box. The top's shine is on its left, so the plain slice
    // is from near its right end.
    const float plain = u + width - frame_edge_px - frame_plain_px;
    const std::array<std::array<float, 4>, 3> columns = {{
        {card.left, card.left + edge, u, u + frame_edge_px},
        {card.left + edge, card.right - edge, plain, plain + frame_plain_px},
        {card.right - edge, card.right, u + width - frame_edge_px, u + width}}};
    const std::array<std::array<float, 4>, 3> rows = {{
        {card.top, card.top + edge, v, v + frame_edge_px},
        {card.top + edge, card.bottom - edge, v + frame_edge_px, v + height - frame_edge_px},
        {card.bottom - edge, card.bottom, v + height - frame_edge_px, v + height}}};
    const Colour frame = frame_colour(look, brightness);
    const Colour inside = {inside_shade * brightness, inside_shade * brightness, inside_shade * brightness};
    for (std::size_t row = 0; row < rows.size(); ++row) {
        for (std::size_t column = 0; column < columns.size(); ++column) {
            const bool middle = row == 1 && column == 1;
            const auto &[left, right, from_u, to_u] = columns[column];
            const auto &[top, bottom, from_v, to_v] = rows[row];
            submit(quad_at({left, top, right, bottom}, box.material, {from_u, from_v, to_u, to_v}, middle ? inside : frame),
                   look.opacity * (middle ? inside_opacity : 1.0f));
        }
    }
}

void draw_picture(const CardPicture &picture, const CardRect &card, float scale, const CardLook &look, float brightness) {
    const float margin = (frame_edge_px + picture_margin_px) * scale;
    const float side = std::min(card.width(), card.height()) - 2 * margin;
    const float middle_x = (card.left + card.right) / 2, middle_y = (card.top + card.bottom) / 2;
    const float shade = brightness * (1 + 0.4f * look.glow);
    for (DrawFace face : picture.faces) {
        for (Vertex &vertex : face.vertices) {
            vertex.x = middle_x + vertex.x * side;
            vertex.y = middle_y + vertex.y * side;
            vertex.r *= shade;
            vertex.g *= shade;
            vertex.b *= shade;
        }
        submit(face, look.opacity);
    }
}

// How many are left, at the bottom right inside the frame, over a dark copy of itself.
void draw_count(int count, const CardRect &card, float scale, const CardLook &look, float brightness) {
    const auto glyphs = menu_spell(std::to_string(count), game_language());
    const std::vector<MenuTextQuad> quads = menu_text_quads(glyphs);
    const float inset = (frame_edge_px + 1) * scale;
    const float left = card.right - inset - static_cast<float>(menu_text_width(glyphs)) * scale;
    float height = 0;
    for (const MenuTextQuad &quad : quads)
        height = std::max(height, static_cast<float>(quad.y + quad.height));
    const float top = card.bottom - inset - height * scale;
    const auto draw = [&](float offset, float shade) {
        for (const MenuTextQuad &quad : quads) {
            const float x = left + (static_cast<float>(quad.x) + offset) * scale;
            const float y = top + (static_cast<float>(quad.y) + offset) * scale;
            const CardRect at{x, y, x + static_cast<float>(quad.width) * scale, y + static_cast<float>(quad.height) * scale};
            const std::array<float, 4> uv = {static_cast<float>(quad.u), static_cast<float>(quad.v),
                                             static_cast<float>(quad.u + quad.width), static_cast<float>(quad.v + quad.height)};
            submit(quad_at(at, quad.material, uv, {shade, shade, shade}), look.opacity);
        }
    };
    draw(0, number_shade * brightness);
    draw(1, 0);
}

} // namespace

void hands_draw() {
    if (!hands_enabled() || player_state.hud_gauges_enabled != KF_PLAYER_OPTION_ON || coop_player_down())
        return;
    const HandsOptions &options = ext::hands_options();
    const std::uint64_t now_ns = host_clock_ns();
    const float brightness = static_cast<float>(game_graphics_runtime.hud_brightness) / hud_full_brightness;
    for (const HandKind kind : {HandKind::Spell, HandKind::Hotkey, HandKind::Weapon}) {
        CardRect card = ext::hands_card_rect(options, kind);
        const auto shift = static_cast<float>(render_hud_edge_shift(static_cast<s32>(card.left)));
        card.left += shift;
        card.right += shift;
        // With the HUD's own fade on, the cards go and come with it.
        const bool with_hud = hud_fade() != HudFade::Off;
        CardLook look = ext::hands_card_look(ext::hands_moments(kind), ext::hands_touched_ns(), now_ns, options.fade && !with_hud);
        if (with_hud)
            look.opacity = hud_fade_opacity();
        const Hand &hand = hands_hand(kind);
        const HandValue value = hand.slots[hand.in_use];
        // The last submitted is drawn first, so what is on top goes first.
        if (kind == HandKind::Hotkey && value.holds == HandHolds::Item)
            draw_count(std::max(ext::hands_item_count(value.id), 0), card, options.scale, look, brightness);
        draw_picture(picture_of(kind, value), card, options.scale, look, brightness);
        draw_frame(card, options.scale, look, brightness);
    }
}

} // namespace kf
