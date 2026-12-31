#include "check.hpp"
#include "fake_drawing.hpp"
#include "fake_entities.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "vehicle/speedometer.hpp"
#include "vehicle/vehicle.hpp"

#include "ol/ol.hpp"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

using namespace ol;

namespace {

using Cars = test::FakeEntities<2>;
using PedVehicle = test::Recorded<natives::pedVehicle>;
using HasNitrous = test::Recorded<menu::natives::vehicleHasNitrous>;
using CameraShown = test::Recorded<menu::natives::gameCameraShown>;
using Drawing = FakeDrawing;

enum Style : int32_t { Text, Street, Slim, Festival, Classic };
constexpr Style drawn[] = {Street, Slim, Festival, Classic};

constexpr uint32_t white = 0xFFFFFF;
constexpr uint32_t red = 0xFF4B4B;  /* of Slim */
constexpr uint32_t blue = 0x5DD5F0; /* of the tank */
constexpr float perMinute = 60.0F / (2.0F * pi);
constexpr float lineLength = 400.0F; /* of Slim */

float metres; /* per second */

/* What the game has of the engine and the tank. */
struct Engine {
    uint8_t unknown1[0x34];
    float revs;
    uint8_t unknown2[0x38];
    float most;
    float idle;
};
struct Data {
    uint8_t unknown1[0xa4];
    float nitrous;
    float nitrousRoom;
    uint8_t unknown2[0x40];
    uint32_t engines;
    uint8_t firstEngine[8];
};
static_assert(offsetof(Data, engines) == 0xec);
Engine engine;
Data data;

/* And of the gears. */
struct Gearbox {
    uint8_t unknown1[8];
    uintptr_t owner; /* 0 for a free entry */
    uintptr_t vehicle;
    const void *handling;
    uint8_t unknown2[0x48];
    float clutch;
    uint8_t unknown3[0x28];
    float ratio;
    uint8_t unknown4[0x3c];
    int32_t gear;
    uint8_t unknown5[0xc];
    int32_t gears;
    uint8_t unknown6[0x10];
    int32_t firstForwards;
    uint8_t unknown7[0xc];
};
static_assert(sizeof(Gearbox) == 0x108);
constexpr uint32_t room = 5;
Gearbox gearboxes[room];
struct List {
    Gearbox *first;
    uint32_t size;
    uint32_t room;
    uint32_t used;
};
List list;
const List *listPlace = &list;

/* How it is driven: only the kinds, the mass and the gears count here. */
int sectionKinds[4];
struct Section {
    const void *kind;
    float mass;
    uint8_t unknown[0x210];
};
Section otherSections[3];
struct GearSection {
    const void *kind;
    uint8_t unknown1[0x94];
    float topSpeed;
    uint8_t unknown2[0x15];
    uint8_t isElectric;
    uint8_t unknown3[2];
    const float *ratios;
};
static_assert(offsetof(GearSection, topSpeed) == 0x9c && offsetof(GearSection, isElectric) == 0xb5 &&
              offsetof(GearSection, ratios) == 0xb8);
GearSection gears;
const void *const sections[] = {&otherSections[0], &otherSections[1], &gears, &otherSections[2]};
struct Handling {
    uint8_t unknown[0x24];
    uint32_t count;
    const void *const *sections;
};
Handling handling = {.unknown = {}, .count = 4, .sections = sections};

Gearbox &gearbox() {
    return gearboxes[2];
}

void setRevs(float revs, float most = 6000.0F, float idle = 750.0F) {
    engine.revs = revs / perMinute;
    engine.most = most / perMinute;
    engine.idle = idle / perMinute;
}

void addEngine() {
    const Engine *const first = &engine;
    data.engines = 1;
    std::memcpy(data.firstEngine, &first, sizeof first);
    setRevs(750.0F);
}

/* Backwards is 0 and the first one is 1, as in the game. */
void setGear(int32_t gear, float clutch = 1.0F) {
    gearbox().gear = gear;
    gearbox().ratio = gear == 0 ? -15.8F : 12.0F / static_cast<float>(gear);
    gearbox().clutch = clutch;
}

void addGearbox() {
    gearbox().owner = Cars::object(0) | 1U; /* with a flag of the game */
    gearbox().vehicle = Cars::object(0);
    gearbox().handling = &gears;
    gearbox().gears = 7;
    gearbox().firstForwards = 1;
    setGear(1, 0.0F);
}

/* A Raiden: one gear, which is four times as short backwards. */
constexpr float raidenRatios[] = {-4.0F, 1.0F};
constexpr float raidenTop = 70.8F;
constexpr float raidenMost = 17900.0F;
constexpr float raidenIdle = 9000.0F;

void setMotor(float revs) {
    setRevs(revs, raidenMost, raidenIdle);
}

void setWay(bool isForwards, float clutch = 1.0F) {
    gearbox().gear = isForwards ? 1 : 0;
    gearbox().ratio = isForwards ? 10.0F : -40.0F;
    gearbox().clutch = clutch;
}

/* Before the first frame with it, as the top speed is read only now and then. */
void addMotor(float topSpeed = raidenTop, const float *ratios = raidenRatios, int32_t gearCount = 2) {
    addEngine();
    addGearbox();
    gears.topSpeed = topSpeed;
    gears.isElectric = 1;
    gears.ratios = ratios;
    gearbox().gears = gearCount;
    setWay(true);
    setMotor(raidenIdle);
    PedVehicle::result = 0;
    test::frames(35); /* the last vehicle is forgotten after 30 */
    PedVehicle::result = Cars::handle(0).lo;
    test::frames(5);
}

/* What the game says at a speed, without any wheel that spins. */
float gameRevs(float kilometres, float ratio = 1.0F) {
    return std::clamp(kilometres * 80.0F * ratio, raidenIdle, raidenMost);
}

void fillTank(float level) {
    HasNitrous::result = 1;
    data.nitrousRoom = 4.0F;
    data.nitrous = 4.0F * level;
}

void addAll() {
    addEngine();
    addGearbox();
    fillTank(0.5F);
}

void drive(float kilometres, int32_t frames = 40) {
    metres = kilometres / kmh;
    test::frames(frames);
}

void start(Style style, const std::string &settings = "speedometer=1\n") {
    test::start((settings + "speedometer_style=" + std::to_string(style) + "\n").c_str());
    metres = 0.0F;
    engine = {};
    data = {};
    for (Gearbox &one : gearboxes) {
        one = {};
    }
    for (int32_t i = 0; i < 3; i++) {
        otherSections[i] = {.kind = &sectionKinds[i], .mass = 1000.0F, .unknown = {}};
    }
    gears = {};
    gears.kind = &sectionKinds[3];
    list = {.first = gearboxes, .size = sizeof(Gearbox), .room = room, .used = 2};
    Cars::use(EntityKind::Vehicle);
    PedVehicle::use();
    HasNitrous::use();
    CameraShown::use();
    CameraShown::result = 1;
    test::put(values::entityId, 0x9c);
    test::put(menu::values::vehicleEngines, offsetof(Data, engines));
    test::put(menu::addresses::vehicleSeal, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&data); });
    test::put(menu::addresses::gearboxList, static_cast<const void *>(&listPlace));
    test::put(menu::addresses::handlingBody, &sectionKinds[0]);
    test::put(menu::addresses::handlingEngine, &sectionKinds[1]);
    test::put(menu::addresses::handlingWheels, &sectionKinds[2]);
    test::put(menu::addresses::handlingGears, &sectionKinds[3]);
    test::put(
        menu::addresses::vehicleHandling, +[](uint32_t /*number*/) { return reinterpret_cast<uintptr_t>(&handling); });
    test::put(
        natives::entityVelocity, +[](NativeContext *context) {
            const Vec3 velocity = {.x = metres};
            std::memcpy(context->result, &velocity, sizeof velocity);
        });
    test::put(natives::frameTime, +[](NativeContext *context) { context->result[0].f = 1.0F / 30.0F; });
    Drawing::use();
    PedVehicle::result = Cars::handle(0).lo;
    test::frames(3);
}

