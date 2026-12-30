#include "adult/npc_actions.hpp"

#include "adult/adult.hpp"
#include "animations/clip.hpp"
#include "common/fixed_list.hpp"
#include "common/game_lock.hpp"
#include "common/people.hpp"
#include "self/wardrobe.hpp"

#include "ol/script.hpp"

using namespace ol;

namespace {

enum class PromptKind : uint8_t { TakeClothes, Ignite, Undress };

/* Each in-world prompt: the game's verb hash, label, gesture clip, and clip-progress trigger/finish fractions. */
struct PromptAction {
    uint32_t verb;
    const char *label;
    PromptKind kind;
    uint32_t femaleDict;
    uint32_t maleDict;
    uint32_t clip;
    float triggerProgress;
    float endProgress;
    float fallbackTriggerSeconds;
    float maxSeconds;
};

constexpr PromptAction actions[3] = {
    {
        .verb = 0x8c955209U,
        .label = "Take their clothes",
        .kind = PromptKind::TakeClothes,
        .femaleDict = 0x6b4db6f4U,
        .maleDict = 0x8880c1e7U,
        .clip = textKeyOf("base"),
        .triggerProgress = 0.55F,
        .endProgress = 0.90F,
        .fallbackTriggerSeconds = 1.1F,
        .maxSeconds = 2.0F,
    },
    {
        .verb = 0xa5a66c8fU,
        .label = "Set on fire",
        .kind = PromptKind::Ignite,
        .femaleDict = 0x2cdabc6dU,
        .maleDict = 0x2cdabc6dU,
        .clip = 0xda8f5f53U,
        .triggerProgress = 0.25F,
        .endProgress = 0.85F,
        .fallbackTriggerSeconds = 0.5F,
        .maxSeconds = 2.0F,
    },
    {
        .verb = 0x40a687abU,
        .label = "Undress",
        .kind = PromptKind::Undress,
        .femaleDict = 0x6b4db6f4U,
        .maleDict = 0x8880c1e7U,
        .clip = textKeyOf("base"),
        .triggerProgress = 0.45F,
        .endProgress = 0.85F,
        .fallbackTriggerSeconds = 0.9F,
        .maxSeconds = 1.6F,
    },
};

/* What interaction_option_text reads: *(arg + 0x18) -> vtable[8](self, form) -> const char *. */
struct LabelObject {
    struct Impl {
        using Format = const char *(*)(const Impl *self, int32_t form);
        const Format *vtable;
        const char *text;
    };

    uint64_t reserved[3] = {};
    const Impl *impl;
    Impl storage;

    explicit LabelObject(const char *label) : impl(&storage), storage{.vtable = vtable(), .text = label} {}

