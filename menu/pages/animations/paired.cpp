#include "animations/paired.hpp"

#include "animations/clip.hpp"
#include "animations/people.hpp"
#include "common/people.hpp"
#include "self/body_sliders.hpp"

using namespace ol;

namespace {

/* --- Two-clip melee pairs -------------------------------------------------------------------- */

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

/* --- Couple & friendly synchronized scenes --------------------------------------------------- */

struct ClipPair {
    uint32_t player;
    uint32_t partner;
};

/* 1-indexed clip pairs referenced by `sceneStages` below. */
// NOLINTBEGIN(modernize-use-designated-initializers): table of clip id pairs
constexpr ClipPair clipPairs[48] = {
    {0x8ee6f4acU, 0xc849898bU}, {0xd96ac70bU, 0xdb9a9fa2U}, {0x87f6ad7bU, 0xe0b68810U}, {0x6b5a28e9U, 0x7aba1bbcU},
    {0x2a438a87U, 0xb2d69999U}, {0x83ad8247U, 0xa767a4b5U}, {0x978d0852U, 0xf2529564U}, {0x53eae626U, 0x91917454U},
    {0xc849898bU, 0x8ee6f4acU}, {0xdb9a9fa2U, 0xd96ac70bU}, {0xe0b68810U, 0x87f6ad7bU}, {0x7aba1bbcU, 0x6b5a28e9U},
    {0xb2d69999U, 0x2a438a87U}, {0xa767a4b5U, 0x83ad8247U}, {0xf2529564U, 0x978d0852U}, {0x91917454U, 0x53eae626U},
    {0x282e3256U, 0x8c4ebbffU}, {0xd10606e5U, 0x4a38fbc3U}, {0xe9dd89a2U, 0xb1ab3711U}, {0x7b32d37bU, 0xfd99bfaeU},
    {0x5d338397U, 0xd511cb79U}, {0x7d12b317U, 0x8da8ad34U}, {0xe4b49d2cU, 0xf6a617c4U}, {0x9fdaffceU, 0x526fb739U},
    {0x81d95467U, 0x9a29ba11U}, {0xe0bb75c2U, 0xaed22d0eU}, {0xc1b81b75U, 0x3c526134U}, {0x611e7aeeU, 0x2fb19608U},
    {0x8c4ebbffU, 0x282e3256U}, {0x4a38fbc3U, 0xd10606e5U}, {0xb1ab3711U, 0xe9dd89a2U}, {0xd511cb79U, 0x5d338397U},
    {0x8da8ad34U, 0x7d12b317U}, {0xaed22d0eU, 0xe0bb75c2U}, {0x3c526134U, 0xc1b81b75U}, {0x2fb19608U, 0x611e7aeeU},
    {0xf6a617c4U, 0xe4b49d2cU}, {0x526fb739U, 0x9fdaffceU}, {0x9a29ba11U, 0x81d95467U}, {0xefc0161fU, 0x73835fc2U},
    {0x51207536U, 0x6ec287eaU}, {0x2e08c51aU, 0xa9109134U}, {0x7456f352U, 0x9fb7cf61U}, {0x6ec287eaU, 0x51207536U},
    {0x9fb7cf61U, 0x7456f352U}, {0xa9109134U, 0x2e08c51aU}, {0x73835fc2U, 0xefc0161fU}, {0xfd99bfaeU, 0x7b32d37bU},
};
// NOLINTEND(modernize-use-designated-initializers)

/* Packed stages: low 6 bits = 1-based index into `clipPairs` (0 = end), upper 10 bits = blend-in in 1/30 s.
 * Indexed by [scene][role: 0=male-lead, 1=female-lead][direction: 0=back, 1=left, 2=right, 3=front][stage]. */
constexpr uint16_t sceneStages[10][2][4][4] = {
    {
        {
            {0x0501, 0x0002, 0x0000, 0x0000},
            {0x0503, 0x0004, 0x0000, 0x0000},
            {0x0505, 0x0006, 0x0000, 0x0000},
            {0x0507, 0x0008, 0x0000, 0x0000},
        },
        {
            {0x0509, 0x000a, 0x0000, 0x0000},
            {0x050b, 0x000c, 0x0000, 0x0000},
            {0x050d, 0x000e, 0x0000, 0x0000},
            {0x050f, 0x0010, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0501, 0x0002, 0x0000, 0x0000},
            {0x0503, 0x0004, 0x0000, 0x0000},
            {0x0505, 0x0006, 0x0000, 0x0000},
            {0x0507, 0x0008, 0x0000, 0x0000},
        },
        {
            {0x0649, 0x000a, 0x0000, 0x0000},
            {0x064b, 0x000c, 0x0000, 0x0000},
            {0x064d, 0x000e, 0x0000, 0x0000},
            {0x064f, 0x0010, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0501, 0x0002, 0x0000, 0x0000},
            {0x0783, 0x0004, 0x0000, 0x0000},
            {0x0785, 0x0006, 0x0000, 0x0000},
            {0x0787, 0x0008, 0x0000, 0x0000},
        },
        {
            {0x0509, 0x000a, 0x0000, 0x0000},
            {0x050b, 0x000c, 0x0000, 0x0000},
            {0x050d, 0x000e, 0x0000, 0x0000},
            {0x050f, 0x0010, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0501, 0x0017, 0x0458, 0x0019},
            {0x0505, 0x0014, 0x0455, 0x0016},
            {0x0503, 0x001a, 0x079b, 0x001c},
            {0x0507, 0x0011, 0x0452, 0x0013},
        },
        {
            {0x05c9, 0x0025, 0x0526, 0x0027},
            {0x050b, 0x0022, 0x0523, 0x0024},
            {0x050d, 0x0030, 0x0520, 0x0021},
            {0x050f, 0x001d, 0x051e, 0x001f},
        },
    },
    {
        {
            {0x0501, 0x0002, 0x0000, 0x0000},
            {0x0503, 0x0004, 0x0000, 0x0000},
            {0x0505, 0x0006, 0x0000, 0x0000},
            {0x0507, 0x0008, 0x0000, 0x0000},
        },
        {
            {0x0509, 0x000a, 0x0000, 0x0000},
            {0x050b, 0x000c, 0x0000, 0x0000},
            {0x050d, 0x000e, 0x0000, 0x0000},
            {0x050f, 0x0010, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0501, 0x0002, 0x0000, 0x0000},
            {0x0643, 0x0004, 0x0000, 0x0000},
            {0x0645, 0x0006, 0x0000, 0x0000},
            {0x0647, 0x0008, 0x0000, 0x0000},
        },
        {
            {0x0509, 0x000a, 0x0000, 0x0000},
            {0x050b, 0x000c, 0x0000, 0x0000},
            {0x050d, 0x000e, 0x0000, 0x0000},
            {0x050f, 0x0010, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0701, 0x0000, 0x0000, 0x0000},
            {0x07c3, 0x0000, 0x0000, 0x0000},
            {0x0605, 0x0000, 0x0000, 0x0000},
            {0x0407, 0x0000, 0x0000, 0x0000},
        },
        {
            {0x0309, 0x0000, 0x0000, 0x0000},
            {0x064b, 0x0000, 0x0000, 0x0000},
            {0x048d, 0x0000, 0x0000, 0x0000},
            {0x03cf, 0x0000, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0581, 0x0002, 0x0000, 0x0000},
            {0x0503, 0x0004, 0x0000, 0x0000},
            {0x0505, 0x0006, 0x0000, 0x0000},
            {0x0287, 0x0008, 0x0000, 0x0000},
        },
        {
            {0x0649, 0x000a, 0x0000, 0x0000},
            {0x050b, 0x000c, 0x0000, 0x0000},
            {0x028d, 0x000e, 0x0000, 0x0000},
            {0x028f, 0x0010, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0668, 0x0000, 0x0000, 0x0000},
            {0x056b, 0x0000, 0x0000, 0x0000},
            {0x06ea, 0x0000, 0x0000, 0x0000},
            {0x0529, 0x0000, 0x0000, 0x0000},
        },
        {
            {0x050f, 0x0000, 0x0000, 0x0000},
            {0x050d, 0x0000, 0x0000, 0x0000},
            {0x050b, 0x0000, 0x0000, 0x0000},
            {0x0509, 0x0000, 0x0000, 0x0000},
        },
    },
    {
        {
            {0x0781, 0x0002, 0x0000, 0x0000},
            {0x0783, 0x0004, 0x0000, 0x0000},
            {0x0785, 0x0006, 0x0000, 0x0000},
            {0x0787, 0x0008, 0x0000, 0x0000},
        },
        {
            {0x052f, 0x0027, 0x0000, 0x0000},
            {0x052d, 0x0024, 0x0000, 0x0000},
            {0x052e, 0x0021, 0x0000, 0x0000},
            {0x052c, 0x001f, 0x0000, 0x0000},
        },
    },
};

struct CoupleScene {
    int32_t index;
    uint32_t maleDict;
    uint32_t femaleDict;
};

constexpr CoupleScene fistBump = {.index = 0, .maleDict = 0xbe04bb44U, .femaleDict = 0xda538ed9U};
constexpr CoupleScene hug = {.index = 1, .maleDict = 0x9c795877U, .femaleDict = 0xcea37259U};
constexpr CoupleScene supportiveHug = {.index = 2, .maleDict = 0xa623a10aU, .femaleDict = 0xbd613032U};
constexpr CoupleScene holdClose = {.index = 3, .maleDict = 0xe6a70ef0U, .femaleDict = 0x693034abU};
constexpr CoupleScene kiss = {.index = 4, .maleDict = 0x4bce02bfU, .femaleDict = 0xf2690e24U};
constexpr CoupleScene passionateKiss = {.index = 5, .maleDict = 0x1c7de8bbU, .femaleDict = 0xc577a417U};
constexpr CoupleScene cheersDrink = {.index = 6, .maleDict = 0x3747f6a8U, .femaleDict = 0xf5457ab2U};
constexpr CoupleScene celebrate = {.index = 7, .maleDict = 0xe5357fcdU, .femaleDict = 0xa89981e6U};
constexpr CoupleScene danceTogether = {.index = 8, .maleDict = 0xddf6f5c7U, .femaleDict = 0xac836197U};
constexpr CoupleScene playful = {.index = 9, .maleDict = 0x3ed92a89U, .femaleDict = 0x2d560a19U};

constexpr uint32_t stageClipMask = 0x3fU;

class ActiveScene {
  public:
    void play(const Person &player, const Person &partner, const CoupleScene &scene, int32_t role, uint32_t dict) {
        Vec3 forward = partner.forward().horizontal();
        const float length = forward.horizontalLength();
        if (length > 0.001F) {
            forward = forward * (1.0F / length);
        } else {
            forward = {.x = 0.0F, .y = 1.0F, .z = 0.0F};
        }
        if (scene.index == danceTogether.index && role == 1) {
            forward = {.x = -forward.x, .y = -forward.y, .z = 0.0F};
        }

        const Vec3 delta = player.position() - partner.position();
        const float dotForward = (delta.x * forward.x) + (delta.y * forward.y);
        const float dotRight = (delta.x * forward.y) - (delta.y * forward.x);
        int32_t direction = 0;
        if (__builtin_fabsf(dotForward) >= __builtin_fabsf(dotRight)) {
            direction = dotForward >= 0.0F ? 3 : 0;
        } else {
            direction = dotRight >= 0.0F ? 2 : 1;
        }

        const int32_t partnerChar = characterOf(partner.model());
        float groundOffset = 1.0F;
        if (partnerChar == 0) {
            groundOffset = 0.942F;
        } else if (partnerChar == 1) {
            groundOffset = 1.027F;
        }
        const Vec3 partnerPos = partner.position();

        player_ = player;
        partner_ = partner;
        dict_ = dict;
        anchor_ = {.x = partnerPos.x, .y = partnerPos.y, .z = partnerPos.z - groundOffset};
        yaw_ = headingOf(forward.x, forward.y);
        for (int32_t i = 0; i < 4; i++) {
            stages_[i] = sceneStages[scene.index][role][direction][i];
        }
        stage_ = 0;
        lastProgress_ = 0.0F;
        active_ = playCurrentStage();
    }