bool isNear(float value, float wanted, float most = 1.0F) {
    return std::fabs(value - wanted) <= most;
}

/* Of the line of Slim. */
bool isFilled(float part) {
    return isNear(std::max(Drawing::widthOf(white), Drawing::widthOf(red)), lineLength * part);
}

/* Per minute, from that line. */
float shownRevs(float most = raidenMost) {
    return std::max(Drawing::widthOf(white), Drawing::widthOf(red)) / lineLength * most;
}

bool overlap(const Box &a, const Box &b) {
    return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

} // namespace

TEST(speedometerIsTextUntilAnotherStyleIsChosen) {
    start(Text);
    drive(100.5F);
    CHECK_EQUAL(Drawing::layer(), 0U);
    CHECK(test::shows(">100</font>"));
    CHECK(test::shows("> km/h</font>"));

    test::putRest(needs<Entity::velocityNeeds>);
    test::openMenu();
    CHECK(rows::choose("Speedometer style"));
    drive(100.5F);
    CHECK(Drawing::layer() != 0);
    CHECK(Drawing::shows("km/h"));
    CHECK(!test::shows("> km/h</font>"));
    test::press(test::openCombo);
    CHECK(test::game.saved.find("speedometer_style=1\n") != std::string::npos);

    test::openMenu();
    for (int32_t i = 0; i < 2; i++) { /* mph, then off */
        CHECK(rows::choose("Speedometer"));
    }
    test::frames(4);
    CHECK_EQUAL(Drawing::layer(), 0U);
}

