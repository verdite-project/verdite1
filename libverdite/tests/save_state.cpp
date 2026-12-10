#include <verdite/save_state.h>

#include <doctest/doctest.h>

using namespace verdite;

namespace {

constexpr std::array<char, 8> game = {'T', 'E', 'S', 'T', 'S', 'T', 'A', 'T'};

struct Player {
    int hp = 0;
    int floor = 0;
};

std::vector<std::byte> sample() {
    SaveStateHeader header;
    header.game = game;
    header.format = 3;
    header.layout = 0x1234;
    header.companion = 0xabcd;
    header.update = 99;
    SaveStateWriter writer(header);
    writer.chunk({'P', 'L', 'Y', 'R'});
    writer.value(Player{30, 2});
    writer.chunk({'R', 'N', 'D', ' '});
    writer.value(std::uint32_t{777});
    return writer.finish();
}

} // namespace

TEST_CASE("a state reads back what was written, chunk by chunk") {
    const auto file = sample();
    auto opened = SaveStateReader::open(file, game);
    if (!opened) {
        FAIL("the sample did not open");
        return;
    }
    auto &reader = *opened;
    CHECK(reader.header().format == 3);
    CHECK(reader.header().layout == 0x1234);
    CHECK(reader.header().companion == 0xabcd);
    CHECK(reader.header().update == 99);

    std::uint32_t random = 0;
    REQUIRE(reader.chunk({'R', 'N', 'D', ' '}));
    CHECK(reader.value(random));
    CHECK(random == 777);
    CHECK(reader.chunk_done());

    Player player;
    REQUIRE(reader.chunk({'P', 'L', 'Y', 'R'}));
    CHECK(reader.value(player));
    CHECK(player.hp == 30);
    CHECK(player.floor == 2);
    CHECK(reader.chunk_done());

    REQUIRE(reader.chunk({'R', 'N', 'D', ' '}));
    CHECK(reader.rest().size() == sizeof(std::uint32_t));
    CHECK(reader.chunk_done());
}

TEST_CASE("a chunk is not read past its end") {
    const auto file = sample();
    auto opened = SaveStateReader::open(file, game);
    if (!opened) {
        FAIL("the sample did not open");
        return;
    }
    auto &reader = *opened;
    REQUIRE(reader.chunk({'R', 'N', 'D', ' '}));
    std::uint64_t too_big = 5;
    CHECK_FALSE(reader.value(too_big));
    CHECK(too_big == 5);
    CHECK_FALSE(reader.chunk_done());
    CHECK_FALSE(reader.chunk({'N', 'O', 'N', 'E'}));
}

TEST_CASE("a state of another game, cut short or damaged, is refused") {
    const auto file = sample();
    CHECK_FALSE(SaveStateReader::open(file, {'O', 'T', 'H', 'E', 'R', 'G', 'A', 'M'}));
    CHECK_FALSE(SaveStateReader::open(std::span(file).first(file.size() - 1), game));
    CHECK_FALSE(SaveStateReader::open(std::span(file).first(10), game));
    auto damaged = file;
    damaged.back() ^= std::byte{1};
    CHECK_FALSE(SaveStateReader::open(damaged, game));
}

TEST_CASE("the layout fingerprint changes with any size") {
    const std::array<std::uint64_t, 2> a = {80, 120};
    const std::array<std::uint64_t, 2> b = {80, 121};
    CHECK(save_state_layout(a) == save_state_layout(a));
    CHECK(save_state_layout(a) != save_state_layout(b));
}
