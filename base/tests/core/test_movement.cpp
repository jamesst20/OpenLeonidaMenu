#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_natives.hpp"
#include "game.hpp"

#include "core/movement.hpp"
#include "core/themes.hpp"
#include "core/view.hpp"
#include "ol/ol.hpp"

#include <algorithm>

using namespace ol;

namespace {

constexpr float frame = 1.0F / 60.0F;
constexpr int32_t enough = 20; /* frames for every movement */

bool isOn;
int32_t number;

constexpr IntRange range = {.min = 0, .max = 10, .step = 5, .initial = 0};
constexpr Item innerItems[] = {Info("A", nullptr), Info("B", nullptr)};
constexpr Page inner = {.title = "Inner", .items = innerItems};
constexpr Page other = {.title = "Other", .items = innerItems};

constexpr Item items[] = {
    Submenu("Inner", inner),
    Submenu("Other", other),
    Section("Heading"),
    Toggle("Switch", isOn),
    Number("Part", number, range).partOf(isOn),
    Number("Number", number, range),
    Info("Last", nullptr),
};
constexpr Page page = {.title = "Page", .items = items};

constexpr Item manyItems[] = {
    Info("0", nullptr),  Info("1", nullptr),  Info("2", nullptr),  Info("3", nullptr),  Info("4", nullptr),
    Info("5", nullptr),  Info("6", nullptr),  Info("7", nullptr),  Info("8", nullptr),  Info("9", nullptr),
    Info("10", nullptr), Info("11", nullptr), Info("12", nullptr), Info("13", nullptr), Info("14", nullptr),
    Info("15", nullptr), Info("16", nullptr), Info("17", nullptr), Info("18", nullptr), Info("19", nullptr),
};
constexpr Page manyPage = {.title = "Many", .items = manyItems};

/* An open menu that has come to rest. */
class Moving {
  public:
    explicit Moving(const Page &first, int32_t visibleRows = 8, bool hasCategories = false)
        : navigation(first, visibleRows, test::openCombo) {
        test::startWithoutHud();
        isOn = false;
        number = 0;
        navigation.setCategories(hasCategories);
        press(test::openCombo);
        rest();
    }

    /* One frame. */
    void step(uint32_t held, uint32_t pressed, float seconds = frame) {
        navigation.update(nextInput({}, held, pressed, {}, {}), seconds);
        now = updateMovement(navigation, config.theme, seconds);
    }

    void press(uint32_t button) { step(button, button); }

    void wait(int32_t frames = 1, float seconds = frame) {
        for (int32_t i = 0; i < frames; i++) {
            step(0, 0, seconds);
        }
    }

    void rest() { wait(enough); }

    [[nodiscard]] float selectedRow() const {
        const Navigation::Level &level = navigation.top();
        return static_cast<float>(level.order().placeOf(level.cursor) - level.scroll);
    }

    Navigation navigation;
    Movement now;
};

bool isBetween(float value, float low, float high) {
    return value > low && value < high;
}

} // namespace

TEST(theBarGlidesToTheNextRow) {
    Moving menu(page);
    CHECK_EQUAL(menu.now.bar, 0.0F);
    menu.press(buttons::padDown);
    CHECK_EQUAL(menu.navigation.top().cursor, 1); /* at once */
    const float first = menu.now.bar;
    CHECK(isBetween(first, 0.0F, 1.0F));
    menu.wait();
    CHECK(isBetween(menu.now.bar, first, 1.0F));
    menu.wait(4);
    CHECK_EQUAL(menu.now.bar, 1.0F);

    menu.press(buttons::padDown); /* past the heading */
    CHECK(isBetween(menu.now.bar, 1.0F, 3.0F));
    menu.rest();
    CHECK_EQUAL(menu.now.bar, 3.0F);
}

TEST(aMovementGoesByTimeAndNotByFrames) {
    Moving menu(page);
    menu.press(buttons::padDown);
    menu.wait(2);
    const float inThreeFrames = menu.now.bar;

    Moving slow(page);
    slow.step(buttons::padDown, buttons::padDown, 3.0F * frame);
    CHECK_EQUAL(slow.now.bar, inThreeFrames);
}

