#pragma once
// The picture's shapes (display.aspect) and how many of the original's 320 columns each has, with no
// window or game.
#include <array>
#include <string_view>

namespace kf::ext {

struct PictureShape {
    const char *name;   // as settings.json has it
    double ratio;
};
inline constexpr std::array<PictureShape, 5> picture_shapes = {{
    {"4:3", 4.0 / 3.0}, {"16:10", 16.0 / 10.0}, {"16:9", 16.0 / 9.0}, {"21:9", 64.0 / 27.0}, {"32:9", 32.0 / 9.0}}};
inline constexpr double widest_picture_ratio = 32.0 / 9.0;

// The columns of a picture 240 rows high: even, from the original's 320 to 32:9's. "window" takes the
// window's shape; a name not known is 4:3.
int picture_columns(std::string_view aspect, int window_width_px, int window_height_px);

// The fixed shape nearest to a monitor's.
const PictureShape &nearest_picture_shape(double ratio);

} // namespace kf::ext
