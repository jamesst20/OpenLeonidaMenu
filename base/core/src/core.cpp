#include "core/atomic.hpp"
#include "core/boarding.hpp"
#include "core/controls.hpp"
#include "core/host.hpp"
#include "core/images.hpp"
#include "core/keyboard.hpp"
#include "core/music.hpp"
#include "core/nav.hpp"
#include "core/panel.hpp"
#include "core/play.hpp"
#include "core/preview.hpp"
#include "core/render.hpp"
#include "core/search.hpp"
#include "core/spawn.hpp"
#include "core/store.hpp"
#include "core/tasks.hpp"
#include "core/teleport.hpp"
#include "core/view.hpp"
#include "core/watcher.hpp"
#include "core/wheel.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/log.hpp"
#include "ol_version.hpp"

namespace ol {

namespace {

struct Sticks {
    Stick left;
    Stick right;
};

constexpr float wholeStick = 1.0F;

struct HideRule {
    uint32_t holder = 0;
    uint32_t hidden = 0;
};

/* The controller as its hook saw it, possibly on another thread than the tick. */
struct PadState {
    Atomic<uint32_t> held;
    Atomic<uint32_t> pressed; /* since the last tick */
    Atomic<Sticks> sticks;
    Atomic<uint32_t> hidden; /* from the game */
    Atomic<HideRule> hideRule;
    Atomic<float> rightStickPart{wholeStick}; /* that the game sees */
    Atomic<Stick> pretendedStick;             /* that it sees instead of the right one, if any */
    Atomic<uint32_t> pretendedButtons;        /* that it sees held */
    Atomic<int32_t> readsSinceTick;
    Atomic<uint32_t> wheelCombo;   /* which opens the quick wheel, or 0 */
    Atomic<uint32_t> wheelButtons; /* that it uses while it is open */
    Atomic<bool> wheelStick;       /* whether it has the right stick */
};

enum class Startup : uint8_t { Waiting, Running, Done };

/* Shared by the hooks. */
Atomic<Startup> startup;
PadState pad;
Atomic<bool> menuOpen;
Atomic<uint32_t> menuButtons; /* what the game does not see while the menu is open */
Atomic<uint32_t> openCombo;   /* 0 while the menu cannot be opened */
Gate tickGate;
Gate renderGate;
Atomic<bool> renderSeen;

const Host *activeHost;
int32_t lastFrameCount;
float nextStickPart = wholeStick; /* what the features want in this frame */
Stick nextPretendedStick;
uint32_t nextPretendedButtons;
uint32_t frames;
bool greeted;
bool featuresReady;
Input controller; /* all of it */
Input input;      /* what the quick wheel leaves for the features and the menu */
Navigation navigation;

/* After typing, until the player let go of the buttons that they used on the keyboard. */
bool waitsForRelease;
uint32_t typedAt; /* the last frame with the keyboard */

/* Not every frame has a tick, so this takes a number that goes on rising rather than one that only changes. */
bool hasFrameAdvanced() {
    const auto count = natives::frameCount.call<int32_t>();
    if (count == lastFrameCount) {
        return false;
    }
    lastFrameCount = count;
    return true;
}

void saveSettings() {
    if (haveSettingsChanged()) {
        activeHost->shared->saveSettings(writeSettings);
    }
}

/* Not part of startCore, which may run on the render thread. */
void initFeatures() {
    for (const Feature *feature : menuDefinition.features) {
        if (feature->init) {
            feature->init();
        }
    }
    featuresReady = true;
}

void runFeatures() {
    if (!featuresReady) {
        initFeatures();
    }
    clearOverlay();
    if (isInPlay()) {
        updatePersonSpawning();
        updateClothes();
        updatePropSpawning();
        updateVehicleSpawning();
        updateTeleport();
        updateBoarding();
    }
    updateWatcher();
    if (isInPlay()) {
        updateTasks();
    }
    for (const Feature *feature : menuDefinition.features) {
        if (feature->background) {
            feature->background();
        }
        if (feature->frame && isInPlay()) {
            feature->frame();
        }
    }
}

/* `part` is how much of a movement of the right stick the game sees. */
PadAnswer answerPad(uint32_t hidden, Stick right, float part) {
    constexpr float untouched = 40.0F;
    constexpr float middle = 128.0F;
    const Vec3 way = {.x = static_cast<float>(right.x), .y = static_cast<float>(right.y)};
    const float length = way.length();
    const float shown = length > untouched ? (untouched + ((length - untouched) * part)) / length : 1.0F;
    return {
        .flipped = hidden,
        .rightX = static_cast<uint8_t>(middle + (way.x * shown)),
        .rightY = static_cast<uint8_t>(middle + (way.y * shown)),
    };
}

void readInput() {
    const Sticks sticks = pad.sticks.load();
    controller = nextInput(controller, pad.held.load(), pad.pressed.exchange(0), sticks.left, sticks.right);
}

Input withoutButtons(Input from, uint32_t buttons) {
    from.held &= ~buttons;
    from.pressed &= ~buttons;
    from.released &= ~buttons;
    return from;
}

void greet() {
    char text[160];
    TextWriter out(text);
    out.append("~b~", version::menuName, "~s~ v", version::menu, " loaded~n~Press ");
    writeOpenComboHelp(out);
    out.append(" to open");
    if (showHelp(text)) {
        log("[ol] ready to play, help text shown");
        greeted = true;
    }
}

/* Whether the menu stays as it is because of the keyboard, which gets the buttons and may hide the HUD. */
bool isHeldByKeyboard(bool canShow) {
    constexpr uint32_t hudReturns = 60; /* frames */
    const uint32_t combo = navigation.openCombo();
    if (isTyping() && (input.held & combo) == combo) {
        resetKeyboard(); /* these buttons only arrive here without a keyboard, so they close the menu */
        waitsForRelease = false;
    }
    if (isTyping()) {
        waitsForRelease = true;
        typedAt = frames;
        return true;
    }
    if (!waitsForRelease) {
        return false;
    }
    waitsForRelease =
        (input.held & (navigation.usedButtons() | combo)) != 0 || (!canShow && frames - typedAt < hudReturns);
    return true;
}

/* Returns whether the player used a row on it. */
bool updateQuickWheel(bool canShow) {
    const HideRule rule = pad.hideRule.load();
    const WheelFrame frame = updateWheel(controller, {
                                                         .canShow = canShow,
                                                         .isMenuOpen = navigation.isOpen(),
                                                         .openCombo = navigation.openCombo(),
                                                         .claimed = (rule.holder & buttons::r3) != 0 ? rule.hidden : 0,
                                                     });
    input = frame.input;
    if (frame.steps.size() > 0) {
        navigation.openAt(frame.steps);
    }
    pad.wheelCombo.store(canShow && !navigation.isOpen() ? wheelCombo() : 0);
    pad.wheelButtons.store(wheelButtonsToHide());
    pad.wheelStick.store(wheelTakesRightStick());
    return frame.used;
}

/* Returns whether the menu was closed. */
bool updateNavigation(bool canShow) {
    navigation.setOpenCombo(openComboButtons());
    navigation.setSearchButton(searchButton());
    navigation.setWheelButton(wheelRowButton());
    navigation.setCategories(config.theme.style == static_cast<int32_t>(MenuStyle::Categories));
    if (navigation.isOpen() && isHeldByKeyboard(canShow)) {
        return false;
    }
    if (canShow) {
        const NavigationEvents events = navigation.update(input);
        if (events.searched) {
            typeText("Search", lastSearch(),
                     [](const char *text) { navigation.show(search(navigation.searchedPage(), text)); });
        }
        if (const Navigation::Level &level = navigation.top();
            events.wheeled && level.page->items.contains(level.cursor)) {
            changeWheel(originOf(*level.page, level.page->items[level.cursor]));
        }
        return events.closed;
    }
    const bool closed = navigation.isOpen();
    navigation.close();
    return closed;
}

void runFrame() {
    frames++;
    readInput();
    updatePlay();
    updateKeyboard();

    /* The open menu takes over the controller, so it may only be open while it is on screen. */
    const bool canShow = isInPlay() && isRenderReady();
    const bool usedWheel = updateQuickWheel(canShow);
    nextStickPart = wholeStick;
    nextPretendedStick = {};
    nextPretendedButtons = 0;
    const Input all = input;
    if (navigation.isOpen()) {
        input = withoutButtons(input, navigation.usedButtons());
    }
    runFeatures();
    input = all;
    pad.rightStickPart.store(nextStickPart);
    pad.pretendedStick.store(nextPretendedStick);
    pad.pretendedButtons.store(nextPretendedButtons);
    pad.readsSinceTick.store(0);

    const bool closed = updateNavigation(canShow);
    if (canShow && !greeted) {
        greet();
    }
    openCombo.store(canShow ? navigation.openCombo() : 0);
    menuOpen.store(navigation.isOpen());
    menuButtons.store(navigation.usedButtons());

    fitOffsets(config.theme);
    if (closed || usedWheel) {
        saveSettings();
    }

    navigation.setVisibleRows(Panel::fittingRows(config.theme),
                              Panel::rowsBeside(config.theme, navigation.firstPageRows()));
    updatePreview(navigation, config.theme);
    publishView(navigation, config.theme);
    setSceneBlur(navigation.isOpen());
}

/* The tick and the render hook run on different threads and may both get here first. The one that
 * wins starts the core; the other skips its frames until that is done. */
bool ensureStarted() {
    if (startup.load() == Startup::Done) {
        return true;
    }
    const Host *boot = __atomic_load_n(&ol_boot_host, __ATOMIC_ACQUIRE);
    if (!boot || !startup.replace(Startup::Waiting, Startup::Running)) {
        return false;
    }
    startCore(boot);
    return true;
}

/* The lock that every native takes. A thread that has it can take it again. */
class ScriptLock {
  public:
    ScriptLock() { addresses::lockEnter.function<Use>()(addresses::inventoryLock.get()); }
    ~ScriptLock() { addresses::lockLeave.function<Use>()(addresses::inventoryLock.get()); }