TEST(aLongGapEndsEveryMovement) {
    Moving menu(page);
    menu.press(buttons::padDown);
    menu.wait(1, 0.1F);
    CHECK_EQUAL(menu.now.bar, 1.0F);

    menu.press(buttons::cross);
    CHECK(menu.now.slide > 0.0F);
    menu.wait(1, 0.1F);
    CHECK_EQUAL(menu.now.slide, 0.0F);

    menu.press(test::openCombo);
    CHECK(isBetween(menu.now.opacity, 0.0F, 1.0F));
    menu.wait(1, 0.1F);
    CHECK_EQUAL(menu.now.opacity, 0.0F);
}

TEST(theBarKeepsUpWithAHeldDirection) {
    Moving menu(manyPage);
    menu.press(buttons::padDown);
    menu.rest();
    menu.press(buttons::padUp);
    menu.rest();
    menu.press(buttons::padDown);
    for (float held = 0.0F; held < 2.5F; held += frame) {
        menu.step(buttons::padDown, 0);
        CHECK(menu.now.bar <= menu.selectedRow() && menu.now.bar > menu.selectedRow() - 1.0F);
        CHECK(menu.now.scroll > static_cast<float>(menu.navigation.top().scroll) - 1.0F);
    }
    CHECK_EQUAL(menu.navigation.top().cursor, 19);
    CHECK_EQUAL(menu.now.bar, menu.selectedRow());
}

TEST(theBarGlidesEvenlyWhileADirectionIsHeld) {
    for (const float each : {1.0F / 60.0F, 1.0F / 50.0F, 1.0F / 33.0F}) { /* also when no step takes whole frames */
        constexpr float rate = 20.0F;
        constexpr float evenFrom = 0.34F; /* after two steps */
        constexpr float hurryAfter = 0.5F;
        Moving menu(manyPage, 20);
        menu.press(buttons::padDown);
        float before = 0.0F;
        for (float held = each; held < hurryAfter - each; held += each) {
            menu.step(buttons::padDown, 0, each);
            const float moved = menu.now.bar - before;
            CHECK(held < evenFrom || isBetween(moved, 0.98F * rate * each, 1.02F * rate * each));
            before = menu.now.bar;
        }
        menu.wait(1, 0.05F); /* let go of */
        CHECK_EQUAL(menu.now.bar, menu.selectedRow());
    }
}

TEST(aSliderGlidesEvenlyToo) {
    constexpr float each = 0.01F;
    Moving menu(page);
    menu.press(buttons::padUp);
    menu.press(buttons::padUp);
    menu.rest();
    CHECK_EQUAL(menu.navigation.top().cursor, 5);
    menu.step(buttons::padRight, buttons::padRight, each);
    CHECK_EQUAL(number, 5);
    menu.wait(10);
    menu.step(buttons::padLeft, buttons::padLeft, each);
    CHECK_EQUAL(number, 0);
    while (number == 0) {
        menu.step(buttons::padRight, 0, each);
    }
    const float first = menu.now.control;
    menu.step(buttons::padRight, 0, each);
    const float second = menu.now.control;
    menu.step(buttons::padRight, 0, each);
    CHECK(isBetween(second, first, 0.5F));
    CHECK(isBetween(menu.now.control - second, 0.99F * (second - first), 1.01F * (second - first)));
}

TEST(twoQuickPressesDoNotFallBehind) {
    Moving menu(page);
    menu.press(buttons::padDown);
    menu.press(buttons::padDown);
    CHECK_EQUAL(menu.now.bar, 3.0F);
    menu.rest();
    menu.press(buttons::padUp);
    CHECK(isBetween(menu.now.bar, 1.0F, 3.0F));
}

TEST(theScrollBarGlidesWithALongList) {
    Moving menu(manyPage, 4);
    for (int32_t i = 0; i < 3; i++) {
        menu.press(buttons::padDown);
        menu.rest();
    }
    CHECK_EQUAL(menu.now.scroll, 0.0F);
    menu.press(buttons::padDown);
    CHECK_EQUAL(menu.now.bar, 3.0F); /* the rows go up instead */
    CHECK(isBetween(menu.now.scroll, 0.0F, 1.0F));
    menu.rest();
    CHECK_EQUAL(menu.now.scroll, 1.0F);
}

TEST(aPageComesFromTheSideThatItIsOn) {
    Moving menu(page);
    menu.press(buttons::cross);
    CHECK(menu.navigation.top().page == &inner);
    const float first = menu.now.slide;
    CHECK(isBetween(first, 0.0F, 1.0F));
    menu.wait();
    CHECK(isBetween(menu.now.slide, 0.0F, first));
    menu.rest();
    CHECK_EQUAL(menu.now.slide, 0.0F);

    menu.press(buttons::circle);
    CHECK(isBetween(menu.now.slide, -1.0F, 0.0F));
    menu.rest();
    CHECK_EQUAL(menu.now.slide, 0.0F);
}

