#include "check.hpp"
#include "fake_gfx.hpp"
#include "game.hpp"
#include "menu.hpp"

#include "core/image_abi.hpp"
#include "core/render.hpp"
#include "core/themes.hpp"
#include "core/view.hpp"
#include "ol/gfx.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstring>

using namespace ol;

namespace {

constexpr int32_t settle = FakeMovie::settleRenders;
constexpr int32_t ready = FakeMovie::readyRenders;

FakeMovie makeHud(uint32_t children = 10) {
    return {FakeMovie::hudPath, children};
}

void show(const Page &page, int32_t visibleRows = 8) {
    Navigation navigation(page, visibleRows, test::openCombo);
    navigation.update(nextInput({}, test::openCombo, test::openCombo, {}, {}));
    resetMovement();
    publishView(navigation, config.theme, updateMovement(navigation, config.theme, 1.0F));
}

const ViewRow &shownRow(int32_t index) {
    static View view;
    CHECK(copyView(view));
    return view.rows[index];
}

bool shows(const char *text) {
    return fakeGfx.text.find(text) != std::string::npos;
}

} // namespace

TEST(ignoresOtherMovies) {
    test::startWithoutHud();
    FakeMovie map(FakeMovie::mapPath, 20);
    FakeMovie copy = makeHud(5);
    map.render(settle * 3);
    copy.render(settle * 3);
    CHECK(fakeGfx.lastContext == nullptr);
    CHECK(!isRenderReady());
}

TEST(waitsForTheHudToSettle) {
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    hud.render(settle - 1);
    CHECK_EQUAL(fakeGfx.builds, 0);
    hud.render(5);
    CHECK_EQUAL(fakeGfx.builds, 1);
    CHECK(fakeGfx.lastContext == hud.context());
    CHECK(isRenderReady());
    CHECK_EQUAL(fakeGfx.movedValues, 0);
}

namespace {

/* What a feature opens in the HUD. */
struct Opened {
    gfx::Object root;
    gfx::Shape shape;
    int32_t renders;
    int32_t gone;
};

Opened opened;

} // namespace

TEST(aFeatureUsesTheShapesOfTheGame) {
    test::startWithoutHud();
    opened.renders = 0;
    const uint64_t shape = addFakeObject(0, {.name = "a shape with a long name", .numbers = {{"width", 604.0}}});
    test::onRender = [] {
        char name[8];
        opened.shape.releaseShape();
        CHECK(opened.root.openRoot());
        CHECK(!opened.shape.openShape(opened.root, 200));
        CHECK(opened.shape.openShape(opened.root, 0));
        opened.shape.readText("name", name);
        CHECK_EQUAL(std::string(name), "a shape");
        CHECK_EQUAL(opened.shape.number("width"), 604.0);
        opened.shape.clear();
        opened.shape.drawEllipse({.width = 10.0F, .height = 20.0F}, 0xFFFFFF);
        opened.renders++;
    };
    test::onHudGone = [] {
        opened.shape.forgetShape();
        opened.gone++;
    };
    FakeMovie hud = makeHud();
    hud.render(settle + 2);
    CHECK_EQUAL(opened.renders, 3);
    CHECK_EQUAL(fakeGfx.movedValues, 0);
    CHECK_EQUAL(fakeGfx.unreleasedTexts, 0);
    CHECK_EQUAL(fakeGfx.objects[shape].drawn.size(), 1U);

    const int32_t gone = opened.gone;
    hud.replaceWith(nullptr);
    hud.render(1);
    CHECK_EQUAL(opened.gone, gone + 1);
    CHECK_EQUAL(opened.renders, 3);
    test::onRender = nullptr;
    test::onHudGone = nullptr;
}

TEST(aFeatureDrawsBehindTheMenu) {
    test::startWithoutHud();
    const auto behindMenu = [] { return fakeGfx.objects[0].children.front(); };
    test::onRender = [] {
        opened.shape.releaseShape();
        CHECK(opened.shape.create(opened.root));
        CHECK(gfx::addBehindMenu(opened.shape));
    };
    test::onHudGone = [] { opened.shape.forgetShape(); };
    FakeMovie hud = makeHud();
    hud.render(settle + 2);
    CHECK(fakeGfx.objects[0].children.size() > 1); /* the menu is in front of it */
    CHECK(!fakeGfx.objects[behindMenu()].children.empty());
    test::onRender = [] { gfx::removeBehindMenu(opened.shape); };
    const size_t drawings = fakeGfx.objects[behindMenu()].children.size();
    hud.render(1);
    CHECK_EQUAL(fakeGfx.objects[behindMenu()].children.size(), drawings - 1);
    test::onRender = nullptr;
    test::onHudGone = nullptr;
}

