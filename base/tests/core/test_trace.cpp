#include "check.hpp"
#include "game.hpp"
#include "recorded.hpp"

#include "core/host.hpp"
#include "core/trace_box.hpp"
#include "ol/memory.hpp"
#include "ol/ol.hpp"

using namespace ol;

namespace {

using Kind = TraceBox::Kind;
using Record = TraceBox::Record;

/* Starts the menu with a program that listens, and gives what the menu tells from then on. */
class Listener {
  public:
    Listener() {
        test::startWithoutHud();
        host()->shared->api.listeners = 1;
        first_ = box().written;
    }

    [[nodiscard]] uint32_t count() const { return box().written - first_; }
    [[nodiscard]] const Record &record(uint32_t number) const { return box().records[first_ + number]; }

  private:
    static TraceBox &box() { return host()->shared->trace; }

    uint32_t first_ = 0;
};

uintptr_t addressOf(const auto &variable) {
    return reinterpret_cast<uintptr_t>(&variable);
}

template <typename T> T firstOf(const uint8_t *bytes) {
    T value;
    __builtin_memcpy(&value, bytes, sizeof value);
    return value;
}

} // namespace

TEST(tellsNothingWhileNobodyListens) {
    uint32_t number = 7;
    test::startWithoutHud();
    CHECK(memory::write<uint32_t>(addressOf(number), 9));
    CHECK_EQUAL(uint32_t{host()->shared->trace.written}, 0U);
}

TEST(tellsAWriteWithWhatWasThere) {
    uint32_t number = 7;
    const Listener listener;
    host()->shared->api.gameFrames = 120;
    CHECK(memory::write<uint32_t>(addressOf(number), 9));
    CHECK_EQUAL(listener.count(), 1U);
    const Record &record = listener.record(0);
    CHECK(record.kind == Kind::Write);
    CHECK_EQUAL(record.frame, 120U);
    CHECK_EQUAL(record.address, addressOf(number));
    CHECK_EQUAL(record.size, 4U);
    CHECK_EQUAL(record.times, 1U);
    CHECK(record.from != 0);
    CHECK_EQUAL(firstOf<uint32_t>(record.before), 7U);
    CHECK_EQUAL(firstOf<uint32_t>(record.after), 9U);
}

TEST(tellsOnlyTheStartOfWhatIsLong) {
    uint8_t bytes[40] = {};
    uint8_t written[40];
    std::ranges::fill(written, uint8_t{3});
    const Listener listener;
    CHECK(memory::writeBytes(addressOf(bytes), written, sizeof written));
    CHECK_EQUAL(listener.record(0).size, 40U);
    CHECK_EQUAL(listener.record(0).after[Record::mostBytes - 1], 3);
    CHECK_EQUAL(bytes[39], 3);
}

TEST(tellsTheSameWriteOnlyNowAndThen) {
    float health = 0.0F;
    const Listener listener;
    const auto write = [&health](float value) { CHECK(memory::write<float>(addressOf(health), value)); };
    for (int32_t i = 0; i < 9; i++) {
        write(200.0F); /* as a feature that is on does in every frame */
    }
    CHECK_EQUAL(listener.count(), 4U);
    CHECK_EQUAL(listener.record(1).times, 2U);
    CHECK_EQUAL(listener.record(2).times, 4U);
    CHECK_EQUAL(listener.record(3).times, 8U);
    CHECK_EQUAL(firstOf<float>(listener.record(3).before), 200.0F);

    write(50.0F);
    CHECK_EQUAL(listener.count(), 5U);
    CHECK_EQUAL(listener.record(4).times, 1U);
    CHECK_EQUAL(firstOf<float>(listener.record(4).after), 50.0F);
}

