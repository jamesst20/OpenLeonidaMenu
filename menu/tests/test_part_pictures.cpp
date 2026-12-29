#include "check.hpp"
#include "fake_car.hpp"
#include "fake_pictures.hpp"
#include "rows.hpp"

#include "core/api_box.hpp"
#include "core/preview.hpp"
#include "core/shared.hpp"
#include "ol/text.hpp"

#include <string>

/* The pictures beside the parts of a car. */

using namespace ol;

namespace {

enum Item : uint32_t { FiveSpoke = 1, Mesh, Plain };
enum Part : uint32_t { FirstRim = 10, SecondRim = 20, LastRim = 30, Wing = 40 };

constexpr uint64_t fiveSpokePicture = 0xF1;
constexpr uint64_t meshPicture = 0xF2;

class Shop {
  public:
    Shop() {
        pictures.add(FiveSpoke, {{.texture = fiveSpokePicture}});
        pictures.add(Mesh, {{.texture = meshPicture}});
        FakeCar::use({{.id = FirstRim, .slot = PartSlot::Rims, .item = FiveSpoke},
                      {.id = SecondRim, .slot = PartSlot::Rims, .item = Mesh},
                      {.id = LastRim, .slot = PartSlot::Rims, .item = Plain},
                      {.id = Wing, .slot = PartSlot::Spoiler, .item = Plain}},
                     {FirstRim, SecondRim, LastRim, Wing});
        test::putRest(needs<Vehicle::partNeeds>);
        test::openMenu();
        rows::choose("Vehicles");
        rows::choose("Parts");
    }

    test::FakePictures pictures;
};

uint64_t shownPicture() {
    fake::drawTextureCalls.clear();
    test::frame();
    return fake::drawTextureCalls.empty() ? 0 : fake::drawTextureCalls.back().args[1].u;
}

} // namespace

TEST(rimsShowTheirPicture) {
    test::start();
    const Shop shop;
    fake::loadedTextures = {fiveSpokePicture, meshPicture};
    rows::choose("Wheels");
    rows::choose("Rims (3)");
    rows::select("Rims 1");
    CHECK_EQUAL(shownPicture(), fiveSpokePicture);
    rows::select("Rims 2");
    CHECK_EQUAL(shownPicture(), meshPicture);
    CHECK_EQUAL(FakeCar::wornParts(), 4U); /* looking changes nothing */
    rows::select("Rims 3");
    CHECK(!isPreviewVisible());
    CHECK_EQUAL(shownPicture(), 0U);
}

TEST(partsWithoutAPictureShowNone) {
    test::start();
    const Shop shop;
    rows::choose("Bodywork");
    rows::choose("Spoiler (1)");
    CHECK(!isPreviewVisible()); /* None */
    rows::select("Spoiler 1");
    CHECK(!isPreviewVisible());
}

TEST(otherAppsGetThePictureOfARim) {
    test::start();
    const Shop shop;
    ApiBox &box = test::game.host.shared->api;
    box.request = {.number = 1, .call = ApiBox::Call::Page};
    copyText(box.request.path, "vehicles/customize/parts/wheels/rims");
    box.asked = 1;
    test::frame();
    const std::string answer(box.answer, box.length);
    CHECK_EQUAL(box.status, 200U);
    CHECK(answer.find(R"("label":"Rims 1","picture":"0xf1")") != std::string::npos);
    CHECK(answer.find(R"("label":"Rims 2","picture":"0xf2")") != std::string::npos);
    CHECK(answer.find(R"("label":"Rims 3","picture")") == std::string::npos);
}