TEST(rebuildsAfterAReload) {
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    hud.render(settle);
    CHECK_EQUAL(fakeGfx.builds, 1);

    /* Same holder and context, new movie: the old objects must not be touched again. */
    FakeMovie next = makeHud();
    next.shareContextOf(hud);
    hud.replaceWith(&next);
    const int32_t draws = fakeGfx.draws;
    hud.render(settle - 1);
    CHECK_EQUAL(fakeGfx.draws, draws);
    CHECK_EQUAL(fakeGfx.builds, 1);
    CHECK(!isRenderReady());
    hud.render(5);
    CHECK_EQUAL(fakeGfx.builds, 2);
    CHECK(isRenderReady());
}

TEST(triesAgainWhenTheHudWasNotReady) {
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    fakeGfx.isBroken = true;
    hud.render(settle + 5);
    CHECK_EQUAL(fakeGfx.builds, 1);
    CHECK(!isRenderReady());

    fakeGfx.isBroken = false;
    hud.render(5);
    CHECK_EQUAL(fakeGfx.builds, 1);
    test::frames(60);
    hud.render(5);
    CHECK_EQUAL(fakeGfx.builds, 2);
    CHECK(isRenderReady());
}

TEST(dropsTheTargetWhileTheMovieIsGone) {
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    hud.render(settle);
    hud.replaceWith(nullptr);
    hud.render(1);
    CHECK(!isRenderReady());
    /* The movie coming back at the same address is still a new movie. */
    hud.replaceWith(&hud);
    hud.render(settle);
    CHECK_EQUAL(fakeGfx.builds, 2);
}

TEST(followsTheHudToAnotherHolder) {
    test::startWithoutHud();
    FakeMovie first = makeHud();
    FakeMovie second = makeHud(12);
    first.render(settle);
    for (int32_t i = 0; i < settle * 2; i++) {
        first.render(1);
        second.render(1);
    }
    CHECK_EQUAL(fakeGfx.builds, 1);
    CHECK(fakeGfx.lastContext == first.context());
    second.render(settle);
    CHECK_EQUAL(fakeGfx.builds, 2);
    CHECK(fakeGfx.lastContext == second.context());
}

TEST(showsTheMenuOnlyWithItsImages) {
    test::startWithoutHud();
    fakeGfx.imageWidth = 0.0;
    FakeMovie hud = makeHud();
    hud.render(settle + 40);
    CHECK_EQUAL(fakeGfx.loaders, 4 + (4 * mostRows)); /* two headers, the scene, that of the card, and the icons */
    CHECK(fakeGfx.loads >= 3);
    CHECK(!isRenderReady());
    test::frame();
    test::frame(test::openCombo);
    hud.render(1);
    CHECK_EQUAL(fakeGfx.loaderResizes, 0);
    CHECK_EQUAL(fakeGfx.text, "");

    fakeGfx.imageWidth = 806.0;
    hud.render(1);
    CHECK(isRenderReady());
    test::frame();
    test::frame(test::openCombo);
    hud.render(20);
    CHECK(fakeGfx.loaderResizes > 0);
    CHECK(shows("Main Page"));
    const int32_t loads = fakeGfx.loads;
    hud.render(40);
    CHECK_EQUAL(fakeGfx.loads, loads);
}

TEST(anImageIsNeverScaledToNothing) {
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    hud.render(settle);
    gfx::Object root;
    gfx::Image image;
    CHECK(root.create("flash.display.Sprite") && image.create(root));
    image.show("img://0/1");
    image.poll();
    image.poll();
    CHECK(image.isLoaded());
    image.place({.width = 800.0F, .height = 200.0F});
    const int32_t resizes = fakeGfx.loaderResizes;
    image.place({.width = 800.0F, .height = 0.0F});
    CHECK_EQUAL(fakeGfx.loaderResizes, resizes);
    CHECK_EQUAL(image.object().number("height"), 200.0);
}

TEST(reloadsAnIconOnlyWhenItChanges) {
    static constexpr Item first[] = {Info("A", nullptr).icon(0x030615b8)};
    static constexpr Item second[] = {Info("B", nullptr).icon(0xd337c4a6)};
    static constexpr Page firstPage = {.title = "One", .items = first};
    static constexpr Page secondPage = {.title = "Two", .items = second};
    test::startWithoutHud();
    show(firstPage);
    FakeMovie hud = makeHud();
    hud.render(ready + 15);
    CHECK_EQUAL(fakeGfx.url, "img://7862371198674901435/50730424");
    CHECK_EQUAL(fakeGfx.loads, 3); /* the header, the scene and the icon */
    CHECK_EQUAL(fakeGfx.unloads, 0);

    show(secondPage);
    hud.render(20);
    CHECK_EQUAL(fakeGfx.url, "img://7862371198674901435/-751319898");
    CHECK_EQUAL(fakeGfx.loads, 4);
    CHECK_EQUAL(fakeGfx.unloads, 1);
}