TEST(everySpeedometerShowsBothUnits) {
    for (const Style style : drawn) {
        const bool drawsDigits = style == Street;
        start(style);
        drive(100.5F);
        CHECK(Drawing::shows("km/h"));
        CHECK(drawsDigits || Drawing::shows("100"));
        start(style, "speedometer=2\n");
        drive(100.5F);
        CHECK(Drawing::shows("mph"));
        CHECK(drawsDigits || Drawing::shows("62"));
    }
}

TEST(withoutAnEngineSpeedometersFollowTheSpeed) {
    start(Slim);
    drive(60.0F);
    CHECK(isFilled(0.25F)); /* of 240, as the game tells no top speed here */
    drive(270.0F);
    drive(140.0F);
    CHECK(isFilled(0.5F)); /* of 280 */
}

TEST(speedometersFollowTheEngine) {
    start(Slim);
    addEngine();
    setRevs(3000.0F);
    drive(0.0F);
    CHECK(isFilled(0.5F));
    setRevs(4500.0F); /* it gets there within a few frames, and not at once */
    test::frame();
    CHECK(!isFilled(0.5F) && !isFilled(0.75F));
    test::frames(12);
    CHECK(isFilled(0.75F));
    CHECK_EQUAL(Drawing::fills(red), 0);
    setRevs(7000.0F); /* more than it can */
    test::frames(20);
    CHECK(isFilled(1.0F));
    CHECK(Drawing::fills(red) > 0);
}

TEST(anEngineThatDoesNotFitIsNotShown) {
    const float none = std::nanf("");
    const auto follows = [](auto change) { /* or else it shows the speed */
                                           start(Slim);
                                           addEngine();
                                           setRevs(4500.0F);
                                           change();
                                           drive(60.0F);
                                           return !isFilled(0.25F);
    };
    CHECK(follows([] {}));
    CHECK(!follows([] { engine.most = 0.0F; }));
    CHECK(!follows([] { engine.most = 1.0e6F; }));
    CHECK(!follows([&] { engine.most = none; }));
    CHECK(!follows([] { engine.idle = engine.most; }));
    CHECK(!follows([&] { engine.revs = none; }));
    CHECK(!follows([] { engine.revs = 1.0e9F; }));
    CHECK(!follows([] { data.engines = 0; }));
    CHECK(!follows([] { data.engines = 200; }));
    CHECK(!follows([] { std::memset(data.firstEngine, 0, sizeof data.firstEngine); }));
    CHECK(!follows([] { test::remove(menu::addresses::vehicleSeal); }));
}

TEST(speedometersShowTheGear) {
    start(Slim);
    addGearbox();
    test::frames(40);
    CHECK(Drawing::shows("N"));
    drive(20.0F);
    CHECK(Drawing::shows("1") && !Drawing::shows("N"));
    setGear(4, 0.0F); /* rolls */
    test::frames(2);
    CHECK(Drawing::shows("4"));
    setGear(0);
    test::frames(2);
    CHECK(Drawing::shows("R"));
}