    void update() {
        constexpr float nearEnd = 0.99F;
        if (!active_) {
            return;
        }
        if (!player_ || !partner_ || !hasNextStage()) {
            active_ = false;
            return;
        }
        if (!menu::natives::animationProgress.isKnown()) {
            active_ = false;
            return;
        }
        const uint32_t clipIndex = (stages_[stage_] & stageClipMask) - 1U;
        const Clip playerClip = {.file = dict_, .name = clipPairs[clipIndex].player};
        const float progress = playerClip.progress(player_);
        if (progress <= 0.0F && lastProgress_ > 0.0F) {
            stop();
            return;
        }
        if (progress >= nearEnd && (progress + (progress - lastProgress_) >= 1.0F || progress == lastProgress_)) {
            stage_++;
            lastProgress_ = 0.0F;
            active_ = playCurrentStage();
            return;
        }
        lastProgress_ = progress;
    }

    void clear() { active_ = false; }

    void stop() {
        active_ = false;
        animated::stopPair();
    }

  private:
    [[nodiscard]] bool hasNextStage() const { return stage_ + 1 < 4 && (stages_[stage_ + 1] & stageClipMask) != 0; }

    bool playCurrentStage() const {
        if (stage_ >= 4) {
            return false;
        }
        const uint16_t packed = stages_[stage_];
        const uint32_t entry = packed & stageClipMask;
        if (entry == 0 || entry > count(clipPairs)) {
            return false;
        }
        const float blendIn = static_cast<float>(packed >> 6U) / 30.0F;
        const ClipPair &pair = clipPairs[entry - 1U];
        const bool more = hasNextStage();
        const Clip playerClip = {.file = dict_, .name = pair.player};
        const Clip partnerClip = {.file = dict_, .name = pair.partner};
        playerClip.playAnchored(player_, anchor_, yaw_, blendIn, more);
        partnerClip.playAnchored(partner_, anchor_, yaw_, blendIn, more);
        return more;
    }