TEST(anIconCanHaveAColor) {
    static constexpr Item colored[] = {Info("A", nullptr).icon(0x030615b8, 0xff0033)};
    static constexpr Item plain[] = {Info("B", nullptr).icon(0x030615b8)};
    static constexpr Page coloredPage = {.title = "One", .items = colored};
    static constexpr Page plainPage = {.title = "Two", .items = plain};
    test::startWithoutHud();
    show(coloredPage);
    FakeMovie hud = makeHud();
    hud.render(ready + 1);
    CHECK_EQUAL(fakeGfx.tint[0].white(), 1.0);
    CHECK_EQUAL(fakeGfx.tint[1].white(), 0.0);
    CHECK_EQUAL(fakeGfx.tint[2].white(), 0.2);

    show(plainPage);
    hud.render(1);
    CHECK_EQUAL(fakeGfx.tint[1].white(), 1.0);
    CHECK_EQUAL(fakeGfx.tint[2].white(), 1.0);
}

TEST(anIconCanHaveAnotherBehindIt) {
    static constexpr Item items[] = {Info("A", nullptr).icon(0x030615b8, 0, 0x1f3e1660)};
    static constexpr Page page = {.title = "One", .items = items};
    test::startWithoutHud();
    show(page);
    FakeMovie hud = makeHud();
    hud.render(ready + 15);
    CHECK_EQUAL(fakeGfx.loads, 4); /* the header, the scene and both icons */
}

TEST(aChoiceCanHaveAnIconForEachName) {
    static const char *const names[] = {"Clear", "Rain", nullptr};
    static constexpr Icon looks[] = {{.texture = 1}, {.texture = 2, .color = 3, .back = 4}};
    static int32_t choice;
    static constexpr Item items[] = {Choice("Weather", choice, names).icons(looks)};
    static constexpr Page page = {.title = "World", .items = items};
    test::startWithoutHud();
    choice = 0;
    show(page);
    CHECK_EQUAL(shownRow(0).icon.texture, 1);
    choice = 1;
    show(page);
    CHECK_EQUAL(shownRow(0).icon.texture, 2);
    CHECK_EQUAL(shownRow(0).icon.color, 3);
    CHECK_EQUAL(shownRow(0).icon.back, 4);
}

TEST(rowsShowTheirControls) {
    static const char *const names[] = {"Clear", "Rain", "Fog", nullptr};
    static constexpr IntRange range = {.min = -10, .max = 30, .step = 1, .initial = 0};
    static constexpr FloatRange floatRange = {.min = 1.0F, .max = 3.0F, .step = 0.5F, .initial = 1.0F, .decimals = 1};
    static constexpr Page inner = {.title = "Inner"};
    static bool on = true;
    static int32_t number = 0;
    static int32_t choice = 1;
    static float size = 9.0F;
    static constexpr Item items[] = {
        Toggle("Switch", on),
        Number("Number", number, range, "%"),
        Choice("Weather", choice, names),
        Number("Size", size, floatRange),
        Submenu("Inner", inner),
        Choice("Missing", choice, names).needs(needs<addresses::warp>),
        Choice("Only the name", choice, names).withoutPosition(),
    };
    static constexpr Page page = {.title = "Controls", .items = items};
    test::startWithoutHud();
    test::remove(addresses::warp);
    show(page);
    CHECK_EQUAL(shownRow(0).control, Control::Switch);
    CHECK(shownRow(0).on);
    CHECK_EQUAL(shownRow(1).control, Control::Slider);
    CHECK_EQUAL(shownRow(1).fill, 0.25F);
    CHECK_EQUAL(shownRow(2).control, Control::Choice);
    CHECK_EQUAL(shownRow(2).position, 2);
    CHECK_EQUAL(shownRow(2).choices, 3);
    CHECK_EQUAL(shownRow(3).fill, 1.0F);
    CHECK_EQUAL(shownRow(4).control, Control::Submenu);
    CHECK(shownRow(5).disabled);
    CHECK_EQUAL(shownRow(5).control, Control::None);
    CHECK_EQUAL(shownRow(6).control, Control::Choice);
    CHECK_EQUAL(shownRow(6).choices, 0);
}

TEST(aSwitchForSeveralStandsInTheMiddleWhileSomeAreOn) {
    static bool first;
    static bool second;
    static constexpr bool *const both[] = {&first, &second};
    static constexpr Item items[] = {ToggleGroup("Both", both)};
    static constexpr Page page = {.title = "Controls", .items = items};
    test::startWithoutHud();
    show(page);
    CHECK_EQUAL(shownRow(0).control, Control::Switch);
    CHECK_EQUAL(shownRow(0).fill, 0.0F);
    CHECK_EQUAL(shownRow(0).value, "");
    second = true;
    show(page);
    CHECK(!shownRow(0).on);
    CHECK_EQUAL(shownRow(0).fill, 0.5F);
    CHECK_EQUAL(shownRow(0).value, "Partial");
    first = true;
    show(page);
    CHECK(shownRow(0).on);
    CHECK_EQUAL(shownRow(0).fill, 1.0F);
    CHECK_EQUAL(shownRow(0).value, "");
}

