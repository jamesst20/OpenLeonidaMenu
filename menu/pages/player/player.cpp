#include "player/player.hpp"

#include "common/common.hpp"
#include "player/moves.hpp"

using namespace ol;

namespace {

bool godMode;
bool safeFalls;
bool staysUpright;
bool keepsArmour;
bool neverWanted;
bool policeIgnores;
bool noCrimes;
bool endlessStamina;
bool endlessFocus;
bool endlessBreath;
bool staysClean;
bool invisible;
bool superJump;
bool superRun;
bool fliesFree;
int32_t runSpeed;
int32_t flySpeed;
int32_t wantedStars;

constexpr IntRange runSpeedRange = {.min = 10, .max = 60, .step = 5, .initial = 20};
constexpr IntRange flySpeedRange = {.min = 5, .max = 200, .step = 5, .initial = 25};
constexpr IntRange starRange = {.min = 0, .max = Player::mostStars, .step = 1, .initial = 0};

/* --- Not getting hurt -------------------------------------------------------------------------- */

bool isLanding;   /* after a super jump, or in a fall with "No fall damage" */
uint32_t inTheAir; /* the last frame of that */
bool isProtected; /* one switch for all reasons, so that the end of one does not undo another */
EntitySwitch protection(isProtected, [](const Entity &entity, bool on) { entity.setInvincible(on); });
bool isBraced;     /* only for a moment */
uint32_t bracedAt; /* the frame, while it lasts */
bool isSteady;     /* for one of the two reasons */
EntitySwitch upright(isSteady, [](const Entity &entity, bool on) {
    constexpr int32_t neverFallsOver = 0x419; /* a flag for the same, for the falls that the other one leaves */
    menu::natives::pedCanRagdoll.call(entity, !on);
    natives::pedSetFlag.call(entity, neverFallsOver, on);
});
EntitySwitch breath(endlessBreath, [](const Entity &entity, bool on) {
    constexpr float long_ = 100000.0F; /* seconds */
    constexpr float normal = -1.0F;
    menu::natives::pedMaxBreath.call(entity, on ? long_ : normal);
});
EntitySwitch unseen(policeIgnores, [](const Entity &entity, bool on) { menu::natives::policeIgnore.call(entity, on); });
EntitySwitch hiding(invisible, [](const Entity &entity, bool on) { entity.setVisible(!on); });

void protectLanding() {
    isLanding = true;
    inTheAir = frameNumber();
}

void watchFall(const Player &player, bool isOnFoot) {
    constexpr float fastFall = -5.0F;
    constexpr float standing = 1.4F;
    constexpr uint32_t framesAfter = 30; /* the damage comes after touching the ground */
    const bool isInTheAir = isOnFoot && player.height() > standing;
    if (isInTheAir && (isLanding || (safeFalls && player.velocity().z < fastFall))) {
        protectLanding();
    } else if (isLanding && frameNumber() - inTheAir > framesAfter) {
        isLanding = false;
    }
}

/* --- Moving ------------------------------------------------------------------------------------ */

void jumpHigh(const Player &player) {
    constexpr float standing = 1.4F;
    constexpr float jumpSpeed = 14.0F;
    if (padInput().isPressed(buttons::square) && player.height() < standing) {
        protectLanding();
        player.setVelocity(player.velocity() + Vec3{.z = jumpSpeed});
    }
}

void runFast(const Player &player) {
    constexpr float standing = 1.4F;
    constexpr int32_t moved = 40; /* of 127 */
    const Input &pad = padInput();
    const Stick stick = pad.leftStick;
    const bool isMoving = stick.x * stick.x + stick.y * stick.y > moved * moved;
    if (pad.isHeld(buttons::cross) && isMoving && player.height() < standing) {
        Vec3 velocity = player.forward().horizontal().normalized() * static_cast<float>(runSpeed);
        velocity.z = player.velocity().z;
        player.setVelocity(velocity);
    }
}

/* Flying through walls. The player or their vehicle is frozen, and this moves it. */
class FreeFlight {
  public:
    void update() {
        const Player player = Player::current();
        const Vehicle vehicle = player.vehicle();
        const Entity wanted = vehicle ? Entity(vehicle) : Entity(player);
        if (!fliesFree || Player::isTeleporting() || !player.isAlive()) {
            stop();
            return;
        }
        if (moved_ != wanted) {
            stop();
            moved_ = wanted;
            place_ = moved_.position();
            menu::natives::entityCollision.call(moved_, false, 0, 1);
        }
        if (isEvery(15)) {
            moved_.setFrozen(true);
        }
        step();
        moved_.setPosition(place_);
    }

