#include "common/game_lock.hpp"
#include "common/game_table.hpp"
#include "misc/misc.hpp"

using namespace ol;

bool quickEventAssist;

namespace {

/* What a button or stick does. The game knows it by a number, and natives by its name. */
struct ButtonId {
    uint16_t number;
    uint8_t generation;
    uint8_t padding;
};

struct ButtonSlot {
    uint32_t key;
    ButtonId id;
};

static_assert(sizeof(ButtonSlot) == 8, "a button must match the game");

uint32_t nameOf(ButtonId id) {
    if (id.number == 0) {
        return 0;
    }
    const GameLock lock(menu::addresses::buttonNamesLock.get());
    uint32_t name = 0;
    GameTable<ButtonSlot>(menu::addresses::buttonNames).forEach([&](const ButtonSlot &slot) {
        if (slot.id.number == id.number && slot.id.generation == id.generation) {
            name = slot.key;
        }
    });
    return name;
}

/* For this frame. */
void hold(uint32_t name, float strength) {
    constexpr int32_t player = 0;
    menu::natives::buttonHold.call(player, name, strength);
}

/* The two directions of a stick. */
struct Stick {
    uint32_t sideways;
    uint32_t ahead;
};

/* A button that a scene waits for. */
class ButtonPrompt {
  public:
    explicit ButtonPrompt(uintptr_t prompt)
        : prompt_(prompt), rule_(memory::readPointer(prompt + ruleField)),
          buttons_(memory::read<uint32_t>(prompt + buttonCountField)) {}

    /* `update` is the number of the last time that the game went through its prompts. */
    [[nodiscard]] bool isActive(uint16_t update) const {
        constexpr uintptr_t updateField = 0xc70;
        constexpr uintptr_t stateField = 0xc74;
        constexpr uint16_t stateBits = 0x2c;
        constexpr uint16_t shownState = 0x28;
        return memory::read<uintptr_t>(prompt_) == menu::addresses::scenePrompt.get() && (options() & 1U) != 0 &&
               memory::read<uint16_t>(prompt_ + updateField) == update &&
               (memory::read<uint16_t>(prompt_ + stateField) & stateBits) == shownState && isKnownRule();
    }

    /* The button to press now, or an empty one while the last press must end first: only new presses count. */
    [[nodiscard]] ButtonId wanted() const {
        constexpr uintptr_t pressedField = 0x10;
        const uint32_t next = nextButton();
        const uint32_t pressed = memory::read<uint8_t>(rule_ + pressedField);
        return (pressed & (1U << next)) != 0 ? ButtonId() : button(next);
    }

  private:
    static constexpr uintptr_t buttonsField = 0x30;
    static constexpr uintptr_t buttonCountField = 0x40;
    static constexpr uintptr_t ruleField = 0xc38;
    static constexpr uint32_t mostButtons = 4;

    [[nodiscard]] uint64_t options() const {
        constexpr uintptr_t optionsField = 0xc0;
        return memory::read<uint64_t>(prompt_ + optionsField);
    }

    [[nodiscard]] ButtonId button(uint32_t index) const {
        return memory::read<ButtonId>(prompt_ + buttonsField + (index * sizeof(ButtonId)));
    }

    [[nodiscard]] bool isKnownRule() const {
        constexpr uint32_t pressOnce = 0x718961e6; /* in time */
        constexpr uint32_t pressFast = 0xbec4a148;
        constexpr uint32_t fillBar = 0xc1a59219; /* with many presses, while it empties by itself */
        constexpr uintptr_t promptField = 8;
        constexpr int32_t kindFunction = 2;
        using Kind = uint32_t();
        if (rule_ == 0 || buttons_ == 0 || buttons_ > mostButtons ||
            memory::read<uintptr_t>(rule_ + promptField) != prompt_ + buttonsField) {
            return false;
        }
        const uint32_t kind = (*reinterpret_cast<Kind *const *const *>(rule_))[kindFunction]();
        return kind == pressOnce || kind == pressFast || kind == fillBar;
    }

    [[nodiscard]] uint32_t nextButton() const {
        constexpr uint64_t takeTurns = 1ULL << 53U;
        constexpr uintptr_t nextField = 0x38;
        if ((options() & takeTurns) != 0) {
            const auto next = memory::read<uint32_t>(rule_ + nextField);
            return next < buttons_ ? next : 0;
        }
        for (uint32_t i = 0; i < buttons_; i++) {
            if (button(i).number != 0) {
                return i;
            }
        }
        return 0;
    }

