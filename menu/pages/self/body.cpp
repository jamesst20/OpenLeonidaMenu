#include "self/self.hpp"

#include "common/entity_data.hpp"
#include "self/condition.hpp"

using namespace ol;

namespace {

bool infiniteHealth;
bool infiniteBreath;
bool infiniteStamina;
bool infiniteFocus;
bool focusForAll;
bool autoClean;
bool lockSweat;
int32_t sweat;        /* percent */
int32_t health = 100; /* percent, as it is now */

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

constexpr int32_t meterCount = 2;
constexpr uint32_t focusKind = 2;

/* A person has a few special meters. Gives 0 for a free place. */
uintptr_t meterOf(const Person &person, int32_t place) {
    constexpr uintptr_t firstMeter = 0x70;
    const uintptr_t meters = dataOf(person, menu::addresses::pedMeters);
    return meters ? memory::readPointer(meters + firstMeter + (static_cast<uintptr_t>(place) * sizeof(uintptr_t))) : 0;
}

uint32_t kindOfMeter(uintptr_t meter) {
    constexpr uintptr_t meterKind = 0x78;
    return meter ? memory::read<uint32_t>(meter + meterKind) : 0;
}

/* Returns false while they have no focus. */
bool refillFocus(const Player &player) {
    constexpr uintptr_t meterFull = 0x50;
    constexpr uintptr_t meterScale = 0x54;
    bool isDone = false;
    for (int32_t i = 0; i < meterCount; i++) {
        const uintptr_t meter = meterOf(player, i);
        const float scale = meter ? memory::read<float>(meter + meterScale) : 0.0F;
        if (scale > 0.0F && kindOfMeter(meter) == focusKind) {
            menu::natives::pedSetFocus.call(player, i, memory::read<float>(meter + meterFull) / scale);
            isDone = true;
        }
    }
    return isDone;
}

/* Only the two main characters come with focus. Anybody else that the player becomes borrows it. */
class BorrowedFocus {
  public:
    void update(const Player &player) {
        /* In a new body the game decides a bit later what they can use. */
        constexpr uint32_t settleFrames = 60;
        if (player != current_) {
            current_ = player;
            since_ = frameNumber();
        }
        if (person_.handle() && (!focusForAll || person_ != player)) {
            giveBack();
        }
        const bool isSettled = frameNumber() - since_ >= settleFrames;
        if (focusForAll && isSettled && player.isAlive() && !player.isAnimal() && person_ != player) {
            borrow(player);
        }
        if (isEmpty_ && person_ == player && refillFocus(player)) {
            isEmpty_ = false;
        }
    }

    void forget() {
        person_ = {};
        current_ = {};
    }

  private:
    static constexpr uint32_t kinds[meterCount] = {focusKind, 9}; /* what the main characters have, in this order */
    static constexpr uintptr_t meterValue = 0x58;
    static constexpr uint32_t usable = 1; /* a bit */

    void borrow(const Player &player) {
        /* Nobody loses a meter of their own. */
        for (int32_t i = 0; i < meterCount; i++) {
            const uint32_t kind = kindOfMeter(meterOf(player, i));
            if (kind != 0 && kind != kinds[i]) {
                return;
            }
        }
        for (int32_t i = 0; i < meterCount; i++) {
            const uintptr_t meter = meterOf(player, i);
            isBorrowed_[i] = !meter || !isUsable(meter);
            if (!meter) {
                menu::natives::pedGiveMeter.call(player, kinds[i], i);
            } else if (isBorrowed_[i]) {
                setUsable(meter, true);
            }
        }
        person_ = player;
        const uintptr_t focus = meterOf(player, 0);
        isEmpty_ = isBorrowed_[0] || memory::read<float>(focus + meterValue) <= 0.0F;
    }

    /* A meter cannot be taken away, only made useless. */
    void giveBack() {
        for (int32_t i = 0; person_ && i < meterCount; i++) {
            const uintptr_t meter = isBorrowed_[i] ? meterOf(person_, i) : 0;
            if (!meter) {
                continue;
            }
            if (menu::natives::pedMeterActive.call<bool>(person_, i)) {
                menu::natives::pedStopMeter.call(person_, i, true);
            }
            setUsable(meter, false);
        }
        person_ = {};
    }

    static bool isUsable(uintptr_t meter) {
        return (memory::read<uint8_t>(meter + menu::values::meterState.get()) & usable) != 0;
    }

