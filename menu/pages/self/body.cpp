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

/* Leaves it to the other switches that do the same. */
void ignoreFalls(const Entity &player, bool on) {
    constexpr uint8_t fall = 10;
    if (on || !(infiniteHealth || isPlayerProtected())) {
        natives::pedDamageScale.call(player, fall, on ? 0.0F : 1.0F);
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
    {isBraced, ignoreFalls},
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

/* What the game keeps about a fall while it lasts, or 0. Nothing else listens to this event. */
uintptr_t fallOf(const Player &player) {
    constexpr uintptr_t countField = 0x44;
    constexpr uintptr_t listField = 0x48;
    constexpr uintptr_t listenerSize = 0x18;
    constexpr uintptr_t flagsField = 4;
    constexpr uintptr_t ownerField = 8;
    constexpr uint32_t fallEvent = 0x45757894;
    constexpr uint8_t isRemoved = 4;
    const uintptr_t events = dataOf(player, menu::addresses::pedEvents);
    if (!events) {
        return 0;
    }
    const auto count = memory::read<uint32_t>(events + countField);
    const auto listeners = memory::read<uintptr_t>(events + listField);
    for (uint32_t i = 0; i < count; i++) {
        const uintptr_t listener = listeners + (i * listenerSize);
        const bool isThere = (memory::read<uint8_t>(listener + flagsField) & isRemoved) == 0;
        if (isThere && memory::read<uint32_t>(listener) == fallEvent) {
            return memory::read<uintptr_t>(listener + ownerField);
        }
    }
    return 0;
}

/* How the player will land after this fall, or 0. */
uintptr_t landingAfter(uintptr_t fall) {
    constexpr uintptr_t behaviourField = 0x10;
    constexpr uintptr_t sharedField = 0x20;
    auto *const landingOf = menu::addresses::landingOf.function<uintptr_t(uintptr_t shared)>();
    const auto behaviour = memory::read<uintptr_t>(fall + behaviourField);
    const uintptr_t shared = behaviour ? memory::read<uintptr_t>(behaviour + sharedField) : 0;
    return shared != 0 && landingOf ? landingOf(shared) : 0;
}

void lower(uintptr_t field, float most) {
    if (memory::read<float>(field) > most) {
        memory::write<float>(field, most);
    }
}

/* The game remembers from which height somebody falls, at several places. Far enough below it they crash, even when
 * they cannot fall over, so it never learns of more than a small fall. */
void shortenFall(const Player &player) {
    constexpr uintptr_t startOfFall = 0xa0;
    constexpr uintptr_t lengthOfFall = 0xa4; /* down to the ground */
    constexpr uintptr_t startOfLanding = 0x24;
    constexpr uintptr_t startOfMovement = 0x6d28; /* for the animations */
    constexpr float smallFall = 2.5F;             /* metres */
    const uintptr_t fall = fallOf(player);
    if (!fall) {
        return;
    }
    const float highest = player.position().z + smallFall;
    lower(fall + startOfFall, highest);
    lower(fall + lengthOfFall, smallFall);
    if (const uintptr_t landing = landingAfter(fall)) {
        lower(landing + startOfLanding, highest);
    }
    if (const uintptr_t movement = dataOf(player, menu::addresses::pedMovement)) {
        lower(movement + startOfMovement, highest);
    }
}

/* Down to the speed at the end of a small jump, right above the ground. */
void softenFall(const Player &player, const Vec3 &velocity) {
    constexpr float middle = 1.0F;       /* of a person, in metres above the ground */
    constexpr float landingSpeed = 6.0F; /* metres per second */
    constexpr float speedPerMetre = 10.0F;
    const float speed = -velocity.z;
    const Vec3 position = player.position();
    const Vec3 end = position - Vec3{.z = middle + (speed / speedPerMetre)};
    RayEnd ground;
    if (!castRay(position, end, RayKind::Solid, player, ground) || !ground.hit) {
        return;
    }
    const float allowed = (position.z - ground.position.z - middle) * speedPerMetre;
    const float softened = allowed > landingSpeed ? allowed : landingSpeed;
    if (speed > softened) {
        player.setVelocity({.x = velocity.x, .y = velocity.y, .z = -softened});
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
    if (isBraced) {
        shortenFall(player);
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

bool isInAir(const Player &player) {
    constexpr float onGround = 1.3F; /* metres */
    return menu::natives::pedJumping.call<bool>(player) || player.height() >= onGround;
}

void landOnFeet() {
    constexpr float fallSpeed = 3.0F; /* metres per second */
    const Player player = Player::current();
    const Vec3 velocity = player.velocity();
    const bool isFalling = velocity.z < -fallSpeed;
    /* While something else moves the player, their speed does not have to show the fall. */
    if (player.vehicle() || (!isFalling && !isInAir(player))) {
        return;
    }
    if (menu::natives::pedIsDown.call<bool>(player)) {
        return; /* something knocked them over */
    }
    bracePlayer();
    if (isFalling) {
        softenFall(player, velocity);
    }
}

void cleanPlayer() {
    clean(Player::current());
}

const Feature bodyFeature = {.settings = settings, .init = [] { borrowedFocus.forget(); }, .frame = frame};

const Rows healthRows = healthItems;
const Rows cleanBodyRows = cleanBodyItems;
const Rows suicideRows = suicideItems;