    static const Impl::Format *vtable() {
        static const Impl::Format methods[9] = {
            nullptr, nullptr, nullptr,
            nullptr, nullptr, nullptr,
            nullptr, nullptr, [](const Impl *self, int32_t /*form*/) { return self->text; },
        };
        return methods;
    }
};

static_assert(offsetof(LabelObject, impl) == 24, "must match interaction_option_text");

bool isHandleSet(uint32_t handle) {
    return handle != 0 && handle != 0xffffffffU;
}

/* --- Clothes transfer ------------------------------------------------------------------------ */

MadeFor playerFit(const Person &player) {
    switch (sexOf(player)) {
    case Sex::Female:
        return MadeFor::Women;
    case Sex::Male:
        return MadeFor::Men;
    case Sex::Unknown:
        return player.clothes().madeFor();
    }
}

int32_t matchingGarments(const Person &from, const Person &to, List<ClothesPiece> out) {
    static ClothesPiece worn[mostClothesOnPerson];
    const MadeFor fit = playerFit(to);
    int32_t used = 0;
    for (const ClothesPiece &piece : from.clothes().garments(worn)) {
        const bool fits = piece.madeFor == MadeFor::Anyone || fit == MadeFor::Anyone || piece.madeFor == fit;
        if (fits && used < out.size()) {
            out[used++] = piece;
        }
    }
    return used;
}

bool canTakeClothesFrom(const Person &ped) {
    static ClothesPiece room[mostClothesOnPerson];
    const Player player = Player::current();
    return player && matchingGarments(ped, player, room) > 0;
}

bool alreadyWearsAll(const Person &player, List<const ClothesPiece> wanted) {
    static ClothesPiece currentRoom[mostClothesOnPerson];
    const List<ClothesPiece> worn = player.clothes().garments(currentRoom);
    for (const ClothesPiece &piece : wanted) {
        bool found = false;
        for (const ClothesPiece &each : worn) {
            if (each.id == piece.id) {
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

/* After taking someone's clothes, strips them once the player's own outfit swap finishes. */
class FollowUpStrip {
  public:
    void schedule(const Person &ped) {
        target_ = ped;
        elapsed_ = 0.0F;
    }

    void update() {
        constexpr float timeoutSeconds = 8.0F;
        if (!target_) {
            return;
        }
        elapsed_ += frameSeconds();
        if (!npcActionsEnabled || !target_.isOut() || elapsed_ > timeoutSeconds) {
            target_ = {};
            return;
        }
        if (Clothes::isChanging()) {
            return;
        }
        const Person ped = target_;
        target_ = {};
        adult::beginStripBatch();
        adult::stripEntity(ped, true);
        adult::finishStripBatch();
    }

    [[nodiscard]] bool isWaiting() const { return static_cast<bool>(target_); }
    void clear() { target_ = {}; }

  private:
    Person target_;
    float elapsed_ = 0.0F;
};

FollowUpStrip followUpStrip;

void takeClothesFrom(const Person &source) {
    static ClothesPiece incoming[mostClothesOnPerson];
    static ClothesPiece wornRoom[mostClothesOnPerson];
    static ClothesSlot emptied[mostClothesOnPerson];
    const Player player = Player::current();
    if (!player || !source || !source.isOut()) {
        return;
    }
    const int32_t countFound = matchingGarments(source, player, incoming);
    if (countFound == 0) {
        showProblem("They wear nothing that fits you.");
        return;
    }
    const List<const ClothesPiece> toWear(incoming, countFound);
    if (alreadyWearsAll(player, toWear)) {
        showProblem("You already have those clothes on.");
        return;
    }
    int32_t emptiedCount = 0;
    for (const ClothesPiece &piece : player.clothes().garments(wornRoom)) {
        if (piece.slot != ClothesSlot::None && emptiedCount < count(emptied)) {
            emptied[emptiedCount++] = piece.slot;
        }
    }
    allowNewOutfit();
    if (player.clothes().change(toWear, {emptied, emptiedCount}, false)) {
        followUpStrip.schedule(source);
    } else {
        showProblem("Clothes cannot change right now.");
    }
}

void runEffect(PromptKind kind, const Person &target) {
    if (!target || !target.isOut()) {
        return;
    }
    switch (kind) {
    case PromptKind::Ignite:
        menu::natives::entityBurn.call(target, 1.0F, 0, 0);
        break;
    case PromptKind::Undress:
        adult::beginStripBatch();
        adult::stripEntity(target, true);
        adult::finishStripBatch();
        break;
    case PromptKind::TakeClothes:
        takeClothesFrom(target);
        break;
    }
}

/* --- Gesture playback ------------------------------------------------------------------------ */

bool canPlayGesture(const Person &player) {
    return player && player.isAlive() && !player.vehicle() && !menu::natives::pedIsDown.call<bool>(player);
}

/* Plays the action's gesture on the player and fires the effect at the right point in the clip. */
class GestureRunner {
  public:
    constexpr GestureRunner() : loader_(onLoaded) {}

    [[nodiscard]] bool isBusy() const { return active_; }

    void start(const PromptAction &action, const Person &target) {
        const Player player = Player::current();
        const bool isFemale = sexOf(player) == Sex::Female;
        action_ = &action;
        target_ = target;
        clip_ = {.file = isFemale ? action.femaleDict : action.maleDict, .name = action.clip};
        active_ = true;
        playing_ = false;
        fired_ = false;
        elapsed_ = 0.0F;
        loader_.load(clip_);
    }

    void update() {
        constexpr float loadTimeoutSeconds = 2.0F;
        if (!active_) {
            return;
        }
        loader_.update();
        if (!active_) {
            return;
        }
        const Player player = Player::current();
        if (!npcActionsEnabled || !canPlayGesture(player)) {
            if (playing_ && player) {
                player.stop();
            }
            cancel();
            return;
        }
        elapsed_ += frameSeconds();
        if (!playing_) {
            if (elapsed_ >= loadTimeoutSeconds) {
                runEffect(action_->kind, target_);
                cancel();
            }
            return;
        }
        const float progress = menu::natives::animationProgress.isKnown() ? clip_.progress(player) : 0.0F;
        const bool reachedTrigger = progress >= action_->triggerProgress || elapsed_ >= action_->fallbackTriggerSeconds;
        if (!fired_ && reachedTrigger) {
            runEffect(action_->kind, target_);
            fired_ = true;
        }
        const bool reachedEnd = progress >= action_->endProgress || elapsed_ >= action_->maxSeconds;
        if (fired_ && reachedEnd) {
            player.stop();
            cancel();
        }
    }

    void cancel() {
        loader_.cancel();
        active_ = false;
        playing_ = false;
        fired_ = false;
        action_ = nullptr;
        target_ = {};
        clip_ = {};
        elapsed_ = 0.0F;
    }

  private:
    static void onLoaded();

    void beginClip() {
        constexpr float blend = 0.25F;
        const Player player = Player::current();
        if (!active_ || !canPlayGesture(player)) {
            cancel();
            return;
        }
        clip_.play(player, blend, false);
        playing_ = true;
        elapsed_ = 0.0F;
    }

    ClipLoader loader_;
    const PromptAction *action_ = nullptr;
    Person target_;
    Clip clip_;
    float elapsed_ = 0.0F;
    bool active_ = false;
    bool playing_ = false;
    bool fired_ = false;
};

GestureRunner gestureRunner;

void GestureRunner::onLoaded() {
    gestureRunner.beginClip();
}

/* --- Focus scanning -------------------------------------------------------------------------- */

struct FocusedPed {
    Person ped;
    uint32_t entityId = 0;
    uint32_t boneHash = 0;
};

Person lookupPedById(uint32_t entityId) {
    if (entityId == 0) {
        return {};
    }
    const EntityList people(EntityKind::Person);
    const uint32_t slot = entityId & 0x1ffffU;
    const uintptr_t object = slot < people.size() ? people.at(slot) : 0;
    if (object == 0 || memory::read<uint32_t>(object + values::entityId.get()) != entityId) {
        return {};
    }
    const Person ped = Entity::of(object).asPerson();
    return ped && ped != Player::current() && ped.isOut() && !ped.isAnimal() ? ped : Person();
}

/* Reads the game's L2 interaction prompt list to find which NPC the player is focusing on. */
class FocusScanner {
  public:
    FocusedPed scan(uint32_t currentId) {
        constexpr uintptr_t lockOffset = 0x40190;
        constexpr uintptr_t capOffset = 0xbf0;
        constexpr uintptr_t countOffset = 0xbf4;
        constexpr uintptr_t listOffset = 0xbf8;
        constexpr uint32_t maxPrompts = 256;
        constexpr float holdSeconds = 0.75F;

        const uintptr_t prompts = memory::readPointer(menu::addresses::stickPrompts.get());
        if (prompts == 0) {
            return {};
        }
        sinceSeen_ += frameSeconds();
        const GameLock lock(prompts + lockOffset);
        const auto cap = memory::read<uint32_t>(prompts + capOffset);
        const auto total = memory::read<uint32_t>(prompts + countOffset);
        const uintptr_t list = (total <= maxPrompts && total <= cap) ? memory::readPointer(prompts + listOffset) : 0;
        if (list == 0) {
            return {};
        }

        const uint32_t keepId = (currentId != 0 && sinceSeen_ < holdSeconds) ? currentId : 0;
        uint32_t heldId = 0;
        uint32_t freshId = 0;
        uint32_t freshBone = 0;
        for (uint32_t i = 0; i < total; i++) {
            const Entry entry = readEntry(memory::readPointer(list + (static_cast<uintptr_t>(i) * sizeof(uintptr_t))));
            if (entry.entityId == 0) {
                continue;
            }
            if (entry.entityId == keepId && entry.isFocused) {
                sinceSeen_ = 0.0F;
                return {.ped = lookupPedById(entry.entityId), .entityId = entry.entityId, .boneHash = entry.boneHash};
            }
            if (entry.entityId == keepId) {
                heldId = keepId;
            } else if (entry.isFocused && freshId == 0) {
                freshId = entry.entityId;
                freshBone = entry.boneHash;
            }
        }
        if (freshId != 0) {
            sinceSeen_ = 0.0F;
            return {.ped = lookupPedById(freshId), .entityId = freshId, .boneHash = freshBone};
        }
        return {.ped = lookupPedById(heldId), .entityId = heldId, .boneHash = 0};
    }

    void reset() { sinceSeen_ = 0.0F; }

  private:
    struct Entry {
        uint32_t entityId = 0;
        uint32_t boneHash = 0;
        bool isFocused = false;
    };

    static Entry readEntry(uintptr_t entry) {
        constexpr uintptr_t hiddenOffset = 0x240;
        constexpr uintptr_t typeOffset = 0x40;
        constexpr uintptr_t groupOffset = 0x24;
        constexpr uintptr_t idOffset = 0x58;
        constexpr uintptr_t boneOffset = 0x60;
        constexpr uintptr_t readyAOffset = 0x70;
        constexpr uintptr_t readyBOffset = 0x84;
        constexpr uintptr_t subOffset = 0x1f0;
        constexpr uintptr_t subStateOffset = 0xbd8;
        constexpr uint32_t npcGroupA = 0xd1e3a38cU;
        constexpr uint32_t npcGroupB = 0x35bf351fU;

        if (entry == 0 || memory::read<uint8_t>(entry + hiddenOffset) != 0) {
            return {};
        }
        if ((memory::read<uint8_t>(entry + typeOffset) & 0x7fU) != 3U) {
            return {};
        }
        const auto group = memory::read<uint32_t>(entry + groupOffset);
        const auto entityId = memory::read<uint32_t>(entry + idOffset);
        if (entityId == 0 || (group != npcGroupA && group != npcGroupB)) {
            return {};
        }
        const bool ready =
            memory::read<uint32_t>(entry + readyAOffset) == 1 && memory::read<uint32_t>(entry + readyBOffset) == 1;
        const uintptr_t sub = ready ? memory::readPointer(entry + subOffset) : 0;
        const bool focused = sub != 0 && memory::read<uint32_t>(sub + subStateOffset) == 0;
        return {.entityId = entityId, .boneHash = memory::read<uint32_t>(entry + boneOffset), .isFocused = focused};
    }

    float sinceSeen_ = 0.0F;
};

/* --- Prompt attachment ----------------------------------------------------------------------- */

/* Owns one live interaction group attached to the focused NPC. */
class PromptGroup {
  public:
    [[nodiscard]] bool isAttached() const { return group_ != 0; }
    [[nodiscard]] uint32_t entityId() const { return entityId_; }
    [[nodiscard]] bool isCoolingDown() const { return cooldown_ > 0.0F; }

    void tickCooldown() {
        if (cooldown_ > 0.0F) {
            cooldown_ -= frameSeconds();
        }
    }

    void attach(const FocusedPed &focus) {
        constexpr uint32_t groupType = 0xaf7c55a7U;
        constexpr float failWait = 3.0F;
        const ScriptScope script(ScriptScope::Which::Main);
        if (!script) {
            return;
        }
        uint32_t boneIndex = 0;
        if (focus.boneHash != 0) {
            const auto bone = natives::entityBone.call<int32_t>(focus.ped, focus.boneHash);
            boneIndex = bone > 0 ? static_cast<uint32_t>(bone) : 0U;
        }
        const auto group =
            menu::natives::interactionGroupAdd.call<uint32_t>(groupType, 0, 0, focus.ped, 0, 0, 1, 0, boneIndex, 0, 0);
        if (!isHandleSet(group)) {
            cooldown_ = failWait;
            return;
        }
        group_ = group;
        entityId_ = focus.entityId;
        ped_ = focus.ped;
        previousMask_ = ~0U;

        const bool offerClothes = canTakeClothesFrom(focus.ped);
        int32_t added = 0;
        for (int32_t i = 0; i < count(actions); i++) {
            options_[i] = 0;
            if (actions[i].kind == PromptKind::TakeClothes && !offerClothes) {
                continue;
            }
            const auto option = menu::natives::interactionOptionAdd.call<uint32_t>(group, actions[i].verb);
            if (!isHandleSet(option)) {
                continue;
            }
            const LabelObject label(shownText(actions[i].label));
            menu::natives::interactionOptionText.call(option, &label);
            menu::natives::interactionOptionEnable.call(option);
            options_[i] = option;
            added++;
        }
        if (added == 0) {
            detach(failWait);
        }
    }

    /* Checks whether the player picked one of our prompts. Returns its index, or -1. */
    int32_t poll(Person &outTarget) {
        constexpr float staleWait = 0.25F;
        constexpr float usedWait = 0.75F;
        int32_t chosen = -1;
        for (int32_t i = 0; i < count(options_); i++) {
            const uint32_t option = options_[i];
            if (option == 0) {
                continue;
            }
            if ((menu::natives::interactionOptionExists.call<uint32_t>(option) & 1U) == 0) {
                detach(staleWait);
                return -1;
            }
            const bool done = (menu::natives::interactionOptionDone.call<uint32_t>(option) & 1U) != 0;
            const uint32_t bit = 1U << static_cast<uint32_t>(i);
            if (done && (previousMask_ & bit) == 0 && chosen < 0) {
                chosen = i;
            }
            previousMask_ = (previousMask_ & ~bit) | (done ? bit : 0U);
        }
        if (chosen >= 0) {
            outTarget = ped_;
            detach(usedWait);
        }
        return chosen;
    }

    void detach(float waitSeconds = 0.0F) {
        if (group_ != 0) {
            if (const ScriptScope script(ScriptScope::Which::Main); script) {
                menu::natives::interactionGroupRemove.call(group_);
            }
            group_ = 0;
        }
        entityId_ = 0;
        ped_ = {};
        for (uint32_t &option : options_) {
            option = 0;
        }
        previousMask_ = 0;
        if (waitSeconds > 0.0F) {
            cooldown_ = waitSeconds;
        }
    }

    void forget() {
        group_ = 0;
        entityId_ = 0;
        ped_ = {};
        for (uint32_t &option : options_) {
            option = 0;
        }
        previousMask_ = 0;
        cooldown_ = 0.0F;
    }

  private:
    uint32_t group_ = 0;
    uint32_t entityId_ = 0;
    Person ped_;
    uint32_t options_[count(actions)] = {};
    uint32_t previousMask_ = 0;
    float cooldown_ = 0.0F;
};

FocusScanner focusScanner;
PromptGroup promptGroup;

void frame() {
    if (!areKnown(needs<npcActionsNeeds>)) {
        return;
    }
    promptGroup.tickCooldown();
    gestureRunner.update();
    followUpStrip.update();

    if (!npcActionsEnabled || isMenuOpen()) {
        promptGroup.detach();
        return;
    }

    const FocusedPed focus = focusScanner.scan(promptGroup.entityId());
    if (promptGroup.isAttached() && (!focus.ped || focus.entityId != promptGroup.entityId())) {
        promptGroup.detach();
    }
    if (!focus.ped) {
        return;
    }
    if (promptGroup.isAttached()) {
        Person target;
        const int32_t chosen = promptGroup.poll(target);
        if (chosen >= 0 && !gestureRunner.isBusy() && target && target.isOut()) {
            gestureRunner.start(actions[chosen], target);
        }
        return;
    }
    if (gestureRunner.isBusy() || followUpStrip.isWaiting() || Clothes::isChanging() || promptGroup.isCoolingDown()) {
        return;
    }
    promptGroup.attach(focus);
}

void reset() {
    promptGroup.detach();
    focusScanner.reset();
    gestureRunner.cancel();
    followUpStrip.clear();
}

void forget() {
    promptGroup.forget();
    focusScanner.reset();
    gestureRunner.cancel();
    followUpStrip.clear();
}

constexpr Setting settings[] = {
    {"adult_npc_actions", npcActionsEnabled, false},
};

} // namespace

bool npcActionsEnabled;

void onNpcActionsToggle() {
    if (!npcActionsEnabled) {
        reset();
    }
}

const Feature npcActionsFeature = {
    .settings = settings,
    .init =
        [] {
            npcActionsEnabled = false;
            forget();
        },
    .frame = frame,
    .stop =
        [] {
            reset();
            return true;
        },
};