    static void setUsable(uintptr_t meter, bool on) {
        const uintptr_t state = meter + menu::values::meterState.get();
        const uint32_t others = memory::read<uint8_t>(state) & ~usable;
        memory::write<uint8_t>(state, static_cast<uint8_t>(on ? others | usable : others));
    }

    Person person_;
    Person current_;
    uint32_t since_ = 0; /* they have this body */
    bool isBorrowed_[meterCount] = {};
    bool isEmpty_ = false; /* a new meter is */
};

BorrowedFocus borrowedFocus;

void healWounds(const Player &player) {
    if (player.isAlive() && player.health() < player.maxHealth()) {
        player.heal();
    }
}

int32_t healthOf(const Player &player) {
    constexpr int32_t full = 100;
    const int32_t most = player.maxHealth();
    return most > 0 ? player.health() * full / most : full;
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
    if (isMenuOpen()) {
        health = healthOf(player);
    }
    borrowedFocus.update(player);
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
constexpr IntRange healthRange = {.min = 5, .max = 100, .step = 5, .initial = 100};

const Setting settings[] = {
    {"infinite_health", infiniteHealth, false},
    {"no_ragdoll", noRagdoll, false},
    {"infinite_breath", infiniteBreath, false},
    {"infinite_stamina", infiniteStamina, false},
    {"infinite_focus", infiniteFocus, false},
    {"focus_any_model", focusForAll, false},
    {"auto_clean", autoClean, false},
    {"lock_sweat", lockSweat, false},
    {"sweat", sweat, sweatRange},
};

constexpr const OffsetId *healthNeeds = needs<Person::healthNeeds>;
constexpr const OffsetId *cleanNeeds = needs<menu::natives::pedCleanBlood, menu::natives::pedCleanDirt>;

constexpr Item healthItems[] = {
    Toggle("Infinite health", infiniteHealth)
        .needs(needs<Person::healthNeeds, natives::pedDamageScale>)
        .about("Hits do not hurt you, but still knock you over"),
    Toggle("Infinite stamina", infiniteStamina)
        .needs(needs<menu::natives::pedRestoreStamina, natives::pedSetFlag>)
        .about("You never get tired from running"),
    Toggle("Infinite focus", infiniteFocus)
        .needs(needs<addresses::entityObject, menu::addresses::pedMeters, menu::natives::pedSetFocus>)
        .about("Keeps the focus meter full"),
    Toggle("Infinite breath", infiniteBreath)
        .needs(needs<menu::natives::pedMaxBreath>)
        .about("You can stay under water as long as you want"),
    Toggle("Never fall over", noRagdoll)
        .foundBy("ragdoll")
        .needs(needs<menu::natives::pedCanRagdoll>)
        .about("You stay on your feet, whatever hits you"),
    Toggle("Focus with any character", focusForAll)
        .foundBy("model")
        .needs(needs<addresses::entityObject, menu::addresses::pedMeters, menu::natives::pedGiveMeter,
                     menu::natives::pedMeterActive, menu::natives::pedStopMeter, menu::natives::pedSetFocus>)
        .about("Everybody you play as can use focus, not only the two main characters"),
};

constexpr Item cleanBodyItems[] = {
    Number("Health", health, healthRange, "%")
        .onChange(setHealth)
        .needs(healthNeeds)
        .about("How much health you have; it changes at once"),
    Action("Clean me", cleanPlayer).needs(cleanNeeds).about("Removes blood, dirt, marks and water from you"),
    Toggle("Always clean", autoClean)
        .foundBy("auto")
        .needs(cleanNeeds)
        .about("Removes blood, dirt and water from you all the time"),
    Toggle("Lock sweat", lockSweat)
        .needs(needs<menu::natives::pedSetSweat>)
        .about("Keeps your sweat at the number below"),
    Number("Sweat", sweat, sweatRange, "%")
        .partOf(lockSweat)
        .onChange(changeSweat)
        .needs(needs<menu::natives::pedSetSweat>)
        .about("How much sweat stays on you"),
};

constexpr Item suicideItems[] = {
    Action("Suicide", [] { Player::current().setHealth(0); }).needs(healthNeeds).about("You die at once"),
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

const Feature bodyFeature = {.settings = settings, .init = [] { borrowedFocus.forget(); }, .frame = frame};

const Rows healthRows = healthItems;
const Rows cleanBodyRows = cleanBodyItems;
const Rows suicideRows = suicideItems;