TEST(aGearThatDoesNotFitIsNotShown) {
    const auto shown = [](auto change) {
        start(Slim);
        addGearbox();
        setGear(4);
        change();
        drive(50.5F);
        CHECK(Drawing::shows("50"));
        return Drawing::texts().size() > 2;
    };
    CHECK(shown([] {}));
    CHECK(!shown([] { gearbox().gear = 7; }));
    CHECK(!shown([] { gearbox().gear = -1; }));
    CHECK(!shown([] { /* only one: petrol scooters and boats */
                      gearbox().gears = 2;
                      setGear(1);
    }));
    CHECK(!shown([] { gearbox().gears = 1'000'000; }));
    CHECK(!shown([] { gearbox().firstForwards = 5; }));
    CHECK(!shown([] { gearbox().ratio = -3.0F; }));
    CHECK(!shown([] { gearbox().clutch = std::nanf(""); }));
    CHECK(!shown([] { gearbox().owner += 0x10; }));
    CHECK(!shown([] { gearbox().handling = nullptr; }));
    CHECK(!shown([] { list.size = 0x110; }));
    CHECK(!shown([] { list.room = 1'000'000; }));
    CHECK(!shown([] { list.used = room + 1; }));
    CHECK(!shown([] { list.first = nullptr; }));
    CHECK(!shown([] { test::remove(menu::addresses::gearboxList); }));
    CHECK(!shown([] { test::remove(menu::addresses::handlingGears); }));
}

/* What the console said about a Raiden, and at how many km/h. */
TEST(anElectricCarStartsAtNothingAndFollowsItsSpeed) {
    struct Measured {
        float speed;
        float revs;
        float shown;
    };
    for (const Measured &one : {Measured{0.0F, 0.0F, 0.0F},
                                {0.0F, 9000.0F, 0.0F},
                                {60.0F, 9000.0F, 4680.0F},
                                {105.0F, 9000.0F, 8200.0F},
                                {150.0F, 9000.0F, 9000.0F},
                                {116.0F, 9658.0F, 9350.0F},
                                {139.0F, 11451.0F, 11451.0F},
                                {192.0F, 15237.0F, 15237.0F}}) {
        start(Slim);
        addMotor();
        setMotor(one.revs);
        drive(one.speed);
        CHECK(isNear(shownRevs(), one.shown, 60.0F));
        CHECK(Drawing::shows("D") && !Drawing::shows("N") && !Drawing::shows("1"));
    }
}

TEST(theRevsOfAnElectricCarDoNotJump) {
    start(Slim);
    addMotor();
    float last = 0.0F;
    for (float speed = 10.0F; speed <= 220.0F; speed += 1.0F) {
        setMotor(gameRevs(speed));
        drive(speed, 12);
        CHECK(last == 0.0F || (shownRevs() >= last - 1.0F && shownRevs() - last < 260.0F));
        last = shownRevs();
    }
    setMotor(14000.0F); /* wheels that spin while it hardly moves */
    drive(10.0F);
    CHECK(isNear(shownRevs(), 14000.0F, 60.0F));
}

TEST(anElectricCarShowsDriveAndReverse) {
    for (const Style style : drawn) {
        start(style);
        addMotor();
        const auto shows = [style](const char *letter) { /* Street draws its own */
                                                         return style == Street || Drawing::shows(letter);
        };
        CHECK(shows("D") && !Drawing::shows("N") && !Drawing::shows("R"));
        CHECK_EQUAL(Drawing::shows("0 rpm"), style == Festival);
        setWay(false);
        drive(10.0F);
        CHECK(shows("R") && !Drawing::shows("D"));
        CHECK_EQUAL(Drawing::shows("3100 rpm"), style == Festival); /* four times as many as forwards */
        setWay(false, 0.0F);
        drive(0.0F);
        CHECK(shows("R")); /* until it goes forwards again */
    }
}

