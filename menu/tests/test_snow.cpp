#include "check.hpp"
#include "recorded.hpp"
#include "rows.hpp"

#include "ol/ol.hpp"

using namespace ol;

namespace {

/* --- What falls ------------------------------------------------------------------------------ */

struct Falling {
    float rain, other, hail, amount, rainBefore, otherBefore;
    int32_t kind;
};

struct Kind {
    uint32_t name;
    uint32_t isLoaded;
    uint8_t unknown[0x58];
    const float *speeds;
    uint8_t unknown2[0x1d8];
};

struct Drawn {
    uint8_t unknown[0x18];
    float nearest, appearing;
    uint8_t unknown2[0xf0];
};

constexpr Falling byWeather = {
    .rain = -1.0F,
    .other = -1.0F,
    .hail = -1.0F,
    .amount = 1.0F,
    .rainBefore = -1.0F,
    .otherBefore = -1.0F,
    .kind = -1,
};

struct FakeDrops {
    static inline float speeds[2][8];
    static inline Kind kinds[3];
    static inline const Kind *table = kinds;
    static inline int32_t kindCount = 3;
    static inline Drawn drawn[3];
    static inline uintptr_t buffer[4];
    static inline const uintptr_t *bufferPointer = buffer;
    static inline Falling falling;
    static inline float wetness;
    static inline float level;

    static void use(int32_t kind) {
        kinds[0] = {.name = textKeyOf("hail_drop"), .isLoaded = 1, .unknown = {}, .speeds = nullptr, .unknown2 = {}};
        kinds[1] = kinds[2] = kinds[0];
        kinds[1].name = textKeyOf("snow_heavy_drop");
        kinds[2].name = textKeyOf("blizzard_drop");
        for (int32_t i = 0; i < 2; i++) {
            speeds[i][4] = 5.0F;
            speeds[i][5] = 6.0F;
            kinds[i + 1].speeds = speeds[i];
        }
        for (Drawn &each : drawn) {
            each.nearest = 1.0F;
            each.appearing = 8388608.0F;
        }
        buffer[3] = reinterpret_cast<uintptr_t>(drawn);
        falling = byWeather;
        falling.kind = kind;
        wetness = 1.0F;
        level = -0.01F;
        test::put(menu::addresses::drops, &falling);
        test::put(menu::addresses::dropKinds, &table);
        test::put(menu::addresses::dropKindCount, &kindCount);
        test::put(menu::addresses::dropsDrawn, &bufferPointer);
        test::put(menu::addresses::dropsWetness, &wetness);
        test::put(menu::addresses::snowLevel, &level);
    }
};

/* --- On the ground --------------------------------------------------------------------------- */

struct FakeCover {
    static constexpr int32_t numberCount = 26;

    struct Object {
        int32_t kind;
        uint8_t passes[2];
        uint8_t isFull;
        float center[4];
        const void *picture;
        const void *resource;
        const void *snowSettings;
    };

    static inline Object object;
    static inline Object *pointer = &object;
    static inline float sand[numberCount];
    static inline float snow[numberCount];
    static inline float used[numberCount];
    static inline const void *settings[4];
    static inline const void *texture;
    static inline int32_t noise;
    static inline const void *noisePointer = &noise;

    static void use() {
        for (int32_t i = 0; i < numberCount; i++) {
            sand[i] = 100.0F + static_cast<float>(i);
            snow[i] = used[i] = static_cast<float>(i);
        }
        settings[3] = used;
        texture = nullptr;
        object = {
            .kind = 0,
            .passes = {4, 1},
            .isFull = 0,
            .center = {1.0F, 2.0F, 3.0F, 4.0F},
            .picture = nullptr,
            .resource = nullptr,
            .snowSettings = settings,
        };
        test::put(menu::addresses::groundCover, &pointer);
        test::put(menu::addresses::groundCoverSand, sand);
        test::put(menu::addresses::groundCoverSnow, snow);
        test::put(menu::addresses::groundCoverTexture, &texture);
        test::put(menu::addresses::groundNoiseTexture, &noisePointer);
        test::put(menu::values::coverKind, offsetof(Object, kind));
        test::put(menu::values::coverSnowPasses, offsetof(Object, passes));
        test::put(menu::values::coverIsFull, offsetof(Object, isFull));
        test::put(menu::values::coverCenter, offsetof(Object, center));
        test::put(menu::values::coverPicture, offsetof(Object, picture));
        test::put(menu::values::coverResource, offsetof(Object, resource));
        test::put(menu::values::coverSnowSettings, offsetof(Object, snowSettings));
    }
};

void openWeather() {
    test::start();
    FakeDrops::use(-1);
    FakeCover::use();
    test::openMenu();
    CHECK(rows::choose("World"));
    CHECK(rows::choose("Weather"));
}

} // namespace

