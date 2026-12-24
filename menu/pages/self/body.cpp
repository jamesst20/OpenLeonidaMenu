#include "self/self.hpp"

#include "self/condition.hpp"

using namespace ol;

namespace {

bool infiniteHealth;
bool infiniteBreath;
bool infiniteStamina;
bool infiniteFocus;
bool autoClean;
bool lockSweat;
int32_t sweat;       /* percent */
int32_t health = 50; /* percent */

bool isBraced;
uint32_t bracedAt; /* the frame, while it lasts */
bool isSteady;

/* --- Switches -------------------------------------------------------------------------------- */

void blockDamage(const Entity &player, bool on) {
    constexpr uint8_t damageKinds[] = {7, 10, 17};
    for (const uint8_t kind : damageKinds) {
        natives::pedDamageScale.call(player, kind, on ? 0.0F : 1.0F);
    }
}

void extendBreath(const Entity &player, bool on) {
    constexpr float extended = 100000.0F; /* seconds */
    constexpr float normal = -1.0F;
    menu::natives::pedMaxBreath.call(player, on ? extended : normal);
}

void setTireless(const Entity &player, bool on) {
    constexpr int32_t tirelessFlag = 0x21c;
    natives::pedSetFlag.call(player, tirelessFlag, on);
}

/* Stamina cannot be refilled while the flag is set. */
void refillStamina(const Entity &player, bool on) {
    setTireless(player, false);
    if (on) {
        menu::natives::pedRestoreStamina.call(player, 1.0F);
        setTireless(player, true);
    }
}

void setSweat(const Entity &player, bool on) {
    constexpr float decidedByGame = -1.0F;
    menu::natives::pedSetSweat.call(player, on ? static_cast<float>(sweat) / 100.0F : decidedByGame);
}

EntitySwitch switches[] = {
    {infiniteHealth, blockDamage},
    {isSteady, [](const Entity &player, bool on) { menu::natives::pedCanRagdoll.call(player, !on); }},
    {infiniteBreath, extendBreath},
    {infiniteStamina, refillStamina},
    {lockSweat, setSweat},
};

/* --- In every frame -------------------------------------------------------------------------- */

/* A person has a few special meters. This looks for the one for focus. */
void refillFocus(const Player &player) {
    constexpr uint32_t meterCount = 2;
    constexpr uintptr_t firstMeter = 0x70;
    constexpr uintptr_t meterFull = 0x50;
    constexpr uintptr_t meterScale = 0x54;
    constexpr uintptr_t meterKind = 0x78;
    constexpr uint32_t focusKind = 2;
    const uintptr_t object = player.object();
    auto *const metersOf = menu::addresses::pedMeters.function<uintptr_t(uint32_t number)>();
    if (!object || !metersOf) {
        return;
    }
    const uintptr_t meters = metersOf(memory::read<uint32_t>(object + ol::values::entityId.get()));
    for (uint32_t i = 0; meters && i < meterCount; i++) {
        const uintptr_t meter = memory::readPointer(meters + firstMeter + (i * sizeof(uintptr_t)));
        const float scale = meter ? memory::read<float>(meter + meterScale) : 0.0F;
        if (scale > 0.0F && memory::read<uint32_t>(meter + meterKind) == focusKind) {
            menu::natives::pedSetFocus.call(player, i, memory::read<float>(meter + meterFull) / scale);
        }
    }
}

void healWounds(const Player &player) {
    if (player.isAlive() && player.health() < player.maxHealth()) {
        player.heal();
    }
}

void clean(const Player &player) {
    constexpr int32_t allMarks = 17;
    menu::natives::pedCleanBlood.call(player);
    menu::natives::pedCleanMarks.call(player, allMarks, 0);
    menu::natives::pedCleanDirt.call(player);
    menu::natives::pedDry.call(player);
}

void frame() {
    constexpr uint32_t cleanFrames = 60;
    constexpr uint32_t bracedFrames = 20;
    const Player player = Player::current();
    isBraced = isBraced && frameNumber() - bracedAt < bracedFrames;
    isSteady = noRagdoll || isBraced;
    for (EntitySwitch &each : switches) {
        each.update(player);
    }
    if (infiniteHealth) {
        healWounds(player);
    }
    if (infiniteFocus) {
        refillFocus(player);
    }
    if (autoClean && frameNumber() % cleanFrames == 0) {
        clean(player);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

void setHealth() {
    const Player player = Player::current();
    player.setHealth(player.maxHealth() * health / 100);
}

void changeSweat() {
    lockSweat = true;
    setSweat(Player::current(), true);
}

constexpr IntRange sweatRange = {.min = 0, .max = 100, .step = 10, .initial = 0};
constexpr IntRange healthRange = {.min = 5, .max = 100, .step = 5, .initial = 50};

const Setting settings[] = {
    {"infinite_health", infiniteHealth, false}, {"no_ragdoll", noRagdoll, false},
    {"infinite_breath", infiniteBreath, false}, {"infinite_stamina", infiniteStamina, false},
    {"infinite_focus", infiniteFocus, false},   {"auto_clean", autoClean, false},
    {"lock_sweat", lockSweat, false},           {"sweat", sweat, sweatRange},
};

constexpr const OffsetId *healthNeeds = needs<Person::healthNeeds>;
constexpr const OffsetId *cleanNeeds = needs<menu::natives::pedCleanBlood, menu::natives::pedCleanDirt>;

constexpr Item items[] = {
    Section("Health"),
    Toggle("Infinite health (ragdoll)", infiniteHealth).needs(needs<Person::healthNeeds, natives::pedDamageScale>),
    Toggle("No ragdoll", noRagdoll).needs(needs<menu::natives::pedCanRagdoll>),
    Toggle("Infinite breath", infiniteBreath).needs(needs<menu::natives::pedMaxBreath>),
    Number("Health (%)", health, healthRange),
    Action("Set health", setHealth).needs(healthNeeds),
    Action("Suicide", [] { Player::current().setHealth(0); }).needs(healthNeeds),
    Section("Stamina"),
    Toggle("Infinite stamina", infiniteStamina).needs(needs<menu::natives::pedRestoreStamina, natives::pedSetFlag>),
    Toggle("Infinite focus", infiniteFocus)
        .needs(needs<addresses::entityObject, menu::addresses::pedMeters, menu::natives::pedSetFocus>),
    Section("Body"),
    Action("Clean player", cleanPlayer).needs(cleanNeeds),
    Toggle("Auto-clean", autoClean).needs(cleanNeeds),
    Toggle("Lock sweat", lockSweat).needs(needs<menu::natives::pedSetSweat>),
    Number("Sweat (%)", sweat, sweatRange).onChange(changeSweat).needs(needs<menu::natives::pedSetSweat>),
    Submenu("Wet, wounded, on fire", conditionPage),
    Submenu("Hunger and thirst", hungerPage),
};

} // namespace

bool noRagdoll;

void bracePlayer() {
    isBraced = true;
    bracedAt = frameNumber();
    menu::natives::pedCanRagdoll.call(Player::current(), false);
}

void cleanPlayer() {
    clean(Player::current());
}

const Feature bodyFeature = {.settings = settings, .frame = frame};

const Page bodyPage = {.title = "Health & body", .items = items};