    uintptr_t prompt_;
    uintptr_t rule_; /* what the player has to do with the buttons */
    uint32_t buttons_;
};

ButtonId findButton() {
    constexpr uintptr_t listLock = 0x1e0;
    constexpr uintptr_t listField = 0x120;
    constexpr uintptr_t countField = 0x128;
    constexpr uintptr_t updateField = 0xf70;
    const uintptr_t prompts = memory::readPointer(menu::addresses::buttonPrompts.get());
    if (prompts == 0) {
        return {};
    }
    const GameLock scripts(addresses::inventoryLock.get());
    const GameLock lock(prompts + listLock);
    const uintptr_t list = memory::readPointer(prompts + listField);
    const auto count = memory::read<uint16_t>(prompts + countField);
    const auto update = memory::read<uint16_t>(prompts + updateField);
    for (uint32_t i = 0; list != 0 && i < count; i++) {
        const uintptr_t prompt = memory::readPointer(list + (i * sizeof(uintptr_t)));
        if (prompt != 0 && ButtonPrompt(prompt).isActive(update)) {
            return ButtonPrompt(prompt).wanted();
        }
    }
    return {};
}

/* What to do with sticks and triggers in this frame. */
class Movement {
  public:
    void add(uint32_t name, float strength) {
        if (count_ < most) {
            names_[count_] = name;
            strengths_[count_++] = strength;
        }
    }

    /* As the game measures the angle of a stick. */
    void push(const Stick &stick, float angle) {
        add(stick.sideways, -sin(angle));
        add(stick.ahead, -cos(angle));
    }

    void squeeze(ButtonId trigger, float strength) {
        trigger_ = trigger;
        squeezed_ = strength;
    }

    /* Not while one of the game's lists is locked. */
    void use() const {
        for (int32_t i = 0; i < count_; i++) {
            hold(names_[i], strengths_[i]);
        }
        if (const uint32_t trigger = nameOf(trigger_)) {
            hold(trigger, squeezed_);
        }
    }

  private:
    static constexpr int32_t most = 4;