TEST(letsItSnow) {
    openWeather();
    test::frame();
    CHECK_EQUAL(FakeDrops::falling.kind, -1);
    CHECK(rows::select("Snowfall"));
    test::press(buttons::padRight);
    CHECK_EQUAL(FakeDrops::falling.kind, 1);
    CHECK_EQUAL(FakeDrops::falling.rain, 0.0F);
    CHECK_EQUAL(FakeDrops::falling.other, 1.0F);
    CHECK_EQUAL(FakeDrops::level, 1.0F);
    CHECK_EQUAL(FakeDrops::wetness, 0.0F);
    CHECK(FakeDrops::speeds[0][5] < 2.0F);
    CHECK(FakeDrops::drawn[1].nearest < 1.0F);
    test::frames(2);
    CHECK_EQUAL(FakeDrops::falling.amount, 10.0F);
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    CHECK_EQUAL(FakeDrops::falling.kind, 2);
    test::press(buttons::padRight);
    test::frame();
    CHECK_EQUAL(FakeDrops::falling.kind, -1);
    CHECK_EQUAL(FakeDrops::falling.other, -1.0F);
    CHECK_EQUAL(FakeDrops::falling.amount, 1.0F);
    CHECK_EQUAL(FakeDrops::wetness, 1.0F);
    for (int32_t i = 0; i < 2; i++) {
        CHECK_EQUAL(FakeDrops::speeds[i][4], 5.0F);
        CHECK_EQUAL(FakeDrops::speeds[i][5], 6.0F);
        CHECK_EQUAL(FakeDrops::drawn[i + 1].nearest, 1.0F);
        CHECK_EQUAL(FakeDrops::drawn[i + 1].appearing, 8388608.0F);
    }
}

TEST(needsFlakesThatAreLoaded) {
    openWeather();
    FakeDrops::kinds[1].isLoaded = 0;
    CHECK(rows::select("Snowfall"));
    test::press(buttons::padRight);
    test::frames(3);
    CHECK_EQUAL(FakeDrops::falling.kind, -1);
    test::press(buttons::padLeft);
}

TEST(stopsTheSnowOfAnEarlierMenu) {
    test::start();
    FakeDrops::use(2);
    test::frame();
    CHECK_EQUAL(FakeDrops::falling.kind, -1);
    CHECK_EQUAL(FakeDrops::falling.amount, 1.0F);
}

TEST(coversTheGroundWithSnow) {
    openWeather();
    CHECK(rows::choose("Snow on the ground"));
    test::frames(2);
    CHECK_EQUAL(FakeCover::object.kind, 2);
    CHECK_EQUAL(FakeCover::object.isFull, 1);
    CHECK_EQUAL(FakeCover::object.center[0], 0.0F);
    CHECK(FakeCover::texture == nullptr); /* not before the rest is loaded */
    FakeCover::object.resource = &FakeCover::noise;
    test::frame();
    CHECK(FakeCover::texture == &FakeCover::noise);
    CHECK_EQUAL(FakeCover::used[3], 3.0F);
    FakeCover::object.picture = &FakeCover::noise;
    test::frame();
    CHECK_EQUAL(FakeCover::used[1], 0.0F);
    CHECK_EQUAL(FakeCover::used[3], 103.0F);
    CHECK_EQUAL(FakeCover::used[16], 116.0F);
    CHECK_EQUAL(FakeCover::used[7], 7.0F);
    CHECK(rows::choose("Snow on the ground"));
    test::frame();
    CHECK_EQUAL(FakeCover::object.kind, 0);
    CHECK_EQUAL(FakeCover::object.isFull, 0);
    CHECK(FakeCover::texture == nullptr);
    for (int32_t i = 0; i < FakeCover::numberCount; i++) {
        CHECK_EQUAL(FakeCover::used[i], FakeCover::snow[i]);
    }
}

TEST(leavesTheGroundWhenSnowCannotBeDrawn) {
    openWeather();
    FakeCover::object.passes[1] = 0xff;
    CHECK(rows::choose("Snow on the ground"));
    test::frames(2);
    CHECK_EQUAL(FakeCover::object.kind, 0);
    CHECK(rows::choose("Snow on the ground"));
    test::frame();
}

TEST(clearsTheGroundOfAnEarlierMenu) {
    test::start();
    FakeCover::use();
    FakeCover::object.kind = 2;
    FakeCover::object.isFull = 1;
    FakeCover::texture = &FakeCover::noise;
    test::frame();
    CHECK_EQUAL(FakeCover::object.kind, 0);
    CHECK(FakeCover::texture == nullptr);
}