/* One has two gears forwards, and the last one of a scooter is not 1. */
TEST(otherElectricVehiclesFollowTheirSpeedToo) {
    static constexpr float two[] = {-3.0F, 2.5F, 1.0F};
    static constexpr float scooter[] = {-4.5F, 2.4F};
    start(Slim);
    addMotor(74.7F, two, 3);
    setRevs(900.0F, 9000.0F, 900.0F);
    drive(5.0F);
    CHECK(isNear(shownRevs(9000.0F), 465.0F, 40.0F));
    gearbox().gear = 2;
    test::frames(2);
    CHECK(Drawing::shows("D") && !Drawing::shows("2"));
    start(Slim);
    addMotor(6.0F, scooter);
    setRevs(700.0F, 1300.0F, 700.0F);
    drive(6.0F);
    CHECK(isNear(shownRevs(1300.0F), 401.0F, 10.0F));
}

/* Then it shows what the game says. */
TEST(aMotorThatDoesNotFitIsNotWorkedOut) {
    static constexpr float nothing[] = {0.0F, 0.0F};
    static const float odd[] = {std::nanf(""), std::nanf("")};
    const auto isWorkedOut = [](auto change) {
        start(Slim);
        addMotor();
        change();
        drive(50.5F, 100); /* until it has read the top speed again */
        CHECK(Drawing::shows("50"));
        return shownRevs() < 5000.0F;
    };
    CHECK(isWorkedOut([] {}) && Drawing::shows("D"));
    CHECK(!isWorkedOut([] { gears.topSpeed = 0.0F; }) && Drawing::shows("D"));
    CHECK(!isWorkedOut([] { gears.topSpeed = std::nanf(""); }));
    CHECK(!isWorkedOut([] { gears.ratios = nullptr; }) && Drawing::shows("D"));
    CHECK(!isWorkedOut([] { gears.ratios = nothing; }));
    CHECK(!isWorkedOut([] { gears.ratios = odd; }));
    for (const uint8_t flag : {0, 2, 255}) { /* a petrol engine with one gear */
        CHECK(!isWorkedOut([flag] { gears.isElectric = flag; }) && !Drawing::shows("D"));
    }
}

TEST(anotherVehicleHasItsOwnGear) {
    start(Slim);
    addGearbox();
    setGear(4);
    drive(60.0F);
    CHECK(Drawing::shows("4"));
    PedVehicle::result = Cars::handle(1).lo;
    test::frames(5);
    CHECK(!Drawing::shows("4"));
    gearboxes[0] = gearbox();
    gearboxes[0].owner = Cars::object(1);
    gearboxes[0].vehicle = Cars::object(1);
    gearboxes[0].gear = 3;
    test::frames(35); /* it is looked for again now and then */
    CHECK(Drawing::shows("3"));
    gearboxes[0].owner = 0; /* the game takes the place back */
    test::frames(2);
    CHECK(!Drawing::shows("3"));
}

/* The game leaves the vehicle in it, and gives its address to a later one. */
TEST(aGearboxThatIsFreeAgainIsNotRead) {
    start(Slim);
    addGearbox();
    setGear(4);
    gearboxes[0] = gearbox();
    gearboxes[0].owner = 0;
    gearboxes[0].gear = 2;
    drive(60.0F);
    CHECK(Drawing::shows("4") && !Drawing::shows("2"));
}

TEST(theGearIsFoundInTheListOfAnotherSave) {
    static Gearbox next[room];
    start(Slim);
    addGearbox();
    setGear(4);
    drive(60.0F);
    CHECK(Drawing::shows("4"));
    next[2] = gearbox();
    next[2].gear = 5;
    list.first = next; /* the old one would still fit */
    test::frames(2);
    CHECK(Drawing::shows("5"));
}

TEST(speedometersShowTheTank) {
    start(Slim);
    test::frames(5);
    CHECK_EQUAL(Drawing::fills(blue), 0);
    fillTank(0.5F);
    test::frames(5);
    CHECK(isNear(Drawing::widthOf(blue), lineLength * 0.5F));
    fillTank(0.25F);
    test::frames(40);
    CHECK(isNear(Drawing::widthOf(blue), lineLength * 0.25F));
}