    Person player_;
    Person partner_;
    uint32_t dict_ = 0;
    Vec3 anchor_;
    float yaw_ = 0.0F;
    uint16_t stages_[4] = {};
    int32_t stage_ = 0;
    float lastProgress_ = 0.0F;
    bool active_ = false;
};

ActiveScene activeScene;

namespace beginner {

constexpr int32_t me = 0;
constexpr const char *names[] = {"Me", "The other one", nullptr};

} // namespace beginner

constexpr IntRange distanceRange = {.min = 50, .max = 200, .step = 10, .initial = 100};

int32_t begins;
int32_t distance; /* centimetres */
Pair chosen;
CoupleScene chosenScene;
int32_t chosenRole;
uint32_t chosenDict;
bool loadingScene;

/* Puts the partner in front of the player, face to face, and starts both clips in the same frame. */
void startMelee() {
    constexpr float blendSeconds = 0.25F;
    const List<const Person> people = animated::readyPair();
    if (people.size() != 2) {
        showProblem("Stand near somebody who is on foot too.");
        return;
    }
    const Person &player = people[0];
    const Person &partner = people[1];
    const Vec3 ahead = player.forward().horizontal() * (static_cast<float>(distance) / 100.0F);
    if (!player.canMoveBy(ahead)) {
        showProblem("There is no room in front of you.");
        return;
    }
    natives::entitySetPosition.call(partner, player.position() + ahead, headingOf(-ahead.x, -ahead.y), 0, 0, 0, 0);
    const bool isMine = begins == beginner::me;
    chosen.first.play(isMine ? player : partner, blendSeconds);
    chosen.second.play(isMine ? partner : player, blendSeconds);
}

void startCouple() {
    const Person preferred = menu::natives::partnerPed.isKnown() ? menu::natives::partnerPed.call<Person>() : Person();
    const List<const Person> people = animated::readyPairWith(preferred);
    if (people.size() != 2) {
        showProblem("Stand near your partner or somebody who is on foot too.");
        return;
    }
    activeScene.play(people[0], people[1], chosenScene, chosenRole, chosenDict);
}

void start() {
    activeScene.clear();
    if (loadingScene) {
        startCouple();
    } else {
        startMelee();
    }
}

ClipLoader loader(start);

void chooseScene(const Item &item) {
    const auto &scene = item.context<CoupleScene>();
    const bool isFemale = sexOf(Player::current()) == Sex::Female;
    chosenScene = scene;
    chosenRole = isFemale ? 1 : 0;
    chosenDict = isFemale ? scene.femaleDict : scene.maleDict;
    loadingScene = true;
    loader.load({.file = chosenDict, .name = 0});
}

constexpr const OffsetId *coupleNeeds = needs<clipNeeds, nearbyNeeds, natives::pedStopTasks>;

constexpr Item coupleAnimation(const char *name, const CoupleScene &scene) {
    return Action(name, chooseScene).with(&scene).needs(coupleNeeds);
}

constexpr Item animation(const char *name, const Pair &pair) {
    return Action(name,
                  [](const Item &item) {
                      chosen = item.context<Pair>();
                      loadingScene = false;
                      loader.load(chosen.first);
                  })
        .with(&pair)
        .needs(needs<clipNeeds, nearbyNeeds, Entity::moveNeeds, natives::entitySetPosition, natives::pedStopTasks>);
}

void stop() {
    loader.cancel();
    activeScene.stop();
}

constexpr Setting settings[] = {
    {"paired_begins", begins, beginner::names, beginner::me},
    {"paired_distance", distance, distanceRange},
};

constexpr Item coupleItems[] = {
    Action("Stop animation", stop).needs(needs<natives::pedStopTasks>).about("You both move normally again"),
    coupleAnimation("Kiss", kiss),
    coupleAnimation("Passionate kiss", passionateKiss),
    coupleAnimation("Hug", hug),
    coupleAnimation("Supportive hug", supportiveHug),
    coupleAnimation("Hold close", holdClose),
    coupleAnimation("Dance together", danceTogether),
    coupleAnimation("Playful", playful),
    coupleAnimation("Fist bump", fistBump),
    coupleAnimation("Cheers (drink)", cheersDrink),
    coupleAnimation("Celebrate", celebrate),
};

constexpr Item items[] = {
    Action("Stop animation", stop).needs(needs<natives::pedStopTasks>).about("You both move normally again"),
    Section("Couple & friendly"),
    coupleAnimation("Kiss", kiss),
    coupleAnimation("Passionate kiss", passionateKiss),
    coupleAnimation("Hug", hug),
    coupleAnimation("Supportive hug", supportiveHug),
    coupleAnimation("Hold close", holdClose),
    coupleAnimation("Dance together", danceTogether),
    coupleAnimation("Playful", playful),
    coupleAnimation("Fist bump", fistBump),
    coupleAnimation("Cheers (drink)", cheersDrink),
    coupleAnimation("Celebrate", celebrate),
    Section("Melee setup"),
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
    .init =
        [] {
            loader.cancel();
            activeScene.clear();
        },
    .frame =
        [] {
            loader.update();
            activeScene.update();
        },
    .stop =
        [] {
            loader.cancel();
            activeScene.clear();
            return true;
        },
};

const Page pairedPage = {.title = "With somebody", .items = items};
const Page couplePairedPage = {.title = "With a partner", .items = coupleItems};
