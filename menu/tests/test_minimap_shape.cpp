#include "check.hpp"
#include "core/render.hpp"
#include "fake_gfx.hpp"
#include "recorded.hpp"

#include "misc/minimap_shape.hpp"
#include "ol/ol.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace ol;

namespace {

struct Box4 {
    float width;
    float height;
    float x;
    float y;
};

struct Part {
    const void *table;
    const Part *parent;
    Box4 box;
    uint32_t count;
    alignas(4) uint8_t children[8]; /* a pointer */
    void *drawing;
    Part *inner;
    float icons;
    float closeness;
    float view;
};

struct Drawing {
    const void *table;
    float corners;
    float player;
    uint8_t outline;
    float edges[4];
};

struct Settings {
    uint8_t before[0x118];
    uint32_t kind;
    float tilt;
    float scale;
};

constexpr int32_t settle = FakeMovie::settleRenders;
constexpr Box4 small = {.width = 604.0F, .height = 336.0F, .x = 64.0F, .y = 1768.0F};
constexpr Box4 smallWhole = {.width = 764.0F, .height = 496.0F, .x = -16.0F, .y = 1688.0F};

bool isNear(float a, double b) {
    return std::fabs(a - b) < 0.1;
}

/* The minimap of the game: its parts, and the objects that show them in the movie. */
class FakeMinimap {
  public:
    FakeMinimap() {
        holder_ = {.table = nullptr, .parent = nullptr, .box = {.x = 64.0F, .y = 2104.0F}};
        map_ = {.parent = &holder_, .box = smallWhole, .count = 2};
        mask = {.parent = &map_, .box = small};
        middle_ = {.parent = &map_, .box = smallWhole, .count = 1};
        part = {
            .table = &partClass_,
            .parent = &middle_,
            .box = smallWhole,
            .drawing = &drawing,
            .inner = &inner,
            .icons = 1.0F,
            .closeness = 1.2F,
            .view = 46.25F,
        };
        inner = {.parent = &part, .box = small};
        drawing = {
            .table = &drawingClass_,
            .corners = 41.6F,
            .player = 0.7F,
            .outline = 1,
            .edges = {83.27F, 1046.71F, 869.1F, 624.0F},
        };
        std::memcpy(map_.children, &firstOfMap_, sizeof firstOfMap_);
        std::memcpy(middle_.children, &firstOfMiddle_, sizeof firstOfMiddle_);
    }

    void use() {
        test::put(menu::addresses::mapPartClass, &partClass_);
        test::put(menu::addresses::mapDrawingClass, &drawingClass_);
        test::put(menu::values::hudPartParent, offsetof(Part, parent));
        test::put(menu::values::hudPartBox, offsetof(Part, box));
        test::put(menu::values::hudPartChildren, offsetof(Part, count));
        test::put(menu::values::mapPartDrawing, offsetof(Part, drawing));
        test::put(menu::values::mapPartInner, offsetof(Part, inner));
        test::put(menu::values::mapPartCloseness, offsetof(Part, closeness));
        test::put(menu::values::mapPartView, offsetof(Part, view));
        test::put(menu::values::mapPartIcons, offsetof(Part, icons));
        test::put(menu::values::mapCorners, offsetof(Drawing, corners));
        test::put(menu::values::mapPlayer, offsetof(Drawing, player));
        test::put(menu::values::mapOutline, offsetof(Drawing, outline));
        test::put(menu::values::mapEdges, offsetof(Drawing, edges));
        test::put(menu::addresses::mapSettings, &settings_);
        test::put(menu::values::mapTilt, offsetof(Settings, tilt));
        test::put(menu::values::mapScale, offsetof(Settings, scale));

        addFakeObject(0, {.name = "something else"});
        holder = addFakeObject(0, {});
        for (int32_t i = 0; i < 3; i++) {
            addFakeObject(holder, {});
        }
        map = addFakeObject(holder, {.name = nameOf(map_), .numbers = {{"x", -0.8}, {"y", 11.6}}});
        addFakeObject(map, {});
        maskObject = addFakeObject(map, {.name = nameOf(mask)});
        for (int32_t i = 0; i < 6; i++) {
            addFakeObject(map, {});
        }
    }

    [[nodiscard]] static const std::vector<std::string> &drawn(uint64_t object) {
        return fakeGfx.objects[object].drawn;
    }

    /* Whether everything is as the game made it. */
    void checkIsNormal() const {
        CHECK_EQUAL(drawing.corners, 41.6F);
        CHECK_EQUAL(drawing.player, 0.7F);
        CHECK_EQUAL(drawing.outline, 1);
        CHECK(isNear(drawing.edges[0], 83.27) && isNear(drawing.edges[1], 1046.71));
        CHECK(isNear(drawing.edges[2], 869.1) && isNear(drawing.edges[3], 624.0));
        CHECK_EQUAL(inner.box.width, 604.0F);
        CHECK_EQUAL(inner.box.x, 64.0F);
        CHECK_EQUAL(part.icons, 1.0F);
        CHECK_EQUAL(part.view, 46.25F);
        CHECK_EQUAL(settings.tilt, 65.0F);
        CHECK_EQUAL(fakeGfx.objects[holder].children.size(), 4U);
        CHECK_EQUAL(fakeGfx.objects[holder].children.back(), map);
    }

    Part mask = {};
    Part part = {};
    Part inner = {};
    Drawing drawing = {};
    Settings settings = {.kind = 0x85C4987B, .tilt = 65.0F, .scale = 1.0F};
    uint64_t holder = 0;
    uint64_t map = 0;
    uint64_t maskObject = 0;

