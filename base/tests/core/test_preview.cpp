#include "check.hpp"
#include "fake_gfx.hpp"
#include "fake_natives.hpp"
#include "game.hpp"

#include "core/panel.hpp"
#include "core/preview.hpp"

using namespace ol;

namespace {

/* The page has Car A, Car B, an item without a picture, and Car C. */
constexpr uint64_t carA = 0xA1;
constexpr uint64_t carB = 0xB1;

void openPictures() {
    test::start();
    test::openMenu();
    CHECK(test::choose("Pictures"));
}

uint64_t lastDrawn() {
    return fake::drawTextureCalls.empty() ? 0 : fake::drawTextureCalls.back().args[1].u;
}

Box pictureBox() {
    return Card(config.theme, Panel(config.theme, 5)).picture;
}

/* A frame in which the game emptied the list after the tick. */
const fake::DrawList &frameWithoutTick() {
    fake::drawList().count = 0;
    test::game.hud->render(1);
    return fake::drawList();
}

} // namespace

TEST(cardNamesTheItemAndItsPage) {
    openPictures();
    CHECK(isPreviewVisible());
    const size_t onItsRow = fakeGfx.text.find(">Car A<");
    CHECK(onItsRow != std::string::npos);
    CHECK(fakeGfx.text.find(">Car A<", onItsRow + 1) != std::string::npos); /* on the card */
}

TEST(drawsAPictureOnceItIsLoaded) {
    openPictures();
    CHECK(fake::drawTextureCalls.empty());

    fake::loadedTextures.insert(carA);
    test::frame();
    CHECK_EQUAL(fake::drawTextureCalls.size(), 1);
    const std::vector<NativeSlot> &args = fake::drawTextureCalls.at(0).args;
    CHECK_EQUAL(args.size(), 15);
    CHECK_EQUAL(args[0].u, carA);
    CHECK_EQUAL(args[1].u, carA);
    const Box box = pictureBox();
    CHECK_EQUAL(args[3].f, (box.y + (box.height / 2.0F)) / stageHeight);
    CHECK_EQUAL(args[4].f, box.width / stageWidth);
}

TEST(aSquarePictureKeepsItsShape) {
    openPictures();
    test::select("Car B");
    fake::loadedTextures.insert(carB);
    test::frame();
    const std::vector<NativeSlot> &args = fake::drawTextureCalls.back().args;
    CHECK_EQUAL(args[4].f * stageWidth, args[5].f * stageHeight);
    const Box box = pictureBox();
    CHECK_EQUAL(args[2].f, (box.x + (box.width / 2.0F)) / stageWidth);
}

TEST(keepsTheOldPictureUntilTheNextIsReady) {
    openPictures();
    fake::loadedTextures.insert(carA);
    test::frame();
    test::select("Car B");
    test::frames(20);
    CHECK_EQUAL(lastDrawn(), carA);
    fake::loadedTextures.insert(carB);
    test::frame();
    CHECK_EQUAL(lastDrawn(), carB);
}

TEST(putsBackAPictureThatTheGameDropped) {
    openPictures();
    CHECK_EQUAL(frameWithoutTick().count, 0); /* nothing is loaded yet */
    fake::loadedTextures.insert(carA);
    test::frame();
    CHECK_EQUAL(fake::drawList().count, 1); /* not twice */
    CHECK_EQUAL(frameWithoutTick().count, 1);
    CHECK_EQUAL(frameWithoutTick().drawings[0][0], carA);

    test::press(test::openCombo);
    CHECK_EQUAL(frameWithoutTick().count, 0);
}

TEST(leavesAFullDrawListAlone) {
    openPictures();
    fake::loadedTextures.insert(carA);
    test::frame();
    fake::DrawList &list = fake::drawList();
    list.drawings[0][0] = 1;
    list.count = fake::DrawList::capacity;
    test::game.hud->render(1);
    CHECK_EQUAL(list.count, fake::DrawList::capacity);
}

TEST(anItemWithoutAPictureHasNoCard) {
    openPictures();
    test::select("Car B");
    fake::loadedTextures.insert(carB);
    test::frame();
    test::select("No car");
    CHECK(!isPreviewVisible());
    const size_t drawn = fake::drawTextureCalls.size();
    test::frames(5);
    CHECK_EQUAL(fake::drawTextureCalls.size(), drawn);
}

TEST(releasesEveryTextureItRequested) {
    openPictures();
    CHECK_EQUAL(fake::textureRequests, 2); /* the selected one and its neighbour */
    test::select("Car C");
    CHECK_EQUAL(fake::textureRequests, 3);
    CHECK(fake::textureReleases < 3);

    test::press(test::openCombo);
    CHECK(!isPreviewVisible());
    test::frames(10);
    CHECK_EQUAL(fake::textureReleases, fake::textureRequests);
}

TEST(noPicturesInAnUnknownGameVersion) {
    test::start();
    test::remove(addresses::textureRelease);
    test::openMenu();
    CHECK(test::choose("Pictures"));
    CHECK(!isPreviewVisible());
    CHECK_EQUAL(fake::textureRequests, 0);
}

TEST(picturesCanBeSwitchedOff) {
    openPictures();
    config.theme.showsPictures = false;
    test::frame();
    CHECK(!isPreviewVisible());
}
