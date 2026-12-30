#include "animations/paired.hpp"

#include "animations/clip.hpp"
#include "animations/people.hpp"

using namespace ol;

namespace {

/* Two clips of the same length in one file: what the one who begins does, and what happens to the other one. */
struct Pair {
    Clip first;
    Clip second;
};

constexpr uint32_t hashOfBoth(const char *start, const char *end) {
    char whole[96] = {};
    uint32_t length = 0;
    for (; *start != '\0'; start++) {
        whole[length++] = *start;
    }
    for (; *end != '\0'; end++) {
        whole[length++] = *end;
    }
    return textKeyOf(whole);
}

/* The game calls the two of them the attacker and the victim. */
constexpr Pair pairOf(const char *file, const char *name) {
    return {
        .first = {.file = textKeyOf(file), .name = hashOfBoth(name, "_att")},
        .second = {.file = textKeyOf(file), .name = hashOfBoth(name, "_vic")},
    };
}

constexpr const char *brawl = "gameplay@melee@unarmed@noncombat";
constexpr const char *shoving = "gameplay@melee@unarmed@chr_base_male@escalation@shove";
constexpr const char *slapping = "gameplay@melee@unarmed@chr_base_male@escalation@slap";
constexpr const char *teasing = "gameplay@melee@unarmed@chr_base_male@escalation@object_slap";
constexpr const char *tripping = "gameplay@melee@unarmed@chr_jason@escalation@slap";
constexpr const char *punching = "gameplay@melee@unarmed@chr_jason@noncombat";

constexpr Pair hatFlip = pairOf(teasing, "item_d2_hat_flip_v1");
constexpr Pair dodgedSlap = pairOf(slapping, "slap_lvl2_front_d2_dodge_v1");
constexpr Pair headPush = pairOf(tripping, "att_takedown_head_push_v1");
constexpr Pair trip = pairOf(tripping, "att_takedown_trip_v1");

constexpr Pair lightShove = pairOf(brawl, "gym_bro_shove_front_lvl_1_v1");
constexpr Pair shove = pairOf(brawl, "gym_bro_shove_front_lvl_2_v1");
constexpr Pair hardShove = pairOf(brawl, "gym_bro_shove_front_lvl_3_v1");
constexpr Pair shoveBack = pairOf(shoving, "shove_lvl2_front_shoveback_v1");
constexpr Pair shoveBackHarder = pairOf(shoving, "shove_lvl2_front_shoveback_v2");
constexpr Pair shoveDown = pairOf(shoving, "shove_lvl2_front_shovedown_onass_v1");

constexpr Pair counteredGrab = pairOf(shoving, "att_fight_starter_d2_counter_grab_v1");
constexpr Pair breakFree = pairOf(shoving, "enter_close_breakout");
constexpr Pair counterHigh = pairOf(brawl, "counter_stand_hi_l_v1");
constexpr Pair counterLow = pairOf(brawl, "counter_stand_low_l_v1");
constexpr Pair suckerPunch = pairOf(brawl, "gym_bro_att_sucker_d2_hook_v1");
constexpr Pair takedown = pairOf(brawl, "takedown_front");
constexpr Pair knockoutPunch = pairOf(punching, "takedown_front_d2_v1_ko_punch");
constexpr Pair knockoutUppercut = pairOf(punching, "takedown_front_d2_v1_ko_uppercut");

namespace beginner {

constexpr int32_t me = 0;
constexpr const char *names[] = {"Me", "The other one", nullptr};

} // namespace beginner

constexpr IntRange distanceRange = {.min = 50, .max = 200, .step = 10, .initial = 100};

int32_t begins;
int32_t distance; /* centimetres */
Pair chosen;

/* Puts the partner in front of the player, face to face, and starts both clips in the same frame. */
void start() {
    constexpr float blendSeconds = 0.25F;
    const List<const Person> people = animated::choosePair();
    if (people.size() != 2) {
        showProblem("Stand near somebody who is on foot too.");
        return;
    }
    const Person &player = people[0];
    const Person &partner = people[1];
    const Vec3 ahead = player.forward().horizontal() * (static_cast<float>(distance) / 100.0F);
    if (!player.canMoveBy(ahead)) {
        animated::forgetPeople();
        showProblem("There is no room in front of you.");
        return;
    }
    natives::entitySetPosition.call(partner, player.position() + ahead, headingOf(-ahead.x, -ahead.y), 0, 0, 0, 0);
    const bool isMine = begins == beginner::me;
    chosen.first.play(isMine ? player : partner, blendSeconds);
    chosen.second.play(isMine ? partner : player, blendSeconds);
}

ClipLoader loader(start);

constexpr Item animation(const char *name, const Pair &pair) {
    return Action(name,
                  [](const Item &item) {
                      chosen = item.context<Pair>();
                      loader.load(chosen.first);
                  })
        .with(&pair)
        .needs(needs<clipNeeds, nearbyNeeds, Entity::moveNeeds, natives::entitySetPosition, natives::pedStopTasks>);
}

void stop() {
    loader.cancel();
    animated::stopPeople();
}

constexpr Setting settings[] = {
    {"paired_begins", begins, beginner::names, beginner::me},
    {"paired_distance", distance, distanceRange},
};

constexpr Item items[] = {
    Action("Stop animation", stop).needs(needs<natives::pedStopTasks>).about("You both move normally again"),
    Choice("Who begins", begins, beginner::names).about("The one who begins does it to the other one"),
    Number("Distance", distance, distanceRange, " cm").about("How far apart you stand at the start"),
    Section("Teasing"),
    animation("Flip the hat", hatFlip),
    animation("Slap that misses", dodgedSlap),
    animation("Push the head", headPush),
    animation("Trip up", trip),
    Section("Shoving"),
    animation("Light shove", lightShove),
    animation("Shove", shove),
    animation("Hard shove", hardShove),
    animation("Shove back", shoveBack),
    animation("Shove back harder", shoveBackHarder),
    animation("Shove to the ground", shoveDown),
    Section("Fighting"),
    animation("Countered grab", counteredGrab),
    animation("Break free", breakFree),
    animation("Counter a high punch", counterHigh),
    animation("Counter a low punch", counterLow),
    animation("Sucker punch", suckerPunch),
    animation("Takedown", takedown),
    animation("Knockout punch", knockoutPunch),
    animation("Knockout uppercut", knockoutUppercut),
};

} // namespace

const Feature pairedFeature = {
    .settings = settings,
    .init = [] { loader.cancel(); },
    .frame = [] { loader.update(); },
    .stop =
        [] {
            loader.cancel();
            return true;
        },
};

const Page pairedPage = {.title = "With somebody", .items = items};