    void stop() {
        if (moved_.handle()) {
            menu::natives::entityCollision.call(moved_, true, 0, 1);
            moved_.setFrozen(false);
            moved_.setVelocity({});
            protectLanding();
            moved_ = {};
        }
    }

  private:
    static float part(int8_t stick) {
        constexpr int32_t still = 20;
        const int32_t way = stick;
        return way > -still && way < still ? 0.0F : static_cast<float>(way) / 128.0F;
    }

    void step() {
        constexpr float fast = 4.0F;
        const Input &pad = padInput();
        const Vec3 ahead = cameraForward();
        const Vec3 side = Vec3{.x = ahead.y, .y = -ahead.x}.normalized();
        Vec3 way = (ahead * -part(pad.leftStick.y)) + (side * part(pad.leftStick.x));
        way.z += (pad.isHeld(buttons::r2) ? 1.0F : 0.0F) - (pad.isHeld(buttons::l2) ? 1.0F : 0.0F);
        const float speed = static_cast<float>(flySpeed) * (pad.isHeld(buttons::r1) ? fast : 1.0F);
        place_ += way * (speed * frameSeconds());
        place_.w = 0.0F;
    }

    Entity moved_;
    Vec3 place_;
};

FreeFlight flight;

/* --- Body --- */

/* The special ability is one of two meters of a person. */
void fillFocus(const Player &player) {
    constexpr int32_t meters = 2;
    constexpr uint32_t focusKind = 2;
    constexpr uintptr_t firstMeter = 0x70;
    constexpr uintptr_t meterFull = 0x50;
    constexpr uintptr_t meterScale = 0x54;
    constexpr uintptr_t meterKind = 0x78;
    auto *const find = menu::addresses::pedMeters.function<uintptr_t(uint32_t number)>();
    const uintptr_t object = player.object();
    const uintptr_t data = find && object != 0 ? find(memory::read<uint32_t>(object + values::entityId.get())) : 0;
    for (int32_t i = 0; data != 0 && i < meters; i++) {
        const uintptr_t meter = memory::readPointer(data + firstMeter + (static_cast<uintptr_t>(i) * sizeof(uintptr_t)));
        const float scale = meter != 0 ? memory::read<float>(meter + meterScale) : 0.0F;
        if (scale > 0.0F && memory::read<uint32_t>(meter + meterKind) == focusKind) {
            menu::natives::pedSetFocus.call(player, i, memory::read<float>(meter + meterFull) / scale);
        }
    }
}

void cleanAll(const Player &player) {
    constexpr int32_t allMarks = 17;
    menu::natives::pedCleanBlood.call(player);
    menu::natives::pedCleanMarks.call(player, allMarks, 0);
    menu::natives::pedCleanDirt.call(player);
    menu::natives::pedDry.call(player);
}

/* --- Every frame ------------------------------------------------------------------------------- */

void keepUp(const Player &player) {
    if (neverWanted && player.wantedLevel() > 0) {
        player.setWantedLevel(0);
    }
    if (keepsArmour) {
        player.refillArmour();
    }
    if (endlessStamina) {
        menu::natives::pedFillStamina.call(player, 1.0F);
    }
    if (endlessFocus) {
        fillFocus(player);
    }
    if (staysClean) {
        cleanAll(player);
    }
}

void frame() {
    constexpr uint32_t keepUpFrames = 10;
    constexpr uint32_t bracedFrames = 20;
    const Player player = Player::current();
    const bool isOnFoot = !player.vehicle();
    flight.update();
    if (!fliesFree && isOnFoot && player.isAlive()) {
        if (superJump && !isMenuOpen()) {
            jumpHigh(player);
        }
        if (superRun && !isMenuOpen()) {
            runFast(player);
        }
        moves::update(player);
    }
    watchFall(player, isOnFoot);
    isProtected = godMode || isLanding || fliesFree;
    protection.update(player);
    hiding.update(player);
    isBraced = isBraced && frameNumber() - bracedAt < bracedFrames;
    isSteady = staysUpright || isBraced;
    upright.update(player);
    breath.update(player);
    unseen.update(player);
    if (noCrimes) {
        menu::natives::crimesIgnore.call(player, true); /* the game forgets it after each frame */
    }
    if (isEvery(keepUpFrames) && player.isAlive()) {
        keepUp(player);
    }
}

void healAll() {
    const Player player = Player::current();
    player.heal();
    player.refillArmour();
}

void clean() {
    cleanAll(Player::current());
}

void applyStars() {
    if (wantedStars > 0) {
        neverWanted = false;
    }
    Player::current().setWantedLevel(wantedStars);
}

/* --- The page ---------------------------------------------------------------------------------- */

constexpr Setting settings[] = {
    {"player_god", godMode, false},
    {"player_safe_falls", safeFalls, false},
    {"player_upright", staysUpright, false},
    {"player_armour", keepsArmour, false},
    {"player_never_wanted", neverWanted, false},
    {"player_police_ignores", policeIgnores, false},
    {"player_no_crimes", noCrimes, false},
    {"player_stamina", endlessStamina, false},
    {"player_focus", endlessFocus, false},
    {"player_breath", endlessBreath, false},
    {"player_clean", staysClean, false},
    {"player_invisible", invisible, false},
    {"player_super_jump", superJump, false},
    {"player_super_run", superRun, false},
    {"player_run_speed", runSpeed, runSpeedRange},
    {"player_fly_speed", flySpeed, flySpeedRange},
};

constexpr auto cleanNeeds = listOf<menu::natives::pedCleanBlood, menu::natives::pedCleanMarks,
                                   menu::natives::pedCleanDirt, menu::natives::pedDry>;

constexpr Item items[] = {
    Section("Health"),
    Toggle("God mode", godMode).icon(icons::heart).needs(needs<Entity::invincibleNeeds>),
    Action("Heal and refill armour", healAll).needs(needs<Person::healthNeeds>),
    Toggle("Always full armour", keepsArmour)
        .about("Works while you wear armour.")
        .needs(needs<Person::armourNeeds>),
    Toggle("No fall damage", safeFalls).needs(needs<Entity::invincibleNeeds, natives::entityHeight>),
    Toggle("No ragdoll", staysUpright)
        .about("Hits, crashes and falls do not knock you over.")
        .needs(needs<menu::natives::pedCanRagdoll, natives::pedSetFlag>),
    Toggle("Endless stamina", endlessStamina).needs(needs<menu::natives::pedFillStamina>),
    Toggle("Endless focus", endlessFocus)
        .about("Keeps the special ability full.")
        .needs(needs<menu::addresses::pedMeters, menu::natives::pedSetFocus, values::entityId>),
    Toggle("Endless breath", endlessBreath).needs(needs<menu::natives::pedMaxBreath>),
    Section("Police"),
    Toggle("Never wanted", neverWanted).icon(icons::star).needs(needs<Player::wantedNeeds>),
    Number("Wanted level", wantedStars, starRange, " stars")
        .about("Press Cross to use it. Missions may set their own.")
        .onConfirm(applyStars)
        .needs(needs<Player::wantedNeeds>),
    Toggle("Crimes give no stars", noCrimes)
        .about("The stars you already have stay.")
        .needs(needs<menu::natives::crimesIgnore>),
    Toggle("Police ignore me", policeIgnores).needs(needs<menu::natives::policeIgnore>),
    Section("Moving"),
    Toggle("Fly through walls", fliesFree)
        .icon(icons::plane)
        .about("Left stick to move, R2 up, L2 down, R1 fast. Takes your vehicle along.")
        .needs(needs<natives::entityMove, natives::entityFreeze, menu::natives::entityCollision, addresses::cameraForward>),
    Number("Flying speed", flySpeed, flySpeedRange, " m/s"),
    Toggle("Super jump", superJump)
        .about("Square on foot. You land without damage.")
        .needs(needs<Entity::velocityNeeds, natives::entityHeight>),
    Toggle("Super run", superRun)
        .about("Hold Cross while you run.")
        .needs(needs<Entity::velocityNeeds, natives::entityHeight>),
    Number("Running speed", runSpeed, runSpeedRange, " m/s"),
    Submenu("More moves", movesPage).icon(icons::person).about("Jumps in the air, gliding, slow motion and more."),
    Section("Looks"),
    Toggle("Invisible", invisible).icon(icons::eye).needs(needs<natives::entityVisible>),
    Action("Clean blood, dirt and water", clean)
        .needs(needs<cleanNeeds>),
    Toggle("Always clean", staysClean).needs(needs<cleanNeeds>),
};

} // namespace

void bracePlayer() {
    isBraced = true;
    bracedAt = frameNumber();
    menu::natives::pedCanRagdoll.call(Player::current(), false);
}

const Feature playerFeature = {.settings = settings, .frame = frame};

const Page playerPage = {.title = "Player", .items = items};

void stopFlying() {
    fliesFree = false;
}