TEST(valuesThatAreNotNormalHaveADot) {
    static constexpr IntRange range = {.min = 0, .max = 10, .step = 1, .initial = 0};
    static constexpr FloatRange floatRange = {.min = 0.5F, .max = 2.0F, .step = 0.25F, .initial = 1.0F, .decimals = 2};
    static int32_t other = 7;
    static constexpr Item items[] = {
        Number("Speed", test::speed, range),
        Number("Size", test::size, floatRange),
        Choice("Color", test::color, test::colorNames),
        Number("Not a setting", other, range),
        Toggle("Flag", test::flag),
    };
    static constexpr Page page = {.title = "Changed", .items = items};
    test::startWithoutHud();
    show(page);
    for (int32_t i = 0; i < count(items); i++) {
        CHECK(!shownRow(i).changed);
    }
    test::speed = 4;
    test::size = 1.25F;
    test::color = 2;
    test::flag = !test::flag;
    show(page);
    CHECK(shownRow(0).changed);
    CHECK(shownRow(1).changed);
    CHECK(shownRow(2).changed);
    CHECK(!shownRow(3).changed);
    CHECK(!shownRow(4).changed);
}

TEST(aChoiceBetweenNumbersShowsOnlyItsName) {
    static const char *const names[] = {"x1", "x2", nullptr};
    static int32_t choice = 1;
    static constexpr Item items[] = {Choice("Speed", choice, names).withoutPosition()};
    static constexpr Page page = {.title = "Car", .items = items};
    test::startWithoutHud();
    show(page);
    FakeMovie hud = makeHud();
    hud.render(ready + 1);
    CHECK(shows(">x2</font>"));
    CHECK(!shows(">x2   2</font>"));
}

TEST(aSubmenuCanShowWhatIsChosenOnItsPage) {
    static constexpr Page inner = {.title = "Inner"};
    static constexpr Item items[] = {
        Submenu("Model", inner).shows([](TextWriter &out) { out.append("Fox"); }),
        Submenu("Plain", inner),
        Submenu("Same", inner).shows([](TextWriter &out, const Item &item) { out.append(item.label()); }),
    };
    static constexpr Page page = {.title = "Guards", .items = items};
    test::startWithoutHud();
    show(page);
    CHECK_EQUAL(shownRow(0).control, Control::Submenu);
    CHECK_EQUAL(std::string(shownRow(0).value), "Fox");
    CHECK_EQUAL(std::string(shownRow(1).value), "");
    CHECK_EQUAL(std::string(shownRow(2).value), "Same");
    FakeMovie hud = makeHud();
    hud.render(ready + 1);
    CHECK(shows(">Fox</font>"));
}

TEST(aRowIsDisabledWhileAnotherTakesItsPlace) {
    static bool isRandom = true;
    static bool isUsed = false;
    static constexpr Page inner = {.title = "Inner"};
    static constexpr Item items[] = {
        Submenu("Model", inner).shows([](TextWriter &out) { out.append("Fox"); }).disabledWhile(isRandom),
        Toggle("Used", isUsed).disabledWhile(isRandom),
    };
    static constexpr Page page = {.title = "Guards", .items = items};
    test::startWithoutHud();
    show(page);
    CHECK(shownRow(0).disabled);
    CHECK_EQUAL(shownRow(0).control, Control::None);
    CHECK_EQUAL(std::string(shownRow(0).value), "Fox");
    CHECK(shownRow(1).disabled);
    isRandom = false;
    show(page);
    CHECK(!shownRow(0).disabled);
    CHECK_EQUAL(shownRow(0).control, Control::Submenu);
    CHECK(!shownRow(1).disabled);
}

TEST(aChoiceShowsItsPositionWhenThereIsRoom) {
    static const char *const names[] = {"Clear", "Rain", nullptr};
    static int32_t choice = 1;
    static constexpr Item items[] = {Choice("Weather", choice, names)};
    static constexpr Page page = {.title = "World", .items = items};
    test::startWithoutHud();
    show(page);
    FakeMovie hud = makeHud();
    hud.render(ready + 1);
    CHECK(shows(">Rain   2</font>"));
    CHECK(!shows(">Rain</font>"));
    fakeGfx.textWidth = 400.0;
    hud.render(1);
    CHECK(shows(">Rain</font>"));
}

TEST(aNumberThatIsTooLongIsMadeSmaller) {
    static constexpr IntRange range = {.min = 0, .max = 2000, .step = 50, .initial = 0};
    static int32_t speed = 2000;
    static constexpr Item items[] = {Number("Speed", speed, range, " km/h")};
    static constexpr Page page = {.title = "Car", .items = items};
    const auto sizeOf = [](const std::string &text) {
        const size_t end = fakeGfx.text.rfind(text);
        const size_t start = fakeGfx.text.rfind("size=\"", end) + 6;
        return std::stoi(fakeGfx.text.substr(start));
    };
    test::startWithoutHud();
    fakeGfx.letterWidth = 5.0;
    show(page);
    FakeMovie hud = makeHud();
    hud.render(ready + 1);
    const int32_t normal = sizeOf(">2000 km/h<");
    fakeGfx.letterWidth = 25.0;
    hud.render(1);
    CHECK(sizeOf(">2000 km/h<") < normal);
}

