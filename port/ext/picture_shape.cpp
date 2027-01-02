#include "picture_shape.h"

#include <kf/renderer/constants.h>

#include <algorithm>
#include <cmath>

namespace kf::ext {
namespace {

double ratio_of(std::string_view aspect, int window_width_px, int window_height_px) {
    if (aspect == "window" && window_width_px > 0 && window_height_px > 0)
        return static_cast<double>(window_width_px) / window_height_px;
    const auto named = std::ranges::find(picture_shapes, aspect, &PictureShape::name);
    return named != picture_shapes.end() ? named->ratio : picture_shapes.front().ratio;
}

} // namespace

int picture_columns(std::string_view aspect, int window_width_px, int window_height_px) {
    const double ratio = std::clamp(ratio_of(aspect, window_width_px, window_height_px), picture_shapes.front().ratio,
                                    widest_picture_ratio);
    const int columns = static_cast<int>(std::lround(render_height * ratio));
    return columns + (columns & 1);
}

const PictureShape &nearest_picture_shape(double ratio) {
    return *std::ranges::min_element(picture_shapes, {}, [ratio](const PictureShape &shape) { return std::abs(shape.ratio - ratio); });
}

} // namespace kf::ext
