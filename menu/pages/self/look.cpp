#include "self/self.hpp"

#include "common/entity_data.hpp"
#include "self/body_sliders.hpp"
#include "self/borrowed_look.hpp"

using namespace ol;

namespace {

bool flashing;
bool thin;
bool silent;
bool crouching;
bool walksLikeOther;

void setThin(const Player &player, bool on) {
    constexpr float thickness = 0.05F;
    menu::natives::pedThickness.call(player, on ? thickness : 0.0F, on);
}

/* The game switches this off again all the time. */
void keepThin(const Player &player) {
    static bool applied;
    if (thin || applied) {
        setThin(player, thin);
        applied = thin;
    }
}

void flash(const Player &player) {
    constexpr uint32_t flashFrames = 8;
    static bool isHidden;
    if (flashing ? frameNumber() % flashFrames == 0 : isHidden) {
        isHidden = !isHidden;
        player.setVisible(!isHidden);
    }
}

/* Does what the game does when it makes somebody stand up or crouch. Returns false when they cannot now. */
bool setCrouched(const Person &person, bool on) {
    const uintptr_t movement = dataOf(person, menu::addresses::pedMovement);
    auto *const signal = menu::addresses::pedSignalCrouch.function<void(uint32_t count, uintptr_t all, bool *on)>();
    if (!movement || !signal) {
        return false;
    }
    const auto isDone = [movement, on] {
        return (memory::read<uint32_t>(movement + menu::values::movementCrouched.get()) != 0) == on;
    };
    if (isDone()) {
        return true;
    }
    const uintptr_t signals = movement + menu::values::movementSignals.get();
    const auto count = memory::read<uint32_t>(signals);
    const uintptr_t all = memory::readPointer(signals + sizeof(uintptr_t));
    if (count == 0 || !all) {
        return false;
    }
    if (const uintptr_t task = memory::readPointer(movement + menu::values::movementTask.get())) {
        memory::write<uint8_t>(task + menu::values::movementTaskEnds.get(), 1);
    }
    bool wanted = on;
    signal(count, all, &wanted);
    if (!isDone()) {
        memory::write<uint32_t>(movement + menu::values::movementWait.get(), 0);
    }
    return true;
}

/* The player stands up by themselves now and then. */
void keepCrouched(const Player &player) {
    static Person crouched;
    if (crouched.handle() && (!crouching || crouched != player)) {
        if (crouched) {
            setCrouched(crouched, false);
        }
        crouched = {};
    }
    if (crouching && player.isAlive() && !player.isAnimal() && !player.vehicle() && setCrouched(player, true)) {
        crouched = player;
    }
}

/* Lucia's and Jason's. */
constexpr uint32_t personalities[characterCount] = {0xd058819f, 0x072b3ff4};

/* Many models share several, and the game picks one of them by chance. */
uint32_t personalityOf(uint64_t model) {
    struct Nothing {
        uint32_t start = 0x10;
        uint32_t count = 0;
    };
    using Pick = uint32_t(uintptr_t info, uint32_t head, const Nothing &pieces, const Nothing &tags, const void *ped,
                          const void *, const void *outfit, uint32_t asPlayer, uint32_t given);
    auto *const pick = menu::addresses::personalityOfModel.function<Pick>();
    const uintptr_t info = modelInfo(model);
    return pick && info != 0 ? pick(info, 0, {}, {}, nullptr, nullptr, nullptr, 1, 0) : 0;
}

/* The same one as long as the model is. */
uint32_t borrowedPersonality() {
    static uint64_t model;
    static uint32_t personality;
    if (const uint64_t wanted = borrowedWalk(); wanted != model) {
        model = wanted;
        personality = wanted != 0 ? personalityOf(wanted) : 0;
    }
    return personality;
}

uint32_t wantedPersonality() {
    const int32_t character = playerCharacter();
    if (character == noCharacter) {
        return 0;
    }
    return walksLikeOther ? personalities[characterCount - 1 - character] : borrowedPersonality();
}

void walkLike(const Person &person, uint32_t personality) {
    auto *const give = menu::addresses::pedPersonality.function<void(uint32_t number, uint32_t personality)>();
    if (give && personality != 0) {
        give(memory::read<uint32_t>(person.object() + values::entityId.get()), personality);
    }
}

/* How a model walks is a part of their personality. New clothes bring the own one back. */
void keepBorrowedWalk(const Player &player) {
    constexpr uint32_t repeatFrames = 30;
    static Person walker;
    const uint32_t wanted = wantedPersonality();
    if (walker.handle() && (wanted == 0 || walker != player)) {
        if (walker) {
            walkLike(walker, personalityOf(walker.model()));
        }
        walker = {};
    }
    if (wanted != 0 && player.isAlive() && (!walker.handle() || frameNumber() % repeatFrames == 0)) {
        walkLike(player, wanted);
        walker = player;
    }
}

EntitySwitch silence(silent, [](const Entity &player, bool on) { menu::natives::pedMutePain.call(player, on); });

void frame() {
    const Player player = Player::current();
    keepThin(player);
    silence.update(player);
    flash(player);
    keepCrouched(player);
    keepBorrowedWalk(player);
}

constexpr Setting settings[] = {
    {"thin_body", thin, false},
    {"mute_pain", silent, false},
    {"walk_like_other", walksLikeOther, false},
};

constexpr Item painSoundItems[] = {
    Toggle("Mute pain sounds", silent)
        .needs(needs<menu::natives::pedMutePain>)
        .about("You make no sound when you get hurt"),
};

constexpr Item walkStyleItems[] = {
    Toggle("Stay crouched", crouching)
        .needs(needs<addresses::entityObject, menu::addresses::pedMovement, menu::addresses::pedSignalCrouch>)
        .about("You keep crouching until you switch this off"),
    Toggle("Walk like the other character", walksLikeOther)
        .needs(needs<borrowedWalkNeeds>)
        .about("Your character walks the way the other main character does"),
};

constexpr Item thinBodyItems[] = {
    Toggle("Thin body", thin)
        .needs(needs<menu::natives::pedThickness>)
        .about("You look the same but fit through narrow gaps"),
};

constexpr Item flashInvisibleItems[] = {
    Toggle("Appear and disappear", flashing)
        .foundBy("flash invisibility")
        .needs(needs<natives::entityVisible>)
        .about("You flicker several times a second"),
};

} // namespace

const Feature lookFeature = {.settings = settings, .frame = frame};

const Rows painSoundRows = painSoundItems;
const Rows walkStyleRows = walkStyleItems;
const Rows thinBodyRows = thinBodyItems;
const Rows flashInvisibleRows = flashInvisibleItems;