TEST(aLongNameLeavesRoomForItsValue) {
    static const char *const names[] = {"Off", "Very slow", nullptr};
    static int32_t speed = 0;
    static constexpr Item items[] = {Choice("Slow motion while the menu is open", speed, names), Info("A", nullptr)};
    static constexpr Page page = {.title = "Settings", .items = items};
    test::startWithoutHud();
    fakeGfx.letterWidth = 20.0;
    FakeMovie hud = makeHud();
    show(page);
    hud.render(ready + 1);
    const std::string &text = fakeGfx.text;
    const size_t label = text.find(">Slow motion while the menu is open<");
    CHECK(label != std::string::npos);
    CHECK(text.rfind("size=\"32\"", label) == std::string::npos ||
          text.rfind("size=\"", label) > text.rfind("size=\"32\"", label));
}

TEST(longPagesHaveAScrollbar) {
    static constexpr Item items[] = {Info("A", nullptr), Info("B", nullptr), Info("C", nullptr)};
    static constexpr Page page = {.title = "Letters", .items = items};
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    show(page, 3);
    hud.render(ready + 1);
    const size_t fills = fakeGfx.fills.size();
    show(page, 2);
    hud.render(1);
    CHECK_EQUAL(fakeGfx.fills.size(), fills + 2);
}

TEST(theScrollbarAndIconsCanBeSwitchedOff) {
    static constexpr Item items[] = {Info("A", nullptr).icon(1), Info("B", nullptr).icon(2), Info("C", nullptr)};
    static constexpr Page page = {.title = "Letters", .items = items};
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    show(page, 2);
    hud.render(ready + 1);
    const size_t fills = fakeGfx.fills.size();
    CHECK_EQUAL(shownRow(0).icon.texture, 1);

    config.theme.showsScrollbar = false;
    config.theme.showsIcons = false;
    show(page, 2);
    hud.render(1);
    CHECK_EQUAL(fakeGfx.fills.size(), fills - 2);
    CHECK_EQUAL(shownRow(0).icon.texture, 0);
}

TEST(iconsWithoutAColorGetTheOneOfTheTheme) {
    static constexpr Item items[] = {Info("A", nullptr).icon(1)};
    static constexpr Page page = {.title = "Letters", .items = items};
    test::startWithoutHud();
    FakeMovie hud = makeHud();
    config.theme.colors[static_cast<int32_t>(ColoredPart::Icons)] = 0x00FF00;
    config.theme.colors[static_cast<int32_t>(ColoredPart::SelectedText)] = 0x0000FF;
    show(page);
    hud.render(ready + 1);
    config.theme.colors[static_cast<int32_t>(ColoredPart::SelectionLeft)] = 0xFF0000;
    hud.render(1);
    CHECK_EQUAL(fakeGfx.tint[2].white(), 1.0); /* on the bar of the selected row */
    CHECK_EQUAL(fakeGfx.tint[1].white(), 0.0);
    CHECK_EQUAL(fakeGfx.tint[0].black(), 1.0); /* its lines have the color of the bar */
    CHECK_EQUAL(fakeGfx.tint[2].black(), 0.0);
}

TEST(eitherAllRowsLeaveRoomForAnIconOrNoneHasOne) {
    static constexpr Item few[] = {Info("A", nullptr).icon(1), Info("B", nullptr), Info("C", nullptr)};
    static constexpr Item half[] = {Section("Heading"), Info("A", nullptr).icon(1), Info("B", nullptr)};
    static constexpr Item marked[] = {Info("A", nullptr).icon(1, 0x00ff00), Info("B", nullptr), Info("C", nullptr)};
    static constexpr Page fewPage = {.title = "Few", .items = few};
    static constexpr Page halfPage = {.title = "Half", .items = half};
    static constexpr Page markedPage = {.title = "Marked", .items = marked};
    test::startWithoutHud();
    show(fewPage);
    CHECK_EQUAL(shownRow(0).icon.texture, 0);
    CHECK(!shownRow(0).isIndented);
    show(halfPage);
    CHECK_EQUAL(shownRow(1).icon.texture, 1);
    CHECK(shownRow(2).isIndented);
    show(markedPage);
    CHECK_EQUAL(shownRow(0).icon.texture, 1);
    CHECK(shownRow(1).isIndented);
}