/* A needle and a ring show the same as the blocks: only what the vehicle has. */
TEST(roundSpeedometersShowWhatTheVehicleHas) {
    for (const Style style : {Festival, Classic}) {
        start(style);
        addAll();
        setRevs(6700.0F, 7300.0F);
        setGear(5);
        drive(188.5F);
        CHECK(Drawing::shows("188") && Drawing::shows("5"));
        CHECK_EQUAL(Drawing::shows("6700 rpm"), style == Festival);
        CHECK_EQUAL(Drawing::shows("rpm x1000"), style == Classic);
        CHECK_EQUAL(Drawing::fills(blue), 1);

        start(style); /* a bicycle, a boat, or a version where nothing is known */
        drive(188.5F);
        CHECK(Drawing::shows("188") && Drawing::shows("km/h"));
        CHECK(!Drawing::shows("N") && !Drawing::shows("rpm x1000") && !Drawing::shows("0 rpm"));
        CHECK_EQUAL(Drawing::fills(blue), 0);
    }
}

TEST(theDialEndsAfterTheEngine) {
    struct Dial {
        float most;
        int32_t last;
        int32_t step;
    };
    for (const Dial &dial : {Dial{7300.0F, 8, 1}, {6000.0F, 6, 1}, {9100.0F, 10, 2}, {28600.0F, 32, 4}}) {
        start(Classic);
        addEngine();
        setRevs(dial.most * 0.5F, dial.most, dial.most * 0.1F);
        test::frames(20);
        for (int32_t label = dial.step; label <= dial.last; label += dial.step) {
            CHECK(Drawing::shows(std::to_string(label)));
        }
        CHECK(!Drawing::shows(std::to_string(dial.last + dial.step)));
    }
}

TEST(anotherStyleLeavesNothingOfTheLastOne) {
    start(Street);
    addAll();
    test::putRest(needs<Entity::velocityNeeds>);
    test::openMenu();
    for (const Style style : {Slim, Festival, Classic, Text, Street}) {
        CHECK(rows::choose("Speedometer style"));
        test::frames(4);
        CHECK_EQUAL(Drawing::layer() != 0, style != Text);
        CHECK_EQUAL(Drawing::shows("rpm x1000"), style == Classic);
        CHECK_EQUAL(Drawing::shows("800 rpm"), style == Festival);
        CHECK_EQUAL(Drawing::fills(0xFF7A2E) > 0, style == Classic); /* the needle is on a shape of its own */
    }
}

TEST(theLastDigitDoesNotGoBackAndForth) {
    start(Slim);
    drive(100.1F);
    CHECK(Drawing::shows("100"));
    drive(99.9F);
    CHECK(Drawing::shows("100"));
    drive(99.4F);
    CHECK(Drawing::shows("99"));
}

TEST(speedometersAreOnlyThereWhileDriving) {
    for (const Style style : drawn) {
        start(style);
        CHECK(Drawing::layer() != 0);
        PedVehicle::result = 0; /* on foot */
        test::frames(4);
        CHECK_EQUAL(Drawing::layer(), 0U);
        PedVehicle::result = Cars::handle(0).lo;
        test::frames(2);
        CHECK(Drawing::layer() != 0);
        CameraShown::result = 0; /* a scene */
        test::frames(4);
        CHECK_EQUAL(Drawing::layer(), 0U);
        CameraShown::result = 1;
        test::frames(2);
        CHECK(Drawing::layer() != 0);
        test::game.clock += 400'000; /* a pause: the game draws, but its scripts stand still */
        test::game.hud->render(1);
        CHECK_EQUAL(Drawing::layer(), 0U);
    }
}

TEST(speedometersStayOnTheScreen) {
    constexpr Box map = {.x = 192.0F, .y = 1440.0F, .width = 620.0F, .height = 612.0F};
    constexpr float edge = 12.0F; /* a slanted corner may be this far outside */
    for (const Style style : drawn) {
        for (int32_t place = 0; place < 5; place++) {
            for (const char *const more : {"speedometer_size=0\n", "speedometer_size=2\n", "speedometer_height=10\n",
                                           "speedometer_height=-10\n"}) {
                start(style, "speedometer=1\nspeedometer_place=" + std::to_string(place) + "\n" + more);
                addAll();
                setRevs(6000.0F);
                drive(188.8F);
                const Box box = Drawing::extent();
                CHECK(Drawing::layer() != 0);
                CHECK(box.x >= 192.0F - edge && box.right() <= stageWidth - 192.0F + edge);
                CHECK(box.y >= 108.0F - edge && box.bottom() <= stageHeight - 108.0F + edge);
                CHECK(speedometer::height < 0 || !overlap(box, map));
            }
        }
    }
}

