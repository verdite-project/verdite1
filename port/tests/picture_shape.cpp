#include "../ext/picture_shape.h"

#include <doctest/doctest.h>

#include <string_view>

using namespace kf::ext;

TEST_CASE("each shape has its columns, whatever the window") {
    CHECK(picture_columns("4:3", 5120, 1440) == 320);
    CHECK(picture_columns("16:10", 960, 720) == 384);
    CHECK(picture_columns("16:9", 960, 720) == 428);
    CHECK(picture_columns("21:9", 960, 720) == 570);
    CHECK(picture_columns("32:9", 960, 720) == 854);
}

TEST_CASE("matching the window goes from 4:3 to 32:9") {
    CHECK(picture_columns("window", 5120, 1440) == 854);
    CHECK(picture_columns("window", 3440, 1440) == 574);
    CHECK(picture_columns("window", 7680, 1080) == 854);   // wider still: bars at the sides
    CHECK(picture_columns("window", 720, 1280) == 320);
    CHECK(picture_columns("window", 0, 0) == 320);
}

TEST_CASE("a name from a broken settings file is the original shape") {
    CHECK(picture_columns("", 5120, 1440) == 320);
    CHECK(picture_columns("48:9", 5120, 1440) == 320);
}

TEST_CASE("a monitor is offered the nearest shape") {
    const auto name = [](double width, double height) { return std::string_view(nearest_picture_shape(width / height).name); };
    CHECK(name(5120, 1440) == "32:9");
    CHECK(name(3840, 1080) == "32:9");
    CHECK(name(3440, 1440) == "21:9");
    CHECK(name(1920, 1080) == "16:9");
    CHECK(name(1280, 800) == "16:10");
    CHECK(name(1024, 768) == "4:3");
}
