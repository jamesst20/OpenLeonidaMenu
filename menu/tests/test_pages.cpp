#include "check.hpp"
#include "fake_entities.hpp"
#include "game.hpp"
#include "recorded.hpp"
#include "core/search.hpp"
#include "teleport/place_list.hpp"
#include "teleport/scan_list.hpp"
#include "teleport/teleport.hpp"
#include "people/model_list.hpp"

#include "ol/ol.hpp"

#include <cmath>
#include <cstring>
#include <set>
#include <string>

using namespace ol;

namespace {

using Invincible = test::Recorded<natives::entityInvincible>;
using Velocity = test::Recorded<natives::entitySetVelocity>;
using Move = test::Recorded<natives::entityMove>;
using Freeze = test::Recorded<natives::entityFreeze>;
using Health = test::Recorded<natives::entityHealth>;
using Height = test::Recorded<natives::entityHeight>;
using InVehicle = test::Recorded<natives::pedVehicle>;
using Stars = test::Recorded<natives::wantedLevel>;
using SetStars = test::Recorded<natives::wantedSet>;
using Ammo = test::Recorded<menu::natives::pedInfiniteAmmo>;
using Fuel = test::Recorded<natives::vehicleSetFuel>;
using SetWeather = test::Recorded<natives::weatherSet>;

uint64_t bitsOf(float number) {
    return __builtin_bit_cast(uint32_t, number);
}

/* Settings are read by start(), so natives are put in place after it. */
void startWith(const char *settings) {
    test::start(settings);
    Invincible::use();
    Velocity::use();
    Move::use();
    Freeze::use();
    Health::use();
    Health::result = 200;
    Height::use();
    Height::result = bitsOf(1.0F);
    InVehicle::use();
}

} // namespace

TEST(everyPageOpensInBothKindsOfGame) {
    /* Without any of the extra natives, as when the search fails, and then with all. */
    for (const bool isComplete : {false, true}) {
        for (const char *page : {"Player", "Fitness and relationship", "Weapons", "Vehicles", "Teleport", "Money", "People", "World", "Chaos",
                                 "Quick wheel", "Misc Menu", "Settings Menu", "About"}) {
            test::start();
            test::putRest(needs<menu::natives::pedInfiniteAmmo, menu::natives::vehicleTracker>);
            if (!isComplete) {
                test::remove(menu::natives::pedInfiniteAmmo);
                test::remove(menu::natives::vehicleTracker);
            }
            test::openMenu();
            CHECK(test::choose(page));
            CHECK(!test::shows(">Main Menu<"));
            for (int32_t i = 0; i < 45; i++) {
                test::press(buttons::padDown);
            }
        }
    }
}

TEST(godModeStaysOnAndGoesOff) {
    startWith("player_god=1\n");
    test::frames(40);
    CHECK(Invincible::count >= 2); /* again and again, as the game forgets it */
    CHECK_EQUAL(Invincible::args[2].i, 1);
    test::openMenu();
    CHECK(test::choose("Turn everything off"));
    test::frames(2);
    CHECK_EQUAL(Invincible::args[2].i, 0);
}

TEST(superJumpLandsSafely) {
    startWith("player_super_jump=1\n");
    test::frames(40);
    CHECK_EQUAL(Invincible::count, 0);
    test::frame(buttons::square);
    CHECK_EQUAL(Velocity::count, 1);
    CHECK(Velocity::argument<Vec3>(2).z > 10.0F);
    CHECK_EQUAL(Invincible::args[2].i, 1);
    Height::result = bitsOf(12.0F);
    test::frames(100);
    test::frame(buttons::square); /* not again in the air */
    CHECK_EQUAL(Velocity::count, 1);
    CHECK_EQUAL(Invincible::args[2].i, 1);
    Height::result = bitsOf(1.0F);
    test::frames(5);
    CHECK_EQUAL(Invincible::args[2].i, 1);
    test::frames(40);
    CHECK_EQUAL(Invincible::args[2].i, 0);
}

TEST(neverWantedClearsTheStars) {
    startWith("player_never_wanted=1\n");
    Stars::use();
    SetStars::use();
    test::frames(12);
    CHECK_EQUAL(SetStars::count, 0);
    Stars::result = 3;
    test::frames(12);
    CHECK(SetStars::count > 0);
    CHECK_EQUAL(SetStars::args[2].i, 0);
}

TEST(ammoIsLeftAloneUntilItIsOn) {
    startWith("");
    Ammo::use();
    test::frames(40);
    CHECK_EQUAL(Ammo::count, 0);
    startWith("weapon_ammo=1\n");
    Ammo::use();
    test::frames(20);
    CHECK(Ammo::count > 0);
    CHECK_EQUAL(Ammo::args[2].i, 1);
}