TEST(speedometersMoveAsideForTheMenu) {
    for (const char *const menu :
         {"", "anchor=1\n", "anchor=2\n", "menu_style=1\n", "menu_scale=100\nmenu_width=900\n"}) {
        for (const Style style : drawn) {
            for (int32_t place = 0; place < 5; place++) {
                start(style, "speedometer=1\nspeedometer_place=" + std::to_string(place) + "\n" + menu);
                test::openMenu();
                test::frames(3);
                CHECK(Drawing::layer() != 0);
                const Box box = Drawing::extent();
                CHECK(box.x >= 180.0F && box.right() <= stageWidth - 180.0F);
                for (const FakeRound &round :
                     fakeGfx.rounds) { /* the bar of the selected row, and the parts of the instrument */
                    const Box row = {.x = static_cast<float>(round.x), .width = static_cast<float>(round.width)};
                    const bool isMenu = row.width > 500.0F;
                    CHECK(!isMenu || box.x >= row.right() || row.x >= box.right());
                }
            }
        }
    }
}

TEST(noTextOfASpeedometerCoversAnother) {
    for (const Style style : drawn) {
        for (const float most : {4000.0F, 7300.0F, 9100.0F, 12000.0F}) {
            start(style);
            addAll();
            setRevs(most * 0.5F, most);
            for (const float speed : {0.0F, 88.8F, 288.8F}) {
                drive(speed);
                const std::vector<Drawing::Letters> all = Drawing::texts();
                for (size_t i = 0; i < all.size(); i++) {
                    for (size_t j = i + 1; j < all.size(); j++) {
                        if (overlap(all[i].box, all[j].box)) {
                            CHECK_EQUAL(all[i].text + " | " + all[j].text, "apart");
                        }
                    }
                }
            }
        }
    }
}

TEST(speedometersCanHaveTheColoursOfTheMenu) {
    for (const Style style : drawn) {
        start(style, "speedometer=1\nspeedometer_colours=1\n");
        addAll();
        setRevs(3000.0F);
        drive(50.0F);
        const std::string with = std::to_string(Drawing::fills(white));
        CHECK(Drawing::layer() != 0);
        start(style);
        addAll();
        setRevs(3000.0F);
        drive(50.0F);
        CHECK(style == Festival || style == Classic || std::to_string(Drawing::fills(white)) != with);
    }
}

/* The end stays red with any colours. */
TEST(horizonIsPinkAndOnlyAChoice) {
    constexpr uint32_t pink = 0xFF2D87;
    for (const bool isHorizon : {false, true}) {
        for (const Style style : drawn) {
            start(style, isHorizon ? "speedometer=1\nspeedometer_colours=2\n" : "speedometer=1\n");
            addAll();
            setRevs(5700.0F);
            setGear(5);
            drive(120.0F);
            const std::vector<uint32_t> ring = Drawing::ringColours();
            CHECK_EQUAL(ring.empty(), style != Festival);
            if (style == Festival) {
                CHECK(ring ==
                      (isHorizon ? std::vector<uint32_t>{pink, 0xFFB13D} : std::vector<uint32_t>{white, white}));
                CHECK(Drawing::fills(0xFF3D3D) > 0);
            } else {
                CHECK_EQUAL(Drawing::fills(pink) > 0, isHorizon && style != Slim); /* its line is red here */
                CHECK(Drawing::fills(style == Street ? 0xFF3D3D : (style == Slim ? red : 0xF0352B)) > 0);
            }
        }
    }
}

TEST(speedometersAreMadeAgainInTheNextHud) {
    for (const Style style : drawn) {
        start(style);
        addAll();
        test::frames(5);
        CHECK_EQUAL(fakeGfx.movedValues, 0);
        CHECK_EQUAL(fakeGfx.unreleasedTexts, 0);
        FakeMovie next(FakeMovie::hudPath, 12); /* another save */
        FakeMovie *const old = test::game.hud;
        old->replaceWith(&next);
        test::frames(FakeMovie::readyRenders + 3);
        CHECK(Drawing::layer() != 0);
        CHECK_EQUAL(fakeGfx.movedValues, 0);
        old->replaceWith(old);
    }
}
