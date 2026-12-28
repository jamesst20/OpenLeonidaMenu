#include "check.hpp"
#include "fake_shapes.hpp"
#include "fake_wardrobe.hpp"

#include "settings/settings.hpp"

#include <string>

/* The Face Editor. */

using namespace ol;
using test::FakeWardrobe;

namespace {

constexpr uint32_t bigHead = 0x9c978205;
constexpr uint32_t smallHead = 0xaf56d3b2;
constexpr uint32_t leftEar = 0x64ca147f;
constexpr uint32_t leftEarOut = 0xd3eecd24;
constexpr uint32_t leftEarFlat = 0x82d6a3b7;
constexpr uint32_t rightEarFlat = 0xc57dc93e;

constexpr auto skin = ClothesSlot{textKeyOf("skintone")};
constexpr uint32_t ownTone = 0x55a08b23;
constexpr uint32_t darkerTone = 0x14e0819e; /* the next one */

const std::vector<FakeShapes::Shape> usual = {
    {bigHead, 0.0F}, {smallHead, 0.03F}, {leftEar, 0.0F}, {leftEarOut, 0.0F}, {leftEarFlat, 0.0F}, {rightEarFlat, 0.0F},
};

class Mirror {
  public:
    explicit Mirror(const char *settings = nullptr, const std::vector<FakeShapes::Shape> &shape = usual) {
        test::start(settings);
        shapes.make(FakeShapes::jason, shape);
        wardrobe.add(ownTone, skin);
        wardrobe.add(darkerTone, skin);
        wardrobe.wear({ownTone});
        test::openMenu();
        test::choose("Self Menu");
        test::choose("Player Model Menu");
        test::choose("Wardrobe Menu");
        CHECK(test::choose("Face Editor"));
    }

    FakeShapes shapes;
    FakeWardrobe wardrobe;
};

void slide(const char *row, uint32_t button, int32_t times) {
    CHECK(test::select(row));
    for (int32_t i = 0; i < times; i++) {
        test::press(button);
    }
}

} // namespace

TEST(changesTheSizeOfTheHead) {
    Mirror mirror;
    CHECK_EQUAL(mirror.shapes.writes, 0);
    slide("Head size", buttons::padRight, 4);
    CHECK_EQUAL(mirror.shapes[bigHead], 0.2F);
    CHECK_EQUAL(mirror.shapes[smallHead], 0.03F);
    slide("Head size", buttons::padLeft, 14);
    CHECK_EQUAL(mirror.shapes[bigHead], 0.0F);
    CHECK_EQUAL(mirror.shapes[smallHead], 0.5F);
    CHECK(test::choose("Reset face"));
    test::frame();
    CHECK_EQUAL(mirror.shapes[smallHead], 0.03F);
    const int32_t writes = mirror.shapes.writes;
    test::frames(10);
    CHECK_EQUAL(mirror.shapes.writes, writes);
}

TEST(keepsTheFaceWhenThePlayerIsMadeAgain) {
    Mirror mirror;
    CHECK(test::choose("Pinned ears"));
    test::frame();
    CHECK_EQUAL(mirror.shapes[leftEarFlat], 1.0F);
    mirror.shapes.make(FakeShapes::jason, {{leftEarFlat, 0.5F}, {bigHead, 0.0F}}); /* under a hat */
    test::frame();
    CHECK_EQUAL(mirror.shapes[leftEarFlat], 1.0F);
    CHECK(test::choose("Reset face"));
    test::frame();
    CHECK_EQUAL(mirror.shapes[leftEarFlat], 0.5F);
}

TEST(givesEachCharacterTheirOwnFaceBack) {
    Mirror mirror;
    slide("Head size", buttons::padLeft, 10);
    mirror.shapes.make(FakeShapes::lucia, {{smallHead, 0.1F}});
    test::frame();
    CHECK_EQUAL(mirror.shapes[smallHead], 0.5F);
    CHECK(test::choose("Reset face"));
    test::frame();
    CHECK_EQUAL(mirror.shapes[smallHead], 0.1F);
    mirror.shapes.make(FakeShapes::jason, {{smallHead, 0.5F}}); /* still as the menu left it */
    test::frame();
    CHECK_EQUAL(mirror.shapes[smallHead], 0.03F);
}

TEST(leavesOtherFacesAlone) {
    Mirror mirror;
    mirror.shapes.make(0x1234, usual);
    CHECK(test::choose("Elephant"));
    test::frame();
    mirror.shapes.make(FakeShapes::jason, usual);
    mirror.shapes.remove();
    test::frame();
    CHECK_EQUAL(mirror.shapes.writes, 0);
    CHECK(test::choose("Reset face"));
}