    ScriptLock(const ScriptLock &) = delete;
    ScriptLock &operator=(const ScriptLock &) = delete;

  private:
    using Use = void(uintptr_t lock);
};

constexpr AddressId pauseSigns[] = {addresses::pausedA, addresses::pausedB, addresses::pausedC, addresses::pausedD,
                                    addresses::pausedE};
bool wasPauseMenuOpen;
int32_t pauseLines;

/* Only when all of them are set, as in the pause menu. Some are also set at other times, such as while the world loads,
 * and then the menu has to go on: a teleport holds the player until it is done. */
bool isPauseMenuOpen() {
    constexpr int32_t mostLines = 60;
    bool isOpen = true;
    char line[] = "paused no , signs .....";
    char *mark = line + sizeof line - 1 - (sizeof pauseSigns / sizeof pauseSigns[0]);
    for (const AddressId sign : pauseSigns) {
        const bool isSet = sign.isKnown() && sign.variable<uint8_t>() != 0;
        isOpen = isOpen && isSet;
        *mark++ = isSet ? '1' : '0';
    }
    if (isOpen != wasPauseMenuOpen && pauseLines < mostLines) {
        pauseLines++;
        if (isOpen) {
            line[7] = 'y';
            line[8] = 'e';
            line[9] = 's';
        }
        log(line);
    }
    wasPauseMenuOpen = isOpen;
    return isOpen;
}

/* Whether the game's own scripts would run now. The controller is read at other times too. */
bool doScriptsRun() {
    if (addresses::playerPed.variable<uintptr_t>() == 0 || addresses::loading.variable<int32_t>() != 0) {
        resetPlay();
        return false;
    }
    return !isPauseMenuOpen();
}

} // namespace

const Host *host() {
    return activeHost;
}

uint32_t frameNumber() {
    return frames;
}

bool isMenuOpen() {
    return menuOpen.load();
}

const Item *selectedItem() {
    const Navigation::Level &level = navigation.top();
    const List<const Item> items = level.page->items;
    return isMenuOpen() && items.contains(level.cursor) ? &items[level.cursor] : nullptr;
}

const Input &padInput() {
    return input;
}

void hideWhileHeld(uint32_t holder, uint32_t hidden) {
    pad.hideRule.store({.holder = holder, .hidden = hidden});
}

void slowRightStick(float part) {
    nextStickPart = clamp(part, 0.0F, wholeStick);
}

void pretendRightStick(Stick stick) {
    nextPretendedStick = stick;
}

void pretendButtons(uint32_t buttons) {
    nextPretendedButtons = buttons;
}

void startCore(const Host *host) {
    activeHost = host;
    lastFrameCount = -1;
    frames = 0;
    tickGate.reset();
    pad.held.store(0);
    pad.pressed.store(0);
    pad.sticks.store({});
    pad.hidden.store(0);
    pad.hideRule.store({});
    pad.rightStickPart.store(wholeStick);
    pad.pretendedStick.store({});
    pad.pretendedButtons.store(0);
    pad.readsSinceTick.store(0);
    pad.wheelCombo.store(0);
    pad.wheelButtons.store(0);
    pad.wheelStick.store(false);
    menuOpen.store(false);
    menuButtons.store(navigationButtons);
    renderSeen.store(false);
    controller = {};
    input = {};

    loadSettings(host->settings, host->settingsLength);
    fitOffsets(config.theme);
    resetView();
    resetRendering();
    resetSceneBlur();
    resetPreview();
    resetPlay();
    resetHelp();
    resetKeyboard();
    resetMusic();
    forgetMade();
    resetPersonSpawning();
    resetClothes();
    resetPropSpawning();
    resetVehicleSpawning();
    resetTeleport();
    resetBoarding();
    resetTasks();
    resetWatcher();
    resetWheel();
    waitsForRelease = false;
    greeted = false;
    featuresReady = false;
    navigation = Navigation(menuDefinition.firstPage, Panel::fittingRows(config.theme), openComboButtons());
    openCombo.store(navigation.openCombo());
    log("[ol] core init");
    startup.store(Startup::Done);
}

extern "C" {

const Host *ol_boot_host;

void ol_core_tick() {
    if (!ensureStarted()) {
        return;
    }
    /* The per-frame hook sits inside a native the core itself calls; the gate turns that
     * re-entry, and any concurrent tick, into a no-op. */
    const Gate::Pass pass = tickGate.enter();
    if (pass && hasFrameAdvanced()) {
        runFrame();
    }
}

void ol_core_render(void *holder) {
    if (!ensureStarted()) {
        return;
    }
    if (!renderSeen.exchange(true)) {
        log("[ol] render hook");
    }
    /* Our own GFx calls can re-enter the hooked Acquire routine on this thread. Without the gate
     * that would build the menu again in the middle of building it, leaving a null object for the
     * engine to use. */
    if (const Gate::Pass pass = renderGate.enter()) {
        renderMenu(holder);
    }
}

void *ol_core_image(void *creator, void *args, void *url) {
    return ensureStarted() ? createImage(creator, args, url) : nullptr;
}

void ol_core_sound(void *sound, bool hasSamples) {
    if (hasSamples && startup.load() == Startup::Done) {
        playMusicInto(reinterpret_cast<uintptr_t>(sound));
    }
}

PadAnswer ol_core_pad(uint32_t held, int8_t leftX, int8_t leftY, int8_t rightX, int8_t rightY) {
    const uint32_t previous = pad.held.exchange(held);
    pad.pressed.fetchOr(held & ~previous);
    const Stick right = {.x = rightX, .y = rightY};
    pad.sticks.store({.left = {.x = leftX, .y = leftY}, .right = right});

    if (isGamePaused()) {
        pad.pressed.store(0); /* they were for the pause menu */
        pad.hidden.store(0);
        return answerPad(0, right, wholeStick);
    }

    uint32_t hidden = pad.hidden.load();
    if (menuOpen.load()) {
        hidden |= menuButtons.load();
    }
    const uint32_t combo = openCombo.load();
    if (combo != 0 && (held & combo) == combo) {
        hidden |= combo;
    }
    const uint32_t wheel = pad.wheelCombo.load();
    if ((held & wheel) == wheel && (held & ~previous & wheel) != 0) {
        hidden |= wheel;
    }
    hidden |= pad.wheelButtons.load();
    if (const HideRule rule = pad.hideRule.load(); (held & rule.holder) != 0) {
        hidden |= rule.hidden;
    }
    /* A hidden button stays hidden until it is released, so that the game does not see the press that
     * closes the menu. */
    pad.hidden.store(hidden & held);

    /* Without frames, such as while the game loads, nobody would give the stick back or let a button go. */
    constexpr int32_t mostReads = 60;
    const int32_t reads = pad.readsSinceTick.load();
    const uint32_t hiding = hidden & held;
    if (reads >= mostReads) {
        return answerPad(hiding, right, wholeStick);
    }
    pad.readsSinceTick.store(reads + 1);
    const uint32_t flipped = hiding | (pad.pretendedButtons.load() & ~held);
    if (const Stick pretended = pad.pretendedStick.load(); pretended.x != 0 || pretended.y != 0) {
        return answerPad(flipped, pretended, wholeStick);
    }
    return pad.wheelStick.load() ? answerPad(flipped, {}, wholeStick)
                                 : answerPad(flipped, right, pad.rightStickPart.load());
}

PadAnswer ol_core_controller(uint32_t held, int8_t leftX, int8_t leftY, int8_t rightX, int8_t rightY) {
    if (!ensureStarted()) {
        return answerPad(0, {.x = rightX, .y = rightY}, wholeStick);
    }
    const PadAnswer answer = ol_core_pad(held, leftX, leftY, rightX, rightY);
    activeHost->shared->controllerCalls = activeHost->shared->controllerCalls + 1;
    if (doScriptsRun()) {
        const ScriptLock lock;
        SharedBlock &shared = *activeHost->shared;
        shared.ticksStarted = shared.ticksStarted + 1;
        ol_core_tick();
        shared.ticksDone = shared.ticksDone + 1;
    }
    return answer;
}
}

} // namespace ol