/* What happens only now and then is not thinned out, and a new listener misses nothing. */
TEST(tellsTheSameAgainAfterAWhileAndToANewListener) {
    static float health;
    const Listener listener;
    /* One place in the code, as a feature has. */
    const auto write = []() __attribute__((noinline)) { CHECK(memory::write<float>(addressOf(health), 200.0F)); };
    for (int32_t i = 0; i < 3; i++) {
        write();
    }
    CHECK_EQUAL(listener.count(), 2U);
    host()->shared->api.gameFrames += 250; /* not long enough */
    write();
    CHECK_EQUAL(listener.count(), 3U);
    CHECK_EQUAL(listener.record(2).times, 4U);
    write();
    CHECK_EQUAL(listener.count(), 3U);

    host()->shared->api.gameFrames += 301;
    write();
    CHECK_EQUAL(listener.count(), 4U);
    CHECK_EQUAL(listener.record(3).times, 1U);
    write();
    write();
    CHECK_EQUAL(listener.count(), 5U);

    host()->shared->api.listeners = 2;
    write();
    CHECK_EQUAL(listener.count(), 6U);
    CHECK_EQUAL(listener.record(5).times, 1U);
    host()->shared->api.listeners = 1; /* one left: nothing starts anew */
    write();
    write();
    CHECK_EQUAL(listener.count(), 7U);
    CHECK_EQUAL(listener.record(6).times, 2U);
}

TEST(tellsAWriteThatIsRefused) {
    const Listener listener;
    CHECK(!memory::write<uint8_t>(0x20, 1));
    CHECK_EQUAL(listener.count(), 1U);
    CHECK(listener.record(0).kind == Kind::Refused);
    CHECK_EQUAL(listener.record(0).address, 0x20U);
    CHECK_EQUAL(listener.record(0).after[0], 1);
}

TEST(tellsACallOfANative) {
    using Freeze = test::Recorded<natives::entityFreeze>;
    const Listener listener;
    Freeze::use();
    Freeze::result = 5;
    for (int32_t i = 0; i < 3; i++) {
        CHECK_EQUAL(natives::entityFreeze.call<int32_t>(uint64_t{11}, i), 5);
    }
    CHECK_EQUAL(listener.count(), 2U); /* the first and the second time, whatever it passes */
    const Record &record = listener.record(1);
    CHECK(record.kind == Kind::Native);
    CHECK_EQUAL(record.address, reinterpret_cast<uintptr_t>(natives::entityFreeze.handler()));
    CHECK_EQUAL(record.size, 2U);
    CHECK_EQUAL(record.times, 2U);
    CHECK_EQUAL(firstOf<uint64_t>(record.before), 11U);
    CHECK_EQUAL(firstOf<uint64_t>(record.before + sizeof(uint64_t)), 1U);
    CHECK_EQUAL(firstOf<uint64_t>(record.after), 5U);
}

TEST(tellsACallAboutSomebodyElseFromTheSamePlace) {
    using Health = test::Recorded<natives::entityHealth>;
    const Handle player = {.lo = 0x382ab5f77b86c1f7, .hi = 0x200036b35c83a};
    const Handle partner = {.lo = 0x382ab5f77b86c1f7, .hi = 0x200066b35c83b};
    const Listener listener;
    Health::use();
    for (int32_t frame = 0; frame < 5; frame++) {
        for (const Handle &who : {player, player, player, partner}) {
            static_cast<void>(natives::entityHealth.call<int32_t>(who));
        }
    }
    /* Each of them the first, second, fourth and eighth time: the player would hide the partner otherwise. */
    uint32_t aboutPartner = 0;
    for (uint32_t i = 0; i < listener.count(); i++) {
        aboutPartner += firstOf<uint64_t>(listener.record(i).before + sizeof(uint64_t)) == partner.hi ? 1 : 0;
    }
    CHECK_EQUAL(aboutPartner, 3U);
    CHECK_EQUAL(listener.count(), 7U);
}

TEST(goesOnFromTheStartWhenTheRoomIsUsedUp) {
    uint32_t number = 0;
    const Listener listener;
    for (uint32_t i = 1; i <= TraceBox::recordCount + 2; i++) {
        CHECK(memory::write<uint32_t>(addressOf(number), i));
    }
    const TraceBox &box = host()->shared->trace;
    CHECK_EQUAL(uint32_t{box.written}, TraceBox::recordCount + 2);
    CHECK_EQUAL(firstOf<uint32_t>(box.records[1].after), TraceBox::recordCount + 2);
    CHECK_EQUAL(firstOf<uint32_t>(box.records[2].after), 3U);
}