TEST(aNewPageStartsWithTheBarOnItsRow) {
    Moving menu(page);
    menu.press(buttons::padDown);
    menu.rest();
    menu.press(buttons::cross);
    CHECK_EQUAL(menu.now.bar, 0.0F);
    menu.rest();
    menu.press(buttons::circle);
    CHECK_EQUAL(menu.now.bar, 1.0F);
}

TEST(openingAndGoingBackQuicklyStaysInPlace) {
    Moving menu(page);
    menu.press(buttons::cross);
    CHECK(menu.now.slide > 0.0F);
    for (int32_t i = 0; i < 6; i++) {
        menu.press(i % 2 == 0 ? buttons::circle : buttons::cross);
        CHECK(menu.navigation.top().page == (i % 2 == 0 ? &page : &inner));
        CHECK_EQUAL(menu.now.slide, 0.0F);
    }
}

TEST(theCategoriesGoTheWayOfTheirButtons) {
    Moving menu(page, 8, true);
    CHECK(menu.navigation.top().page == &inner);
    menu.press(buttons::r1);
    CHECK(menu.navigation.top().page == &other);
    CHECK(menu.now.slide > 0.0F);
    CHECK(isBetween(menu.now.categoryBar, 0.0F, 1.0F));
    menu.rest();
    CHECK_EQUAL(menu.now.categoryBar, 1.0F);
    menu.press(buttons::l1);
    CHECK(menu.now.slide < 0.0F);
    menu.rest();
    CHECK_EQUAL(menu.now.categoryBar, 0.0F);
}

TEST(aSwitchAndASliderMoveToTheirValue) {
    Moving menu(page);
    menu.press(buttons::padDown);
    menu.press(buttons::padDown);
    menu.rest();
    CHECK_EQUAL(menu.now.control, 0.0F);
    menu.press(buttons::cross);
    CHECK(isOn);
    CHECK(isBetween(menu.now.control, 0.0F, 1.0F));
    menu.rest();
    CHECK_EQUAL(menu.now.control, 1.0F);

    menu.press(buttons::padDown); /* another control stands where it is */
    CHECK_EQUAL(menu.now.control, 0.0F);
    menu.press(buttons::padRight);
    CHECK_EQUAL(number, 5);
    CHECK(isBetween(menu.now.control, 0.0F, 0.5F));
    menu.rest();
    CHECK_EQUAL(menu.now.control, 0.5F);
}

TEST(rowsThatAppearDoNotMoveTheBar) {
    Moving menu(page);
    menu.press(buttons::padDown);
    menu.press(buttons::padDown);
    menu.rest();
    menu.press(buttons::cross);
    CHECK_EQUAL(menu.now.bar, 3.0F);

    for (int32_t i = 0; i < 2; i++) {
        menu.press(buttons::padDown);
    }
    menu.rest();
    CHECK_EQUAL(menu.now.bar, 5.0F);
    isOn = false; /* by something else, so the selected row goes up */
    menu.wait();
    CHECK_EQUAL(menu.now.bar, 4.0F);
}

TEST(aListThatShrinksTakesTheBarAlong) {
    static Page list;
    list = {.title = "List", .items = {manyItems, 10}};
    Moving menu(list, 4);
    menu.press(buttons::padUp); /* to the end */
    CHECK(isBetween(menu.now.bar, 0.0F, 3.0F));
    list.items = {manyItems, 2};
    menu.wait();
    CHECK_EQUAL(menu.navigation.top().cursor, 1);
    CHECK_EQUAL(menu.now.bar, 1.0F);
    CHECK_EQUAL(menu.now.scroll, 0.0F);
}

TEST(withoutMovementEverythingIsInPlaceAtOnce) {
    Moving menu(page);
    config.theme.movesSmoothly = false;
    menu.press(buttons::padDown);
    CHECK_EQUAL(menu.now.bar, 1.0F);
    menu.press(buttons::padDown);
    menu.press(buttons::cross);
    CHECK_EQUAL(menu.now.control, 1.0F);
    menu.press(buttons::padUp);
    menu.press(buttons::cross);
    CHECK_EQUAL(menu.now.slide, 0.0F);
    menu.press(buttons::circle);
    CHECK_EQUAL(menu.now.slide, 0.0F);
    menu.press(test::openCombo);
    CHECK_EQUAL(menu.now.opacity, 0.0F);
    menu.press(test::openCombo);
    CHECK_EQUAL(menu.now.opacity, 1.0F);
}