TEST(nothingIsDoneToAVehicleOnFoot) {
    startWith("vehicle_fuel=1\nvehicle_unbreakable=1\nvehicle_boosts=1\nvehicle_jumps=1\nvehicle_repairs=1\n");
    Fuel::use();
    test::frames(100);
    test::frame(buttons::l3 | buttons::r3);
    CHECK_EQUAL(Fuel::count, 0);
    CHECK_EQUAL(Velocity::count, 0);
    CHECK_EQUAL(Invincible::count, 0);
}

TEST(weatherIsSetWithCross) {
    startWith("world_weather=8\n");
    test::putRest(needs<World::weatherNeeds>);
    SetWeather::use();
    test::openMenu();
    CHECK(test::choose("World"));
    CHECK(test::choose("Weather"));
    CHECK_EQUAL(SetWeather::count, 1);
    CHECK_EQUAL(static_cast<uint32_t>(SetWeather::args[0].u), static_cast<uint32_t>(ol::Weather::Shower));
}

TEST(flyingFreezesAndLetsGo) {
    startWith("");
    test::putRest(needs<natives::entityMove, natives::entityFreeze, addresses::cameraForward>);
    Move::use();
    Freeze::use();
    test::openMenu();
    CHECK(test::choose("Player"));
    CHECK(test::choose("Fly through walls"));
    test::frames(20);
    CHECK(Freeze::count > 0);
    CHECK_EQUAL(Freeze::args[2].i, 1);
    CHECK(Move::count > 10);
    const Vec3 place = Move::argument<Vec3>(2); /* no stick is held, so it stays */
    CHECK(place.distance({.x = 1.5F, .y = -2.25F, .z = 30.0F}) < 0.01F);
    CHECK(test::choose("Fly through walls"));
    test::frames(2);
    CHECK_EQUAL(Freeze::args[2].i, 0);
}

TEST(bookmarksAreKept) {
    startWith("");
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::shows(">Empty<") || test::select("Saved"));
    CHECK(test::choose("Save where I am"));
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("teleport_bookmarks=") != std::string::npos);

    test::start(saved.c_str());
    Move::use();
    test::putRest(needs<Player::teleportNeeds>);
    Move::use();
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::choose("Go there"));
    test::frames(400);
    CHECK(Move::count >= 1);
    CHECK(Move::argument<Vec3>(2).distance({.x = 1.5F, .y = -2.25F, .z = 30.0F}) < 0.01F);
}

TEST(placesAreInTheWorld) {
    int32_t total = 0;
    std::set<uint64_t> places;
    for (const PlaceSection &section : placeSections) {
        CHECK(section.groups.size() > 0 && section.groups.size() <= Catalog::mostGroups);
        for (const CatalogGroup &group : section.groups) {
            CHECK(group.entries.size() > 0 && group.entries.size() <= Catalog::mostEntries);
            for (const CatalogEntry &entry : group.entries) {
                const Vec3 spot = spotOf(entry);
                CHECK(entry.name[0] != '\0');
                CHECK(std::fabs(spot.x) < 12000.0F && std::fabs(spot.y) < 12000.0F && spot.z < 1000.0F);
                places.insert(entry.id);
                total++;
            }
        }
    }
    CHECK_EQUAL(total, 1550 + 566 + 68 + 7206 + 2);
    CHECK_EQUAL(static_cast<int32_t>(places.size()), total);
}

TEST(everyPlaceListOpensAndTeleports) {
    startWith("");
    Move::use();
    test::putRest(needs<Player::teleportNeeds>);
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            test::start("");
            test::putRest(needs<Player::teleportNeeds>);
            Move::use();
            test::openMenu();
            CHECK(test::choose("Teleport"));
            CHECK(test::choose("Places and collectibles"));
            CHECK(test::choose(section.name));
            const std::string label = std::string(group.name) + " (" + std::to_string(group.entries.size()) + ")";
            CHECK(test::choose(label.c_str()));
            CHECK(test::choose(group.entries[0].name));
            test::frames(3);
            const Vec3 spot = spotOf(group.entries[0]);
            if (spot.z < -1000.0F) { /* waits for the ground, and goes back as this world has none */
                CHECK_EQUAL(Move::count, 1);
                const Vec3 loaded = Move::argument<Vec3>(2);
                CHECK(loaded.z > -100.0F && loaded.z < 400.0F); /* the world only loads near its surface */
                CHECK((loaded - spot).horizontalLength() < 8.1F); /* a thing to look at is not stood on */
                test::frames(700);
                CHECK_EQUAL(Move::count, 5);
                continue;
            }
            CHECK(Move::count > 0);
            const Vec3 sent = Move::argument<Vec3>(2);
            CHECK(std::fabs(sent.x - spot.x) < 0.1F && std::fabs(sent.y - spot.y) < 0.1F);
        }
    }
}