  private:
    static std::string nameOf(const Part &part) {
        char text[20];
        (void)std::snprintf(text, sizeof text, "%llx",
                            static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(&part)));
        return text;
    }

    Part holder_ = {};
    Part map_ = {};
    Part middle_ = {};
    const Part *childrenOfMap_[2] = {&mask, &middle_};
    const Part *childrenOfMiddle_[1] = {&part};
    const Part *const *firstOfMap_ = childrenOfMap_;
    const Part *const *firstOfMiddle_ = childrenOfMiddle_;
    const Settings *settings_ = &settings;
    int partClass_ = 0;
    int drawingClass_ = 0;
};

} // namespace

TEST(minimapStaysAsItIs) {
    test::startWithoutHud();
    FakeMinimap minimap;
    minimap.use();
    FakeMovie hud(FakeMovie::hudPath, 10);
    hud.render(settle + 5);
    minimap.checkIsNormal();
    CHECK(minimap.drawn(minimap.maskObject).empty());
    CHECK_EQUAL(fakeGfx.unreleasedTexts, 0);
    CHECK_EQUAL(fakeGfx.movedValues, 0);
    hud.replaceWith(nullptr);
    hud.render(1);
}

TEST(minimapGetsSquareCorners) {
    test::startWithoutHud();
    FakeMinimap minimap;
    minimap.use();
    FakeMovie hud(FakeMovie::hudPath, 10);
    minimapShape = 2;
    hud.render(settle + 5);
    CHECK_EQUAL(minimap.drawing.corners, 2.0F);
    CHECK_EQUAL(minimap.drawing.player, 0.7F);
    CHECK_EQUAL(minimap.drawn(minimap.maskObject).size(), 1U);

    minimapShape = 0;
    hud.render(5);
    minimap.checkIsNormal();
    CHECK_EQUAL(minimap.drawn(minimap.maskObject).size(), 1U);
    hud.replaceWith(nullptr);
    hud.render(1);
}

TEST(minimapBecomesACircle) {
    test::startWithoutHud();
    FakeMinimap minimap;
    minimap.use();
    FakeMovie hud(FakeMovie::hudPath, 10);
    minimapShape = 1;
    hud.render(settle + 5);
    CHECK(isNear(minimap.drawing.corners, 211.35));
    CHECK_EQUAL(minimap.drawing.player, 0.5F);
    CHECK_EQUAL(minimap.drawing.outline, 2);
    CHECK_EQUAL(minimap.settings.tilt, 0.001F);
    CHECK(std::fabs(minimap.part.view - 0.4F) < 0.001F);
    CHECK(minimap.settings.scale < 0.5F);
    CHECK(isNear(minimap.drawing.edges[2] - minimap.drawing.edges[0], 422.7));
    CHECK(isNear(minimap.drawing.edges[1] - minimap.drawing.edges[3], 422.7));
    CHECK(isNear(minimap.inner.box.width, 324.9));
    CHECK_EQUAL(minimap.drawn(minimap.maskObject).back(), "drawEllipse");

    /* The map went into a frame of ours, which makes the circle 480 wide and high on the same corner. */
    const uint64_t frame = fakeGfx.objects[minimap.holder].children.back();
    CHECK_EQUAL(fakeGfx.objects[minimap.holder].children.size(), 4U);
    CHECK_EQUAL(fakeGfx.objects[frame].children.size(), 1U);
    CHECK_EQUAL(fakeGfx.objects[frame].children.front(), minimap.map);
    std::map<std::string, double> &place = fakeGfx.objects[frame].numbers;
    CHECK(std::fabs((place["scaleX"] * 324.9) - 480.0) < 0.1);
    CHECK(std::fabs((place["scaleY"] * 336.0) - 480.0) < 0.1);
    constexpr double bottom = 1768.0 + 336.0 - 1456.0; /* the object that holds the map is 1456 down the screen */
    CHECK(std::fabs(place["x"] + (place["scaleX"] * minimap.inner.box.x) - small.x) < 0.1);
    CHECK(std::fabs(place["y"] + (place["scaleY"] * bottom) - bottom) < 0.1);
    CHECK(isNear(minimap.part.icons, 0.688));

    minimapShape = 0;
    hud.render(5);
    minimap.checkIsNormal();
    CHECK_EQUAL(minimap.drawn(minimap.maskObject).back(), "drawRoundRect");
    CHECK_EQUAL(fakeGfx.unreleasedTexts, 0);
    CHECK_EQUAL(fakeGfx.movedValues, 0);
    hud.replaceWith(nullptr);
    hud.render(1);
}

TEST(circleOfTheLastTimeIsFoundAgain) {
    test::startWithoutHud();
    FakeMinimap minimap;
    minimap.use();
    FakeMovie hud(FakeMovie::hudPath, 10);
    minimapShape = 1;
    hud.render(settle + 5);

    /* As when the menu is started again: it forgets, but the HUD stays. */
    minimapShapeFeature.hudGone();
    minimapShape = 0;
    hud.render(40);
    minimap.checkIsNormal();
    hud.replaceWith(nullptr);
    hud.render(1);
}

TEST(theMinimapIsLetGoForTheNextBuild) {
    test::startWithoutHud();
    FakeMinimap minimap;
    minimap.use();
    FakeMovie hud(FakeMovie::hudPath, 10);
    minimapShape = 1;
    hud.render(settle + 5);
    minimapShape = 0;
    hud.render(5);
    leaveHud();
    hud.render(1);
    CHECK(hasLeftHud());
    minimap.checkIsNormal();
    CHECK_EQUAL(fakeGfx.keptValues, 0);
    hud.replaceWith(nullptr);
    hud.render(1);
}