TEST(notesAreASmallerTextWithLinesThatAreCloseTogether) {
    static constexpr Item items[] = {Info("A row", nullptr).icon(1), Info("Another row", nullptr), Note("A short line"),
                                     Note("The next one"), Note("A very long line of text")};
    static constexpr Page page = {.title = "Notes", .items = items};
    const auto fieldOf = [](const std::string &text) {
        for (const auto &[number, object] : fakeGfx.objects) {
            if (object.html.find(">" + text + "<") != std::string::npos) {
                return object;
            }
        }
        return FakeObject();
    };
    const auto sizeOf = [&](const std::string &text) {
        const std::string html = fieldOf(text).html;
        const size_t at = html.find("size=\"");
        return at == std::string::npos ? 0 : std::stoi(html.substr(at + 6));
    };
    test::startWithoutHud();
    fakeGfx.letterWidth = 40.0;
    FakeMovie movie(FakeMovie::hudPath, 10);
    show(page);
    movie.render(FakeMovie::readyRenders + 1);
    CHECK(shownRow(2).note);
    CHECK_EQUAL(shownRow(2).icon.texture, 0);
    CHECK(sizeOf("A short line") > 0);
    CHECK(sizeOf("A short line") < sizeOf("A row"));
    CHECK(sizeOf("A very long line of text") < sizeOf("A short line"));
    const auto distance = [&](const std::string &above, const std::string &below) {
        return fieldOf(below).numbers.at("y") - fieldOf(above).numbers.at("y");
    };
    CHECK(distance("A short line", "The next one") < distance("A row", "Another row") * 0.8);
}

TEST(aRowCanShowASampleOfAColor) {
    static const char *const names[] = {"None", "Red", "Green", nullptr};
    static constexpr uint32_t colors[] = {noColor, 0xfe0102, 0x03fd04};
    static int32_t choice;
    static bool on;
    static constexpr IntRange range = {.min = 0, .max = 9, .step = 1, .initial = 0};
    static constexpr Page inner = {.title = "Inner"};
    static constexpr Item items[] = {
        Choice("Smoke", choice, names).color([](const Item &item) { return colors[*item.choice().index]; }),
        Action("Black", [] {}).color(0x000000),
        Number("Shade", choice, range).color(0x112233),
        Submenu("Inner", inner).color(0x112234),
        Toggle("Light", on).color(0x112235),
        Action("Missing", [] {}).color(0x112236).needs(needs<addresses::warp>),
        Info("Plain", nullptr),
    };
    static constexpr Page page = {.title = "Colors", .items = items};
    const auto draws = [](uint32_t color) { return std::ranges::count(fakeGfx.fills, color); };
    test::startWithoutHud();
    test::remove(addresses::warp);
    choice = 0;
    show(page);
    CHECK_EQUAL(shownRow(0).sample, noColor);
    CHECK_EQUAL(shownRow(1).sample, 0U);
    CHECK_EQUAL(shownRow(5).sample, noColor);
    CHECK_EQUAL(shownRow(6).sample, noColor);

    choice = 1;
    show(page);
    CHECK_EQUAL(shownRow(0).sample, 0xfe0102U);
    FakeMovie hud = makeHud();
    hud.render(ready + 1);
    for (const uint32_t color : {0xfe0102U, 0x112233U, 0x112234U, 0x112235U}) {
        CHECK_EQUAL(draws(color), 1);
    }
    CHECK_EQUAL(draws(0x112236), 0);

    choice = 2;
    config.theme.showsIcons = false;
    show(page);
    hud.render(1);
    CHECK_EQUAL(draws(0xfe0102), 0);
    CHECK_EQUAL(draws(0x03fd04), 1);
}

TEST(aRowCanHaveADotForSomethingNew) {
    static bool isNew;
    static int32_t asked;
    static int32_t choice;
    static bool on;
    static constexpr auto hasNews = [](const Item & /*item*/) {
        asked++;
        return isNew;
    };
    static constexpr IntRange range = {.min = 0, .max = 9, .step = 1, .initial = 0};
    static const char *const names[] = {"None", "Red", nullptr};
    static constexpr Page inner = {.title = "Inner"};
    static constexpr Item items[] = {
        Info("Selected", nullptr).dotWhile(hasNews),
        Info("Newest", [](TextWriter &out) { out.append("2.0"); }).dotWhile(hasNews),
        Submenu("Inner", inner).dotWhile(hasNews),
        Choice("Smoke", choice, names).dotWhile(hasNews),
        Number("Shade", choice, range).dotWhile(hasNews),
        Toggle("Light", on).dotWhile(hasNews),
        Info("Plain", nullptr),
        Action("Out of sight", [] {}).dotWhile(hasNews),
    };
    static constexpr Page page = {.title = "News", .items = items};
    constexpr uint32_t accent = 0xfe0102;
    constexpr uint32_t selectedText = 0x03fd04;
    const auto dots = [](uint32_t color) {
        return std::ranges::count_if(fakeGfx.rounds, [color](const FakeRound &round) {
            return round.color == color && round.width == round.height;
        });
    };
    test::startWithoutHud();
    config.theme.style = static_cast<int32_t>(MenuStyle::Classic);
    config.theme.showsScrollbar = false;
    config.theme.colors[static_cast<int32_t>(ColoredPart::Controls)] = accent;
    config.theme.colors[static_cast<int32_t>(ColoredPart::SelectedText)] = selectedText;
    FakeMovie hud = makeHud();
    isNew = false;
    show(page, 7);
    hud.render(ready + 1);
    const size_t fills = fakeGfx.fills.size();
    CHECK_EQUAL(dots(accent), 0);
    CHECK_EQUAL(dots(selectedText), 0);

    isNew = true;
    asked = 0;
    show(page, 7);
    CHECK_EQUAL(asked, 6);
    CHECK(shownRow(0).hasDot);
    CHECK(!shownRow(6).hasDot);
    hud.render(1);
    CHECK_EQUAL(dots(accent), 5);
    CHECK_EQUAL(dots(selectedText), 1);
    CHECK_EQUAL(fakeGfx.fills.size(), fills + 6);
}