    uint32_t names_[most] = {};
    float strengths_[most] = {};
    int32_t count_ = 0;
    ButtonId trigger_ = {};
    float squeezed_ = 0.0F;
};

/* Pointing the stick in the right direction is enough, and fills the prompt by itself. */
void aim(uintptr_t prompt, Movement &out) {
    constexpr uintptr_t angleField = 0x9a4;
    constexpr uintptr_t stateField = 0x9b4;
    constexpr uint8_t isDone = 0x3;
    constexpr Stick stick = {.sideways = 0x91b52a34, .ahead = 0x2732ade4};
    if ((memory::read<uint8_t>(prompt + stateField) & isDone) == 0) {
        const auto angle = memory::read<float>(prompt + angleField);
        out.add(stick.sideways, sin(angle));
        out.add(stick.ahead, -cos(angle));
    }
}

/* The game wants the trigger further in as it goes on. */
void squeeze(uintptr_t prompt, Movement &out) {
    constexpr uintptr_t triggerField = 0x2f0;
    constexpr uintptr_t progressField = 0x9a8;
    constexpr uintptr_t stateField = 0x9b0;
    constexpr uint8_t isDone = 0x4;
    constexpr float atStart = 0.25F;
    constexpr float further = 0.635F;
    if ((memory::read<uint8_t>(prompt + stateField) & isDone) == 0) {
        const auto progress = memory::read<float>(prompt + progressField);
        out.squeeze(memory::read<ButtonId>(prompt + triggerField), (progress * further) + atStart);
    }
}

/* One or both sticks, in several directions after each other. */
void followSteps(uintptr_t prompt, Movement &out) {
    enum class Sticks : uint32_t { Left, Right, Both };
    constexpr Stick left = {.sideways = 0xf742c141, .ahead = 0xd155cccb};
    constexpr Stick right = {.sideways = 0x8ca2e22a, .ahead = 0xbba2a415};
    constexpr Stick rightOfBoth = {.sideways = 0xbd2044f6, .ahead = 0x1aaae62a};
    constexpr uintptr_t stepField = 0x988;
    constexpr uintptr_t stepDoneField = 0x9b0;
    constexpr uintptr_t stateField = 0x9d8;
    constexpr uintptr_t sticksField = 0x9fc;
    constexpr uintptr_t stepCountField = 0xac4;
    constexpr uintptr_t anglesField = 0xac8;
    constexpr uintptr_t otherAnglesField = 0xad8;
    constexpr uint32_t started = 1;
    constexpr uint32_t going = 2;
    const auto state = memory::read<uint32_t>(prompt + stateField);
    const auto step = memory::read<uint32_t>(prompt + stepField);
    /* After a step the game wants to see the stick let go once. */
    const bool mustLetGo = memory::read<uint8_t>(prompt + stepDoneField) != 0;
    if (state < started || state > going || mustLetGo || step >= memory::read<uint32_t>(prompt + stepCountField)) {
        return;
    }
    const auto angleIn = [&](uintptr_t field, float &angle) {
        const uintptr_t angles = memory::readPointer(prompt + field);
        angle = memory::read<float>(angles + (step * sizeof(float)));
        return angles != 0;
    };
    float angle = 0.0F;
    if (!angleIn(anglesField, angle)) {
        return;
    }
    const auto sticks = memory::read<Sticks>(prompt + sticksField);
    out.push(sticks == Sticks::Right ? right : left, angle);
    if (sticks == Sticks::Both && angleIn(otherAnglesField, angle)) {
        out.push(rightOfBoth, angle);
    }
}

struct StickKind {
    uint32_t kind;
    void (*play)(uintptr_t prompt, Movement &out);
};

constexpr StickKind stickKinds[] = {
    {.kind = 0x86e1231d, .play = aim},         {.kind = 0xd225ebf6, .play = squeeze},
    {.kind = 0xf556f2b6, .play = followSteps}, {.kind = 0xef0c005c, .play = followSteps},
    {.kind = 0xa0a304fe, .play = followSteps}, {.kind = 0x18476421, .play = followSteps},
};

/* As the game itself tells, but without those that are about to end. */
bool isRunning(uintptr_t prompt) {
    constexpr uintptr_t stateField = 0x70;
    const auto state = memory::read<uint32_t>(prompt + stateField);
    return state == 1 || state == 7 || state == 8;
}

/* Returns whether it was one that the player has to do something for. */
bool play(uintptr_t prompt, Movement &out) {
    constexpr uintptr_t kindField = 0x24;
    const auto kind = memory::read<uint32_t>(prompt + kindField);
    for (const StickKind &known : stickKinds) {
        if (known.kind == kind && isRunning(prompt)) {
            known.play(prompt, out);
            return true;
        }
    }
    return false;
}

bool playFirst(uintptr_t list, uint32_t count, Movement &out) {
    for (uint32_t i = 0; list != 0 && i < count; i++) {
        const uintptr_t prompt = memory::readPointer(list + (i * sizeof(uintptr_t)));
        if (prompt != 0 && play(prompt, out)) {
            return true;
        }
    }
    return false;
}

Movement findMovement() {
    constexpr uintptr_t listLock = 0x40190;
    constexpr uintptr_t firstCountField = 0xac;
    constexpr uintptr_t firstListField = 0xb0; /* the list itself */
    constexpr uintptr_t secondCountField = 0xbf4;
    constexpr uintptr_t secondListField = 0xbf8; /* a pointer to it */
    constexpr uint32_t most = 0x168;
    Movement movement;
    const uintptr_t prompts = memory::readPointer(menu::addresses::stickPrompts.get());
    if (prompts == 0) {
        return movement;
    }
    const GameLock lock(prompts + listLock);
    const auto firstCount = memory::read<uint32_t>(prompts + firstCountField);
    const auto secondCount = memory::read<uint32_t>(prompts + secondCountField);
    if (firstCount <= most && secondCount <= most && !playFirst(prompts + firstListField, firstCount, movement)) {
        playFirst(memory::readPointer(prompts + secondListField), secondCount, movement);
    }
    return movement;
}

void frame() {
    if (!quickEventAssist || !areKnown(needs<quickEventNeeds>)) {
        return;
    }
    if (const uint32_t button = nameOf(findButton())) {
        hold(button, 1.0F);
    }
    findMovement().use();
}

constexpr Setting settings[] = {
    {"qte_assist", quickEventAssist, false},
};

} // namespace

const Feature quickEventsFeature = {.settings = settings, .frame = frame};