/* A tower at the first landmark, and a street around it. */
TEST(landmarksAreSeenFromTheStreet) {
    static Vec3 middle;
    const CatalogEntry &landmark = placeSections[0].groups[0].entries[0];
    middle = spotOf(landmark);
    for (const bool isOnTop : {false, true}) {
        startWith(isOnTop ? "teleport_arrival=2\n" : "");
        test::putRest(needs<Player::teleportNeeds>);
        Move::use();
        test::put(
            natives::surfaceHeight, +[](NativeContext *context) {
                Vec3 from;
                std::memcpy(&from, context->args, sizeof from);
                const float height = (from - middle).horizontalLength() < 25.0F ? 40.0F : 4.0F;
                std::memcpy(context->args[3].p, &height, sizeof height);
                context->result[0].u = 1;
            });
        test::openMenu();
        CHECK(test::choose("Teleport"));
        CHECK(test::choose("Places and collectibles"));
        CHECK(test::choose(placeSections[0].name));
        const std::string label = "Landmarks (" + std::to_string(placeSections[0].groups[0].entries.size()) + ")";
        CHECK(test::choose(label.c_str()));
        CHECK(test::choose(landmark.name));
        test::frames(200);
        CHECK(!Player::isTeleporting());
        const Vec3 landed = Move::argument<Vec3>(2);
        CHECK_EQUAL(landed.z, isOnTop ? 41.0F : 5.0F);
        CHECK((landed - middle).horizontalLength() < (isOnTop ? 0.1F : 60.0F));
    }
}

TEST(scansComeOneAfterTheOther) {
    CHECK_EQUAL(scanLists.size(), 3);
    CHECK_EQUAL(scanLists[0].size() + scanLists[1].size() + scanLists[2].size(), 105);
    startWith("teleport_scan_kind=1\n");
    test::putRest(needs<Player::teleportNeeds>);
    Move::use();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 4.0F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::openMenu();
    CHECK(test::choose("Teleport"));
    for (int32_t i = 0; i < 2; i++) {
        const ScanTarget &target = scanLists[1][i];
        CHECK(test::choose("Next one"));
        test::frames(100);
        const Vec3 way = Move::argument<Vec3>(2) - Vec3{.x = target.x, .y = target.y};
        CHECK(way.horizontalLength() > 5.0F && way.horizontalLength() < 10.0F); /* not on it */
        test::frames(130);
        CHECK(test::game.help.find(target.name) != std::string::npos);
        CHECK(test::game.help.find(target.what) != std::string::npos);
    }
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("teleport_scans=") != std::string::npos);
    test::start(saved.c_str());
    test::putRest(needs<Player::teleportNeeds>);
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::select("Now"));
    CHECK(test::shows(scanLists[1][1].name));
}

TEST(anyListGoesOnFromTheLastPlace) {
    const CatalogGroup *chosen = nullptr;
    const PlaceSection *section = nullptr;
    int32_t lists = 0;
    for (const PlaceSection &one : placeSections) {
        for (const CatalogGroup &group : one.groups) {
            lists++;
            if (chosen == nullptr && spotOf(group.entries[group.entries.size() - 1]).z > -1000.0F &&
                group.entries.size() > 3 && spotOf(group.entries[1]).z > -1000.0F && lists > 5) {
                chosen = &group;
                section = &one;
            }
        }
    }
    CHECK(lists <= 200); /* what the menu has room for */
    CHECK(chosen != nullptr);
    startWith("");
    test::putRest(needs<Player::teleportNeeds>);
    Move::use();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 4.0F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::choose("Next place")); /* nothing to go on from */
    CHECK_EQUAL(Move::count, 0);
    CHECK(test::choose("Places and collectibles"));
    CHECK(test::choose(section->name));
    CHECK(test::choose((std::string(chosen->name) + " (" + std::to_string(chosen->entries.size()) + ")").c_str()));
    CHECK(test::choose(chosen->entries[0].name));
    test::frames(300);
    CHECK(!Player::isTeleporting());
    test::press(test::openCombo);
    const std::string saved = test::game.saved;
    CHECK(saved.find("teleport_list_places=") != std::string::npos);

    test::start(saved.c_str());
    test::putRest(needs<Player::teleportNeeds>);
    Move::use();
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::select("Reached"));
    CHECK(test::shows(chosen->name));
    CHECK(test::choose("Next place"));
    test::frames(3);
    const Vec3 spot = spotOf(chosen->entries[1]);
    CHECK((Move::argument<Vec3>(2) - spot).horizontalLength() < 0.1F);
    CHECK(test::select("Reached"));
    CHECK(test::shows(("2 of " + std::to_string(chosen->entries.size())).c_str()) ||
          test::shows(("2 of " + std::to_string(chosen->entries.size()) + ": " + chosen->entries[1].name).c_str()));
}

