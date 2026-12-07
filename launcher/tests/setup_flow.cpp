#include "../setup_flow.h"

#include <doctest/doctest.h>

using namespace launcher;

namespace {
class Asking final : public SetupPage {
public:
    PageAnswer draw(Window &) override { return PageAnswer::stay; }
};

std::vector<std::unique_ptr<SetupPage>> pages(int count) {
    std::vector<std::unique_ptr<SetupPage>> out;
    for (int i = 0; i < count; ++i)
        out.push_back(std::make_unique<Asking>());
    return out;
}
} // namespace

TEST_CASE("a flow with no pages is finished at once") {
    const SetupFlow flow(pages(0));
    CHECK(flow.finished());
    CHECK(flow.page_count() == 0);
}

TEST_CASE("each answered page moves the flow on, and staying does not") {
    SetupFlow flow(pages(2));
    CHECK_FALSE(flow.finished());
    flow.answer(PageAnswer::stay);
    CHECK(flow.page_number() == 0);
    flow.answer(PageAnswer::next);
    CHECK(flow.page_number() == 1);
    flow.answer(PageAnswer::next);
    CHECK(flow.finished());
    flow.answer(PageAnswer::next);
    CHECK(flow.page_number() == 2);
}