TEST(aSavedFaceDoesNotGrowWhenTheMenuStartsAgain) {
    {
        const Mirror mirror;
        CHECK(test::choose("Big head"));
        test::press(test::openCombo);
    }
    CHECK(test::game.saved.find("face_head_size=100\n") != std::string::npos);
    const std::string saved = test::game.saved;
    Mirror mirror(saved.c_str(), {{bigHead, 1.0F}, {smallHead, 0.03F}});
    test::frame();
    CHECK_EQUAL(mirror.shapes[bigHead], 1.0F);
    CHECK(test::choose("Reset face"));
    test::frame();
    CHECK_EQUAL(mirror.shapes[bigHead], 0.0F);
}

TEST(randomFacesStayInRange) {
    Mirror mirror;
    for (int32_t i = 0; i < 20; i++) {
        CHECK(test::choose("Random face"));
        test::frame();
        for (const FakeShapes::Shape &shape : usual) {
            CHECK(mirror.shapes[shape.name] >= 0.0F && mirror.shapes[shape.name] <= 1.0F);
        }
        CHECK(mirror.shapes[bigHead] == 0.0F || mirror.shapes[smallHead] == 0.03F);
    }
    CHECK(test::choose("Reset face"));
}

TEST(changesTheSkinToneAndBack) {
    const Mirror mirror;
    slide("Skin tone", buttons::padRight, 1);
    test::frames(3);
    CHECK(mirror.wardrobe.worn() == std::vector<uint32_t>({darkerTone}));
    CHECK(test::choose("Own skin tone"));
    test::frames(3);
    CHECK(mirror.wardrobe.worn() == std::vector<uint32_t>({ownTone}));
}

TEST(takesTheNearestToneTheGameHas) {
    const Mirror mirror;
    slide("Skin tone", buttons::padRight, 5);
    test::frames(2);
    CHECK(mirror.wardrobe.worn() == std::vector<uint32_t>({darkerTone}));
}

TEST(keepsTheSkinOfPeopleWithoutTones) {
    Mirror mirror;
    mirror.wardrobe.wear({});
    slide("Skin tone", buttons::padRight, 1);
    test::frames(3);
    CHECK(mirror.wardrobe.worn().empty());
    CHECK_EQUAL(test::game.help, "The skin tone cannot be changed now.");
}

/* A face that nobody remembers making: the values of a console where one ear of Jason was large. */
TEST(disablingAllModsGivesTheOwnFaceBack) {
    constexpr uint32_t rightEar = 0x5e6e92d3;
    constexpr uint32_t rightEarOut = 0xe9dd4978;
    const std::vector<FakeShapes::Shape> own = {
        {bigHead, 0.0F},    {smallHead, 0.03F},  {leftEar, 0.0F},     {rightEar, 0.0F},
        {leftEarOut, 0.0F}, {leftEarFlat, 0.0F}, {rightEarOut, 0.0F}, {rightEarFlat, 0.0F},
    };
    Mirror mirror("face_head_size=-5\nface_left_ear_size=0\nface_right_ear_size=100\nface_left_ear_angle=50\n"
                  "face_right_ear_angle=10\n",
                  own);
    test::frame();
    CHECK_EQUAL(mirror.shapes[rightEar], 1.0F);
    CHECK_EQUAL(mirror.shapes[leftEarOut], 0.5F);

    switchAllOff();
    test::frame();
    for (const FakeShapes::Shape &shape : own) {
        CHECK_EQUAL(mirror.shapes[shape.name], shape.value);
    }
    CHECK(mirror.wardrobe.worn() == std::vector<uint32_t>({ownTone})); /* the skin tone is no slider of the face */
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("face_right_ear_size=0\n") != std::string::npos);
    CHECK(saved.find("face_left_ear_angle=0\n") != std::string::npos);
    CHECK(saved.find("face_head_size=0\n") != std::string::npos);

    undoAllOff();
    test::frame();
    CHECK_EQUAL(mirror.shapes[rightEar], 1.0F);
    CHECK_EQUAL(mirror.shapes[leftEarOut], 0.5F);
    CHECK_EQUAL(mirror.shapes[smallHead], 0.05F);
}

TEST(aFaceIsNotListedAmongTheActiveMods) {
    test::start("face_right_ear_size=100\n");
    FakeShapes shapes;
    shapes.make(FakeShapes::jason, usual);
    test::openMenu();
    CHECK(test::choose("Settings Menu"));
    CHECK(test::choose("Active mods"));
    CHECK(!test::shows(">Right ear size<"));
    test::press(test::openCombo);
}