TEST(aListCollectsItself) {
    static Vec3 player;
    static int32_t arrivals;
    for (const bool isStopped : {false, true}) {
        startWith("teleport_pick_up_button=1\n");
        test::putRest(needs<Player::teleportNeeds>);
        player = {};
        arrivals = 0;
        test::put(
            natives::entityMove, +[](NativeContext *context) {
                Vec3 to;
                std::memcpy(&to, &context->args[2], sizeof to);
                arrivals += (to - player).horizontalLength() > 20.0F ? 1 : 0;
                player = to;
            });
        test::put(
            natives::entityPosition, +[](NativeContext *context) { std::memcpy(context->result, &player, sizeof player); });
        test::put(
            natives::surfaceHeight, +[](NativeContext *context) {
                constexpr float height = 4.0F;
                std::memcpy(context->args[3].p, &height, sizeof height);
                context->result[0].u = 1;
            });
        test::openMenu();
        CHECK(test::choose("Teleport"));
        CHECK(test::choose("Places and collectibles"));
        CHECK(test::choose("Collecting"));
        const CatalogGroup *flamingos = nullptr;
        for (const CatalogGroup &group : placeSections[0].groups) {
            flamingos = std::string(group.name) == "Cocaine Flamingos" ? &group : flamingos;
        }
        CHECK(flamingos != nullptr);
        CHECK(test::choose((std::string(flamingos->name) + " (" + std::to_string(flamingos->entries.size()) + ")").c_str()));
        CHECK(test::choose(flamingos->entries[0].name));
        test::frames(300);
        CHECK(!Player::isTeleporting());
        for (int32_t i = 0; i < 3; i++) {
            test::press(buttons::circle);
        }
        CHECK(test::choose("Start or stop collecting"));
        test::frames(100);
        const int32_t before = arrivals;
        CHECK_EQUAL(test::frame() & buttons::triangle, 0U); /* waits for the menu */
        test::press(test::openCombo);
        int32_t presses = 0;
        bool wasPressed = false;
        for (int32_t i = 0; i < 3000; i++) {
            const bool isPressed = (test::frame() & buttons::triangle) != 0;
            presses += isPressed && !wasPressed ? 1 : 0;
            wasPressed = isPressed;
            if (isStopped && presses == 1 && !isPressed) {
                test::press(buttons::cross);
                break;
            }
        }
        if (isStopped) {
            CHECK(test::game.help.find("Stopped.") != std::string::npos);
            test::frames(500);
            CHECK_EQUAL(arrivals - before, 1);
            continue;
        }
        CHECK_EQUAL(arrivals - before, 3);
        CHECK_EQUAL(presses, 9);
        CHECK(test::game.help.find("Went to 3, could not reach 0") != std::string::npos);
        const Vec3 last = spotOf(flamingos->entries[3]);
        CHECK((player - last).horizontalLength() < 1.6F);
    }
}

TEST(aTriedSpotIsUsedAndFacesTheThing) {
    using Heading = test::Recorded<natives::entitySetHeading>;
    startWith("");
    test::putRest(needs<Player::teleportNeeds>);
    Move::use();
    Heading::use();
    test::put(
        natives::surfaceHeight, +[](NativeContext *context) {
            constexpr float height = 9.4F;
            std::memcpy(context->args[3].p, &height, sizeof height);
            context->result[0].u = 1;
        });
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::choose("Places and collectibles"));
    CHECK(test::choose(placeSections[0].name));
    const std::string label = "Curiosities (" + std::to_string(placeSections[0].groups[1].entries.size()) + ")";
    CHECK(test::choose(label.c_str()));
    CHECK(test::choose("Halloween House"));
    test::frames(40);
    CHECK(Move::argument<Vec3>(2).distance({.x = -6658.11F, .y = 56.94F, .z = 10.47F}) < 0.01F);
    CHECK_EQUAL(Heading::count, 1);
}