namespace {

/* How far something in the movie is on its way. Only the menu and its page ever change that. */
double leastAlpha() {
    double least = 1.0;
    for (const auto &[number, object] : fakeGfx.objects) {
        const auto alpha = object.numbers.find("alpha");
        least = alpha != object.numbers.end() ? std::min(least, alpha->second) : least;
    }
    return least;
}

/* One frame of 1/60 s. */
uint32_t shortFrame(uint32_t buttons = 0) {
    test::game.clock += 16'667;
    return test::frame(buttons);
}

void shortFrames(int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        shortFrame();
    }
}

Movement shownMovement() {
    static View view;
    CHECK(copyView(view));
    return view.movement;
}

} // namespace

TEST(theMenuFadesInAndOut) {
    test::start();
    shortFrame();
    shortFrame(test::openCombo);
    CHECK(test::shows(">Main Page<"));
    CHECK(isBetween(static_cast<float>(leastAlpha()), 0.0F, 1.0F));
    shortFrames(enough);
    CHECK_EQUAL(leastAlpha(), 1.0);

    shortFrame(buttons::circle);
    CHECK(!isMenuOpen());
    CHECK(test::shows(">Main Page<"));
    CHECK(isBetween(static_cast<float>(leastAlpha()), 0.0F, 1.0F));
    CHECK_EQUAL(test::game.blurRequests, 1); /* it is still behind the panel */
    shortFrames(enough);
    CHECK(!test::shows(">Main Page<"));
    CHECK_EQUAL(test::game.blurRequests, 0);
}

TEST(aMenuThatFadesOutTakesNoButtons) {
    test::start();
    shortFrame();
    shortFrame(test::openCombo);
    shortFrames(enough);
    shortFrame(buttons::circle);
    shortFrame();
    CHECK(test::shows(">Main Page<"));
    CHECK_EQUAL(shortFrame(buttons::cross | buttons::padDown), 0U);
    CHECK(!isMenuOpen());
}

TEST(aMessageTakesThePlaceOfAMenuThatFadesOut) {
    test::start();
    shortFrame();
    shortFrame(test::openCombo);
    shortFrames(enough);
    shortFrame(buttons::circle);
    CHECK(test::shows(">Main Page<"));
    showHelp("Saved.");
    shortFrame();
    CHECK(test::shows("Saved."));
    CHECK(!test::shows(">Main Page<"));
}

TEST(aPictureFadesWithTheMenuAndLoadsOnce) {
    constexpr uint64_t carA = 0xA1;
    test::start();
    shortFrame();
    shortFrame(test::openCombo);
    fake::loadedTextures.insert(carA);
    CHECK(test::choose("Pictures"));
    shortFrames(enough);
    const int32_t requests = fake::textureRequests;
    const int32_t loads = fakeGfx.loads;
    const auto opacity = [] { return fake::drawTextureCalls.back().args[10].i; };
    CHECK_EQUAL(opacity(), 255);

    shortFrame(test::openCombo);
    CHECK(opacity() > 0 && opacity() < 255);
    const size_t drawn = fake::drawTextureCalls.size();
    shortFrames(enough);
    CHECK(fake::drawTextureCalls.size() < drawn + 10);
    CHECK_EQUAL(fake::textureRequests, requests);
    CHECK_EQUAL(fakeGfx.loads, loads);
}

TEST(aMovementNeedsNoMoreCalls) {
    test::start();
    shortFrame();
    shortFrame(test::openCombo);
    shortFrames(enough);
    shortFrame(buttons::padDown);
    shortFrames(2); /* the hints have their pictures by now, and the icons their colors */
    CHECK(shownMovement().bar < 1.0F);
    const int32_t moving = fakeGfx.calls;
    shortFrames(enough);
    CHECK_EQUAL(moving, fakeGfx.calls);

    shortFrame(buttons::padUp);
    shortFrames(enough);
    shortFrame(buttons::cross);
    shortFrame();
    CHECK(shownMovement().slide > 0.0F);
    const int32_t sliding = fakeGfx.calls;
    shortFrames(enough);
    CHECK_EQUAL(sliding, fakeGfx.calls);
}

TEST(smoothMovementIsSaved) {
    test::start("smooth_movement=0\n");
    CHECK(!config.theme.movesSmoothly);
    resetLayout();
    CHECK(config.theme.movesSmoothly);
}
