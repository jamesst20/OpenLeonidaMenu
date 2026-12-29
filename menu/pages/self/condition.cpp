#include "self/condition.hpp"

#include "self/self.hpp"

using namespace ol;

namespace {

/* --- Wet clothes ----------------------------------------------------------------------------- */

constexpr const char *wetNames[] = {"Off", "Up to the knees", "Up to the waist", "Up to the chest", "Soaked", nullptr};
constexpr float wetHeights[] = {0.5F, 1.0F, 1.5F, 1.99F}; /* metres */
static_assert(count(wetNames) == count(wetHeights) + 2, "one name for each height");

int32_t wet;

/* They dry by themselves, so this makes them wet again and again. */
void keepWet(const Player &player) {
    constexpr uint32_t wetFrames = 60;
    static int32_t applied;
    static Player soaked;
    if (wet == 0) {
        if (applied != 0) {
            menu::natives::pedDry.call(soaked);
        }
        applied = 0;
        return;
    }
    if (applied == wet && frameNumber() % wetFrames != 0) {
        return;
    }
    if (applied > wet) {
        menu::natives::pedDry.call(player);
    }
    menu::natives::pedWetHeight.call(player, wetHeights[wet - 1]);
    menu::natives::pedWet.call(player, 1.0F);
    applied = wet;
    soaked = player;
}

/* --- On fire --------------------------------------------------------------------------------- */

bool burning;

void setFireproof(const Entity &player, bool on) {
    constexpr int32_t fire = 8; /* a kind of damage */
    natives::pedDamageScale.call(player, fire, on ? 0.0F : 1.0F);
}

/* A burning player would set their vehicle on fire, and water puts them out. */
bool canBurn(const Player &player) {
    return player.isAlive() && !player.vehicle() && !menu::natives::pedSwimming.call<bool>(player);
}

/* Who is fireproof does not catch fire, so the protection starts once they burn. */
void burn(const Entity &entity, bool on) {
    const Player player(entity.handle());
    const bool isOnFire = menu::natives::entityBurning.call<bool>(player);
    const bool shouldBurn = on && canBurn(player);
    setFireproof(player, shouldBurn && isOnFire);
    if (shouldBurn && !isOnFire) {
        menu::natives::entityBurn.call(player, 1.0F, 0, 0);
    } else if (!shouldBurn && isOnFire) {
        menu::natives::entityStopBurning.call(player, 0.0F, 0, 0);
    }
}

EntitySwitch fire(burning, burn);

void explainGodMode() {
    if (burning && isPlayerProtected()) {
        showProblem("You do not burn while god mode is on.");
    }
}

/* --- Wounds and dirt ------------------------------------------------------------------------- */

/* The game's hash table of the wounds, bruises and stains that it can put on a person. They have no names. */
class MarkTable {
  public:
    MarkTable()
        : buckets_(memory::readPointer(menu::addresses::pedMarkSets.get())),
          bucketCount_(buckets_ ? memory::read<uint32_t>(menu::addresses::pedMarkSets.get() + 8) : 0) {}

    [[nodiscard]] int32_t size() const {
        int32_t found = 0;
        visit([&](uint32_t /*name*/) {
            found++;
            return false;
        });
        return found;
    }

    /* The hash of one of them, or 0. */
    [[nodiscard]] uint32_t at(int32_t index) const {
        uint32_t found = 0;
        visit([&](uint32_t name) {
            found = name;
            return index-- == 0;
        });
        return index < 0 ? found : 0;
    }

  private:
    /* Until `visitor` returns true. */
    template <typename Visitor> void visit(Visitor visitor) const {
        constexpr uint32_t mostBuckets = 0x10000;
        constexpr uintptr_t nextNode = 0x10;
        for (uint32_t i = 0; i < bucketCount_ && bucketCount_ <= mostBuckets; i++) {
            uintptr_t node = memory::readPointer(buckets_ + (i * sizeof(uintptr_t)));
            while (node) {
                if (visitor(memory::read<uint32_t>(node))) {
                    return;
                }
                node = memory::readPointer(node + nextNode);
            }
        }
    }

    uintptr_t buckets_;
    uint32_t bucketCount_;
};

int32_t mark = 1;
IntRange markRange = {.min = 1, .max = 1, .step = 1, .initial = 1};

void putMark() {
    if (const uint32_t name = MarkTable().at(mark - 1)) {
        menu::natives::pedMark.call(Player::current(), name, 0.0F, 1.0F);
    }
}

void putAnyMark() {
    mark = 1 + randomBelow(markRange.max);
    putMark();
}

void countMarks(const Page & /*page*/) {
    const int32_t size = MarkTable().size();
    markRange.max = size > 0 ? size : 1;
}

/* --- The page -------------------------------------------------------------------------------- */

void frame() {
    const Player player = Player::current();
    if (!player) {
        return;
    }
    keepWet(player);
    fire.update(player);
}

constexpr Setting settings[] = {
    {"wet_clothes", wet, wetNames, 0},
};

constexpr const OffsetId *markNeeds = needs<menu::natives::pedMark, menu::addresses::pedMarkSets>;

constexpr Item items[] = {
    Toggle("On fire, without harm", burning)
        .onChange(explainGodMode)
        .needs(needs<menu::natives::entityBurn, menu::natives::entityStopBurning, menu::natives::entityBurning,
                     menu::natives::pedSwimming, natives::pedDamageScale>)
        .about("Does not work in water, in a vehicle or with god mode"),
    Choice("Wet clothes", wet, wetNames)
        .needs(needs<menu::natives::pedWet, menu::natives::pedWetHeight, menu::natives::pedDry>)
        .about("How far up your clothes stay wet; Off dries them"),
    Section("Wounds and dirt"),
    Number("Kind (X puts it on)", mark, markRange)
        .onConfirm(putMark)
        .needs(markNeeds)
        .about("Every number is another wound, bruise or stain"),
    Action("Any kind", putAnyMark).needs(markNeeds).about("Puts on a random wound, bruise or stain"),
    Action("Clean player", cleanPlayer)
        .needs(needs<menu::natives::pedCleanBlood, menu::natives::pedCleanDirt>)
        .about("Removes blood, dirt, marks and water from you"),
};

} // namespace

const Feature conditionFeature = {.settings = settings, .frame = frame};

const Page conditionPage = {
    .title = "Wet, wounded, on fire",
    .items = items,
    .opened = countMarks,
    .hasFixedRows = true,
};