TEST(aDotAndASampleStandBesideEachOther) {
    static constexpr IntRange range = {.min = 0, .max = 9, .step = 1, .initial = 0};
    static const char *const names[] = {"None", "Red", nullptr};
    static int32_t choice;
    static bool on;
    static constexpr uint32_t sample = 0x112233;
    static constexpr auto always = [](const Item & /*item*/) { return true; };
    static constexpr Page inner = {.title = "Inner"};
    static constexpr Item items[] = {
        Info("Selected", nullptr),
        Info("Info", nullptr).color(sample).dotWhile(always),
        Submenu("Inner", inner).color(sample).dotWhile(always),
        Choice("Smoke", choice, names).color(sample).dotWhile(always),
        Number("Shade", choice, range).color(sample).dotWhile(always),
        Toggle("Light", on).color(sample).dotWhile(always),
    };
    static constexpr Page page = {.title = "News", .items = items};
    constexpr uint32_t accent = 0xfe0102;
    test::startWithoutHud();
    config.theme.showsScrollbar = false;
    config.theme.colors[static_cast<int32_t>(ColoredPart::Controls)] = accent;
    choice = 0;
    FakeMovie hud = makeHud();
    show(page);
    hud.render(ready + 1);
    std::vector<FakeRound> dots;
    std::vector<FakeRound> samples;
    for (const FakeRound &round : fakeGfx.rounds) {
        if (round.color == sample) {
            samples.push_back(round);
        } else if (round.color == accent && round.width == round.height) {
            dots.push_back(round);
        }
    }
    CHECK_EQUAL(dots.size(), 5U);
    CHECK_EQUAL(samples.size(), 5U);
    for (size_t i = 0; i < dots.size(); i++) {
        CHECK(samples[i].x + samples[i].width < dots[i].x);
    }
}

TEST(onlyRowsInSightAreAskedForTheirColor) {
    static int32_t asked;
    static constexpr auto ask = [](const Item & /*item*/) {
        asked++;
        return noColor;
    };
    static constexpr Item items[] = {
        Info("A", nullptr).color(ask), Info("B", nullptr).color(ask), Info("C", nullptr).color(ask),
        Info("D", nullptr).color(ask), Info("E", nullptr).color(ask),
    };
    static constexpr Page page = {.title = "Letters", .items = items};
    test::startWithoutHud();
    asked = 0;
    show(page, 2);
    CHECK_EQUAL(asked, 2);
}

/* --- Images ---------------------------------------------------------------------------------- */

namespace {

struct Texture {
    uint32_t width;
    uint32_t height;
    uint64_t pitch;
    uint64_t size;
    uint8_t *data;
};

using Vec2 = detail::ImageVec2;

uint8_t pixels[ThemeBox::headerWidth * ThemeBox::mostHeaderLines * 4];
Texture shownTexture;
Vec2 blurSize;

/* The game's image object, with its texture at 0x38. */
alignas(8) uint8_t image[0x40];

void *fakeCreateImage(uint64_t /*a*/, uint64_t /*b*/, detail::ImageSize *size, uint64_t /*c*/, uint64_t /*d*/,
                      uint64_t /*e*/) {
    shownTexture = {.width = size->width,
                    .height = size->height,
                    .pitch = uint64_t{size->width} * 4,
                    .size = sizeof pixels,
                    .data = pixels};
    putPointer(image, 0x38, &shownTexture);
    return image;
}

void *fakeWrapTexture(uint64_t manager, uint64_t /*dictionary*/, uint32_t texture, uint32_t flags, uint32_t /*a*/,
                      uint32_t /*b*/, Vec2 /*origin*/, Vec2 size) {
    CHECK(manager == reinterpret_cast<uint64_t>(image));
    CHECK_EQUAL(texture, 0xdd31fa76);
    CHECK_EQUAL(flags, 7);
    blurSize = size;
    return image;
}

/* Asks as the game does: a tagged pointer to a string with its text at 0xc. */
void *requestImage(const char *url, void *creator = nullptr, void *args = nullptr) {
    alignas(8) uint8_t string[0x80] = {};
    std::strcpy(reinterpret_cast<char *>(string) + 0xc, url);
    uintptr_t tagged = reinterpret_cast<uintptr_t>(string) | 1U;
    return ol_core_image(creator, args, &tagged);
}

uint32_t pixelAt(uint32_t x, uint32_t y) {
    const uint8_t *pixel = pixels + (((y * shownTexture.width) + x) * 4);
    return uint32_t{pixel[0]} << 16 | uint32_t{pixel[1]} << 8 | pixel[2];
}

} // namespace