TEST(aDescribedFloorIsKept) {
    int32_t roofs = 0;
    int32_t floors = 0;
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            for (const CatalogEntry &entry : group.entries) {
                const PlaceFloor floor = floorOf(entry);
                CHECK(floor <= PlaceFloor::Below);
                CHECK(floor == PlaceFloor::Street || spotOf(entry).z < -1000.0F);
                roofs += floor == PlaceFloor::Roof ? 1 : 0;
                floors += floor != PlaceFloor::Street && floor != PlaceFloor::Roof ? 1 : 0;
            }
        }
    }
    CHECK_EQUAL(roofs, 25);
    CHECK_EQUAL(floors, 28);
}

TEST(teleportsToTheWaypoint) {
    using IsSet = test::Recorded<menu::natives::waypointIsSet>;
    using Mark = test::Recorded<menu::natives::waypointPlace>;
    startWith("");
    test::putRest(needs<Player::teleportNeeds>);
    Move::use();
    IsSet::use();
    Mark::use();
    test::openMenu();
    CHECK(test::choose("Teleport"));
    CHECK(test::choose("To the waypoint"));
    test::frames(3);
    CHECK_EQUAL(IsSet::count, 1);
    CHECK_EQUAL(Mark::count, 0); /* not asked for when there is none */
    CHECK_EQUAL(Move::count, 0);

    IsSet::result = 1;
    test::frames(3);
    CHECK(test::choose("To the waypoint")); /* the game says 0, 0 */
    Mark::result = bitsOf(-1234.0F) | (0x7fc00000ULL << 32); /* not a number */
    CHECK(test::choose("To the waypoint"));
    test::frames(3);
    CHECK_EQUAL(Move::count, 0);

    Mark::result = bitsOf(-1234.0F) | (bitsOf(567.0F) << 32);
    CHECK(test::choose("To the waypoint"));
    test::frames(3);
    CHECK_EQUAL(Move::count, 1);
    const Vec3 sent = Move::argument<Vec3>(2);
    CHECK(std::fabs(sent.x + 1234.0F) < 0.1F && std::fabs(sent.y - 567.0F) < 0.1F);
    CHECK(sent.z > -100.0F && sent.z < 400.0F);
}

TEST(doorsOpenWithoutKnowingWhichThereAre) {
    using Door = test::Recorded<menu::natives::vehicleOpenDoor>;
    using LastVehicle = test::Recorded<natives::lastVehicle>;
    startWith("");
    using Cars = test::FakeEntities<1>;
    Cars::use(EntityKind::Vehicle);
    Cars::set(0, 0x100, 1);
    LastVehicle::use();
    LastVehicle::result = Cars::firstHandle;
    Door::use();
    test::openMenu();
    CHECK(test::choose("Vehicles"));
    CHECK(test::choose("Open all doors"));
    test::frames(2);
    CHECK_EQUAL(Door::count, 6);
    CHECK_EQUAL(Door::args[2].i, 5);
    CHECK_EQUAL(Door::args[0].u, Cars::firstHandle);
}

TEST(placesAreFoundFromTheTop) {
    test::start("");
    const auto finds = [](const char *text, const char *label) {
        for (const Item &item : search(teleportPage, text).items) {
            if (std::string(item.label()) == label) {
                return true;
            }
        }
        return false;
    };
    CHECK(finds("watson safehouse", "Watson Bay Safehouse"));
    CHECK(finds("ship crate vice", "Nothing found"));
    CHECK(finds("crate vice city 163", "Yellow loot crate: Vice City #163"));
    CHECK(finds("jump thundergolf", "Stunt Jump Thundergolf"));
    CHECK(finds("fountain youth", "Pet Pep Veterinary (fountain of youth hatch, 63 m)"));
    CHECK(finds("raceway refreshments", "Gellhorn International Raceway Refreshments"));
}

TEST(modelsHaveTheirOwnHash) {
    std::set<uint64_t> models;
    int32_t total = 0;
    CHECK(modelGroups.size() <= Catalog::mostGroups);
    for (const CatalogGroup &group : modelGroups) {
        CHECK(group.entries.size() > 0 && group.entries.size() <= Catalog::mostEntries);
        for (const CatalogEntry &entry : group.entries) {
            CHECK(entry.id > UINT32_MAX);
            models.insert(entry.id);
            total++;
        }
    }
    CHECK_EQUAL(total, 1664);
    CHECK(models.size() > 1600);
}

TEST(settingsKeysAreUnique) {
    std::set<std::string> keys;
    for (const Feature *feature : menuDefinition.features) {
        for (const Setting &setting : feature->settings) {
            CHECK(keys.insert(setting.key()).second);
        }
    }
}