TEST(servesOnlyItsOwnImages) {
    test::startWithoutHud();
    test::put(addresses::gfxCreateImage, fakeCreateImage);
    CHECK(!requestImage("img://0/1936745588"));
    CHECK(!requestImage("img://0/18693754890"));

    CHECK(requestImage(headerUrl(1).text()));
    CHECK_EQUAL(pixelAt(0, 1), 0x070809);
    CHECK_EQUAL(pixelAt(1, 1), 0x0A0B0C);
}

TEST(drawsTheGearItself) {
    test::startWithoutHud();
    test::put(addresses::gfxCreateImage, fakeCreateImage);
    CHECK(requestImage(iconUrl(icons::gear).text()));
    CHECK_EQUAL(shownTexture.width, 64U);
    const auto opacityAt = [](uint32_t x, uint32_t y) { return pixels[(((y * 64) + x) * 4) + 3]; };
    CHECK_EQUAL(opacityAt(0, 0), 0);
    CHECK_EQUAL(opacityAt(32, 32), 0); /* the hole */
    CHECK_EQUAL(opacityAt(32, 10), 255);
    CHECK_EQUAL(pixelAt(32, 10), 0xFFFFFFU); /* a tooth */
    CHECK_EQUAL(opacityAt(32, 6), 255);
    CHECK_EQUAL(pixelAt(32, 6), 0U); /* its edge */
    CHECK_EQUAL(pixelAt(20, 32), 0xFFFFFFU);
}

TEST(servesThePicturesOfATheme) {
    const OwnTheme themes[] = {test::ownTheme("Beach")};
    test::startWithoutHud("theme=themes/Beach\n", themes);
    test::put(addresses::gfxCreateImage, fakeCreateImage);
    test::frame();
    ThemeBox &box = test::game.host.shared->themes;
    box.header[3] = 0x12;
    box.header[4] = 0x34;
    box.header[5] = 0x56;
    box.answer = {.hasHeader = 1, .headerLines = 109, .wanted = box.wanted};
    test::frame();
    CHECK(requestImage(headerUrl(currentHeader()).text()));
    CHECK_EQUAL(shownTexture.width, uint32_t{ThemeBox::headerWidth});
    CHECK_EQUAL(shownTexture.height, 109U);
    CHECK_EQUAL(pixelAt(1, 0), 0x123456U);
    CHECK(!requestImage(headerUrl(currentHeader() + 1).text()));
}

TEST(servesTheBlurredScene) {
    constexpr const char *url = "img://0/1869375491";
    alignas(8) uint8_t creator[0x20] = {};
    alignas(8) uint8_t args[0x20] = {};
    test::startWithoutHud();
    test::put(addresses::gfxCreateImage, fakeCreateImage);
    test::put(addresses::gfxTextureImage, fakeWrapTexture);
    putPointer(creator, 0x10, image);
    args[0x10] = 7;
    CHECK(!requestImage(url, creator, args));
    test::game.blurSize[0] = 960;
    test::game.blurSize[1] = 540;
    CHECK(requestImage(url, creator, args) == image);
    CHECK_EQUAL(blurSize.x, 960.0F);
    CHECK_EQUAL(blurSize.y, 540.0F);
}

TEST(asksForBlurOnlyWhileOpen) {
    test::startWithoutHud();
    test::game.blurRequests = 2;
    FakeMovie hud = makeHud();
    hud.render(ready);
    test::frame();
    CHECK_EQUAL(test::game.blurRequests, 2);
    test::press(test::openCombo);
    CHECK_EQUAL(test::game.blurRequests, 3);
    test::press(test::openCombo);
    CHECK_EQUAL(test::game.blurRequests, 2);
}

TEST(numberReleasesAnUnexpectedCountedValue) {
    test::start();
    static gfx::Object object;
    object.forget();
    CHECK(object.create("flash.display.Sprite"));
    CHECK_EQUAL(object.number("unexpectedObject"), 0.0);
    test::game.hud->render(1);
    CHECK_EQUAL(fakeGfx.movedValues, 0);
    CHECK_EQUAL(object.number("name"), 0.0);
    CHECK_EQUAL(fakeGfx.unreleasedTexts, 0);
    object.release();
}
