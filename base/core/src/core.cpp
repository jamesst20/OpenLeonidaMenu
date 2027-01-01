#include "core/api.hpp"
#include "core/atomic.hpp"
#include "core/button_use.hpp"
#include "core/color_picker.hpp"
#include "core/controls.hpp"
#include "core/external_pad.hpp"
#include "core/feedback.hpp"
#include "core/game_speed.hpp"
#include "core/host.hpp"
#include "core/images.hpp"
#include "core/keyboard.hpp"
#include "core/language.hpp"
#include "core/leaving.hpp"
#include "core/movement.hpp"
#include "core/music.hpp"
#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/outfit_keeper.hpp"
#include "core/panel.hpp"
#include "core/play.hpp"
#include "core/preview.hpp"
#include "core/question.hpp"
#include "core/render.hpp"
#include "core/script_slot.hpp"
#include "core/search.hpp"
#include "core/shortcuts.hpp"
#include "core/spawn.hpp"
#include "core/store.hpp"
#include "core/tasks.hpp"
#include "core/teleport.hpp"
#include "core/themes.hpp"
#include "core/update_box.hpp"
#include "core/used_last.hpp"
#include "core/view.hpp"
#include "core/watcher.hpp"
#include "core/wheel.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/log.hpp"
#include "ol/player.hpp"
#include "ol/script.hpp"
#include "ol/world.hpp"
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

constexpr int32_t noController = -1;

/* The controller as its hook saw it, possibly on another thread than the tick. */
struct PadState {
    Atomic<int32_t> id{noController}; /* of the controller that the menu listens to */
    Atomic<int32_t> readsOfOthers;    /* since it was read last */
    Atomic<uint32_t> held;
    Atomic<uint32_t> pressed; /* since the last tick */
    Atomic<Sticks> sticks;
    Atomic<uint32_t> hidden; /* from the game */
    Atomic<HideRule> hideRule;
    Atomic<uint32_t> featureButtons;          /* that the features keep from the game */
    Atomic<uint32_t> returnedButtons;         /* that they give back while the player still holds them */
    Atomic<float> rightStickPart{wholeStick}; /* that the game sees */
    Atomic<Stick> pretendedStick;             /* that it sees instead of the right one, if any */
    Atomic<bool> isTaken;                     /* by a feature, with both sticks */
    Atomic<int32_t> readsSinceTick;
    Atomic<uint32_t> wheelCombo;   /* which opens the quick wheel, or 0 */
    Atomic<uint32_t> wheelButtons; /* that it uses while it is open */
    Atomic<uint32_t> hotkeyHold;   /* what is held together with a hotkey, or 0 */
    Atomic<uint32_t> hotkeyGuard;  /* see hotkeyGuard() */
    Atomic<uint32_t> hotkeys;      /* that the game does not get while all of that is held */
    Atomic<uint32_t> hiddenHold;   /* what it does not get after R3, as it is for a hotkey */
    Atomic<bool> wheelStick;       /* whether it has the right stick */
    Atomic<bool> colorStick;       /* whether the color picker has the left one */
};

enum class Startup : uint8_t { Waiting, Running, Done, Gone };

/* Shared by the hooks. */
Atomic<Startup> startup;
PadState pad;
Atomic<bool> menuOpen;
Atomic<uint32_t> menuButtons; /* what the game does not see while the menu is open */
Atomic<uint32_t> openCombo;   /* 0 while the menu cannot be opened */
Gate tickGate;
Gate renderGate;
Atomic<bool> renderSeen;

/* How far the player's buttons get, for the log. Another tool that reads the controller can stop them on the way. */
enum class ButtonsSeen : uint8_t { Nothing, Controller, Combo };
Atomic<ButtonsSeen> buttonsSeen;

constexpr uint32_t ofSystem = 0x80000000; /* a button that the game needs to see */

/* Whether somebody holds a button or pushes a stick. Worn sticks are never quite in the middle. */
bool isInUse(uint32_t held, const Sticks &sticks) {
    constexpr int32_t pushed = 64;
    const auto isPushed = [](Stick stick) {
        return stick.x > pushed || stick.x < -pushed || stick.y > pushed || stick.y < -pushed;
    };
    return (held & ~ofSystem) != 0 || isPushed(sticks.left) || isPushed(sticks.right);
}

/* The game reads the controllers of all users who are signed in, one after another. The menu listens to a single one,
 * until it rests or is gone and another one is in use. */
bool listensTo(int32_t id, uint32_t held, const Sticks &sticks) {
    constexpr int32_t mostReads = 120;
    const int32_t current = pad.id.load();
    if (id == current) {
        pad.readsOfOthers.store(0);
        return true;
    }
    const int32_t reads = pad.readsOfOthers.load();
    pad.readsOfOthers.store(reads < mostReads ? reads + 1 : reads);
    const bool isFree = reads >= mostReads || !isInUse(pad.held.load(), pad.sticks.load());
    if (current != noController && !(isFree && isInUse(held, sticks))) {
        return false;
    }
    pad.id.store(id);
    pad.readsOfOthers.store(0);
    pad.held.store(0);
    pad.hidden.store(0);
    return true;
}

const Host *activeHost;
int32_t lastFrameCount;
uint32_t nextHiddenButtons; /* what the features want in this frame */
uint32_t nextReturnedButtons;
float nextStickPart = wholeStick;
Stick nextPretendedStick;
bool isControllerTaken; /* by a feature in this frame */
uint32_t frames;
uint32_t paced;
uint64_t pacedAt;   /* on the clock */
uint64_t pacedPart; /* microseconds towards the next one */
float frameTime;    /* seconds since the last one, for what the player sees and holds */
bool greeted;
bool openedOnce;
bool featuresReady;
Input controller; /* all of it */
Input input;      /* what the quick wheel leaves for the features and the menu */
uint32_t ofGame;  /* buttons that went down before they could be for a hotkey, until they are let go of */
uint32_t ofHold;  /* those that only the hotkeys get, until they are let go of */
Input takenInput; /* for the feature that takes the controller */
Navigation navigation;

const Item *typedItem; /* the number that the keyboard is open for */
RowPath typedPath;     /* its row */

/* After typing, until the player let go of the buttons that they used on the keyboard. */
bool waitsForRelease;
uint32_t typedAt; /* the last frame with the keyboard */

/* There is a tick after each script, and none while the scripts stand still. */
bool hasFrameAdvanced() {
    const auto count = natives::frameCount.call<int32_t>();
    if (count == lastFrameCount) {
        return false;
    }
    countFrames(frames == 0 ? 1 : static_cast<uint32_t>(count - lastFrameCount));
    lastFrameCount = count;
    return true;
}

/* While the player is not in the middle of a change, such as holding a button to move a slider. They may close the game
 * without closing the menu, so this does not wait for long. */
bool isTimeToSaveInMenu() {
    constexpr uint32_t framesBetween = 30;
    return frames % framesBetween == 0 && !input.isHeld(navigation.usedButtons()) && !isPickingColor();
}

/* A feature may change them too, such as with a hotkey, and nothing tells when it did. */
bool isTimeToSave() {
    constexpr uint32_t framesBetween = 300;
    return navigation.isOpen() ? isTimeToSaveInMenu() : frames % framesBetween == 0;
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
        updateOutfits();
        updatePropSpawning();
        updateVehicleSpawning();
        updateTeleport();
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

/* Without frames, such as while the game loads, nobody would give the buttons and the sticks back. */
bool hasFramesNow() {
    constexpr int32_t mostReads = 60;
    return pad.readsSinceTick.load() < mostReads;
}

/* What the game does not get of these buttons because of the hotkeys. */
uint32_t hiddenForHotkeys(uint32_t held) {
    const uint32_t afterR3 = (held & buttons::r3) != 0 ? pad.hiddenHold.load() : 0;
    return afterR3 | (areAllHeld(held, pad.hotkeyHold.load()) ? pad.hotkeys.load() : 0);
}

/* The game goes by how far L2 and R2 are pulled, and not by their buttons. */
void hidePulls(GamePad &read, int32_t controllerId) {
    if (controllerId != pad.id.load() || isGamePaused()) {
        return;
    }
    const uint32_t now = hasFramesNow() ? pad.featureButtons.load() | hiddenForHotkeys(read.buttons) : 0;
    const uint32_t hidden = pad.hidden.load() | now;
    if ((hidden & buttons::l2) != 0) {
        read.l2 = 0;
    }
    if ((hidden & buttons::r2) != 0) {
        read.r2 = 0;
    }
}

/* `part` is how much of a movement of the right stick the game sees. */
PadAnswer answerPad(uint32_t hidden, Stick left, Stick right, float part) {
    constexpr float untouched = 40.0F;
    constexpr float middle = 128.0F;
    const Vec3 way = {.x = static_cast<float>(right.x), .y = static_cast<float>(right.y)};
    const float length = way.length();
    const float shown = length > untouched ? (untouched + ((length - untouched) * part)) / length : 1.0F;
    return {
        .hidden = hidden,
        .leftX = static_cast<uint8_t>(middle + static_cast<float>(left.x)),
        .leftY = static_cast<uint8_t>(middle + static_cast<float>(left.y)),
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

/* Once, in the message box of the game: this one may take its turn. */
void greet() {
    char buttons[64];
    TextWriter combo(buttons);
    writeOpenComboHelp(combo);
    if (showHelp({"~b~{1}~s~ v{2} loaded~n~Press {3} to open", version::menuName, version::menu, combo.text()})) {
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

/* The buttons that a feature uses together with R3. */
uint32_t claimedButtons() {
    const HideRule rule = pad.hideRule.load();
    return (rule.holder & buttons::r3) != 0 ? rule.hidden : 0;
}

/* Returns whether the player used a row on it. */
bool updateQuickWheel(bool canShow) {
    if (isArrangingWheel()) {
        const uint32_t others = takeApiButtons();
        controller.held |= others;
        controller.pressed |= others;
    }
    const WheelFrame frame = updateWheel(controller, {
                                                         .canShow = canShow,
                                                         .isMenuOpen = navigation.isOpen(),
                                                         .openCombo = navigation.openCombo(),
                                                         .hotkeyGuard = hotkeyGuard(),
                                                         .claimed = claimedButtons(),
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

/* While the player holds the buttons of something beside the menu, such as of a wheel that it shows, it may use all
 * others too. It only knows of those that the game gets. */
bool canUseHotkeys(bool canShow) {
    const bool isHeldForWheel = ((controller.held ^ input.held) & hotkeyHold()) != 0;
    const uint32_t hidden = pad.hidden.load() | hiddenForHotkeys(controller.held);
    const bool isHeldForOthers = areOthersInUse(controller.held & ~hidden);
    return canShow && !navigation.isOpen() && !isTyping() && !isHeldForWheel && !isHeldForOthers;
}

/* Tells the hook of the controller what the game does not get from now on. What the game has already stays there, or
 * the player would stop aiming when R3 goes down. */
void shareHotkeys(bool canUse) {
    const uint32_t held = controller.held;
    const uint32_t hold = hotkeyHold();
    const uint32_t hidden = canUse && usedHotkeys() != 0 ? hiddenHoldButton() : 0;
    const bool isR3Held = (held & buttons::r3) != 0;
    const uint32_t forHotkeys = (canUse && areAllHeld(held, hold) ? ~0U : 0) | (isR3Held ? hidden : 0);
    ofGame = held & (ofGame | ~forHotkeys);
    ofHold = held & (ofHold | (isR3Held ? hidden & ~ofGame : 0));
    pad.hotkeyHold.store(canUse ? hold : 0);
    pad.hotkeyGuard.store(canUse ? hotkeyGuard() : 0);
    pad.hotkeys.store(usedHotkeys() & ~ofGame);
    pad.hiddenHold.store(hidden & ~ofGame);
}

/* Returns whether the player used one. */
bool updateHotkeys(bool canShow) {
    makeRoomForOthers(claimedButtons());
    const bool canUse = canUseHotkeys(canShow);
    shareHotkeys(canUse);
    const bool opensMenu = hotkeyGuard() == 0 && isCompleted(controller, navigation.openCombo());
    if (!canUse || opensMenu || !areAllHeld(input.held, hotkeyHold())) {
        return false;
    }
    const RowPath path = pressedHotkey(input);
    input = withoutButtons(input, usedHotkeys() & ~ofGame);
    if (!path) {
        return false;
    }
    if (const RowUse use = useHotkey(path); use.result == UsedRow::Opens) {
        navigation.openAt({use.page.steps, use.page.stepCount});
    }
    return true;
}

void typeNumber(const Item &item, const RowPath &path) {
    char number[32];
    TextWriter start(number);
    writeTyped(item, start);
    typedItem = &item;
    typedPath = path;
    typeText(item.labelText(), start.text(), [](const char *text) {
        const uint32_t before = hashOfValue(*typedItem);
        if (!setTyped(*typedItem, text)) {
            showNotice("That is not a number that fits here");
        } else if (hashOfValue(*typedItem) != before) {
            noteUse(typedPath);
        }
    });
}

/* Returns whether the menu was closed. */
bool updateNavigation(bool canShow) {
    navigation.setOpenCombo(openComboButtons());
    navigation.setSearchButton(searchButton());
    navigation.setAddButton(addRowButton());
    navigation.setHotkeyGuard(hotkeyGuard());
    navigation.setTyping(areKnown(needs<typingNeeds>));
    navigation.setCategories(config.theme.style == static_cast<int32_t>(MenuStyle::Categories));
    if (navigation.isOpen() && isHeldByKeyboard(canShow)) {
        return false;
    }
    if (canShow) {
        const uint32_t others = takeApiButtons();
        Input all = input;
        all.held |= others;
        all.pressed |= others;
        const NavigationEvents events = navigation.update(all, frameTime);
        answerUse(events);
        noteUses(navigation, events);
        if (events.moved) {
            endReadNotice();
        }
        if (events.closed) {
            endNoticeOfMenu();
        }
        if (events.opened && !openedOnce) {
            openedOnce = true;
            log("[ol] menu opened");
        }
        if (events.searched) {
            typeText("Search", lastSearch(),
                     [](const char *text) { navigation.show(search(navigation.searchedPage(), text)); });
        }
        if (events.typed) {
            typeNumber(*events.typed, events.path);
        }
        if (events.colored) {
            pickColor(*events.colored, events.path, navigation);
        }
        if (events.added) {
            showAddTo(navigation);
        }
        if (events.located) {
            endReadNotice();
            if (!navigation.goToOrigin()) {
                showNotice("This row is not there now");
            }
        }
        const bool wasOpen = navigation.isOpen();
        followRequests(navigation);
        followColorRequest(navigation);
        return events.closed || (wasOpen && !navigation.isOpen());
    }
    const bool closed = navigation.isOpen();
    navigation.close();
    endUse();
    return closed;
}

void updatePace() {
    constexpr uint64_t each = 33'333; /* microseconds */
    const uint64_t now = clockMicroseconds();
    const uint64_t passed = now - pacedAt;
    pacedAt = now;
    const uint64_t part = passed == 0 || passed > each ? each : passed; /* without a clock, frames are counted */
    pacedPart += part;
    constexpr uint64_t longest = 100'000; /* also after a time without scripts */
    frameTime = static_cast<float>(passed == 0 ? each : clamp<uint64_t>(passed, 0, longest)) * 1e-6F;
    if (pacedPart >= each) {
        pacedPart -= each;
        paced++;
    }
}

/* The player has to choose now, so the game waits. The scripts, and the menu with them, would not run in a real pause.
 */
void updateSpeed() {
    const bool hasToChoose = isWheelShown() || (navigation.isOpen() && navigation.top().page->isWindow);
    if (hasToChoose && isPlayerAlive()) {
        World::slowDown(World::slowest);
    }
    updateGameSpeed(isInPlay() && !isLeaving());
}

/* What the user chose is saved before the features stop, as they switch their options off. */
void leaveWhenAsked(bool canShow) {
    if (!canShow || isTyping() || Player::isTeleporting() || !agreeToLeave()) {
        return;
    }
    navigation.close();
    cancelColorPicker();
    resetMovement();
    endUse();
    menuOpen.store(false);
    updateWatcher(); /* tells the features that the menu closed */
    saveSettings();
    startLeaving();
}

void runFrame() {
    /* Many natives need a running script: what they make is that script's, and some crash without one. */
    const ScriptScope script;
    frames++;
    updatePace();
    readInput();
    updatePlay();
    updateKeyboard();

    /* The open menu takes over the controller, so it may only be open while it is on screen. */
    leaveWhenAsked(isInPlay() && isRenderReady());
    const bool canShow = isInPlay() && isRenderReady() && !isLeaving();
    const bool usedWheel = updateQuickWheel(canShow);
    const bool usedHotkey = updateHotkeys(canShow);
    nextHiddenButtons = 0;
    nextReturnedButtons = 0;
    nextStickPart = wholeStick;
    nextPretendedStick = {};
    const Input all = input;
    input = withoutButtons(input, ofHold | (navigation.isOpen() ? navigation.usedButtons() : 0));
    takenInput = input;
    if (isControllerTaken) {
        input = {}; /* also for the features that come before the one that takes it */
    }
    isControllerTaken = false;
    runFeatures();
    input = all;
    pad.featureButtons.store(nextHiddenButtons);
    pad.returnedButtons.store(nextReturnedButtons);
    pad.rightStickPart.store(nextStickPart);
    pad.pretendedStick.store(nextPretendedStick);
    pad.isTaken.store(isControllerTaken);
    pad.readsSinceTick.store(0);

    const bool closedByPlayer = updateNavigation(canShow);
    const bool closedByAnswer = followQuestion(navigation, canShow);
    followQuickAccess(navigation);
    updateFeedback(frameTime);
    if (!isLeaving()) {
        updateExternalPad();
        requestUpdateCheck();
    }
    const bool closedByOther = !isLeaving() && updateApi(navigation, canShow);
    followMenuWithColorPicker(navigation);
    pad.colorStick.store(isPickingColor());
    if (canShow && !greeted && !navigation.isOpen()) {
        greet();
    }
    openCombo.store(canShow ? navigation.openCombo() : 0);
    menuOpen.store(navigation.isOpen());
    menuButtons.store(navigation.usedButtons());

    fitOffsets(config.theme);
    if (!isLeaving() &&
        (closedByPlayer || closedByAnswer || closedByOther || usedWheel || usedHotkey || isTimeToSave())) {
        saveSettings();
    }

    navigation.setVisibleRows({
        .usual = Panel::fittingRows(config.theme),
        .besideCategories = Panel::rowsBeside(config.theme, navigation.firstPageRows()),
        .inWindow = Panel::fittingRows(windowTheme(config.theme, mostRows)),
    });
    const Movement movement = updateMovement(navigation, config.theme, frameTime);
    updatePreview(navigation, config.theme, movement.opacity);
    updateHeader();
    updateLanguage();
    updateSpeed();
    publishView(navigation, config.theme, movement);
    setSceneBlur(navigation.isOpen() || movement.opacity > 0.0F);
    if (isLeaving() && continueLeaving()) {
        startup.store(Startup::Gone);
        tellGone();
    }
}

void noteButtons(uint32_t held) {
    const uint32_t combo = openCombo.load();
    const bool isCombo = combo != 0 && (held & combo) == combo;
    const ButtonsSeen seen = isCombo ? ButtonsSeen::Combo : ButtonsSeen::Controller;
    if (startup.load() == Startup::Done && buttonsSeen.load() < seen) {
        buttonsSeen.store(seen);
        log(isCombo ? "[ol] the buttons that open the menu were pressed" : "[ol] controller read");
    }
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

} // namespace

const Host *host() {
    return activeHost;
}

uint32_t frameNumber() {
    return frames;
}

uint32_t pacedFrames() {
    return paced;
}

bool isMenuOpen() {
    return menuOpen.load();
}

uint32_t openMenuButtons() {
    return openComboButtons();
}

const Item *selectedItem() {
    const Navigation::Level &level = navigation.top();
    const List<const Item> items = level.page->items;
    return isMenuOpen() && items.contains(level.cursor) ? &items[level.cursor] : nullptr;
}

bool isPageOpen(const Page &page) {
    if (navigation.isOpenForWindow()) {
        return navigation.top().page == &page;
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Navigation::Level &level : navigation.levels()) {
        if (level.page == &page && navigation.isOpen()) {
            return true;
        }
    }
    return false;
}

const Input &padInput() {
    return input;
}

void hideWhileHeld(uint32_t holder, uint32_t hidden) {
    pad.hideRule.store({.holder = holder, .hidden = hidden});
}

void hideButtons(uint32_t buttons) {
    nextHiddenButtons |= buttons;
}

void returnButtons(uint32_t buttons) {
    nextReturnedButtons |= buttons;
}

void slowRightStick(float part) {
    nextStickPart = clamp(part, 0.0F, wholeStick);
}

void pretendRightStick(Stick stick) {
    nextPretendedStick = stick;
}

const Input &takeController() {
    isControllerTaken = true;
    hideButtons(~(buttons::options | ofSystem));
    input = {};
    return takenInput;
}

void startCore(const Host *host) {
    activeHost = host;
    lastFrameCount = -1;
    frames = 0;
    paced = 0;
    pacedAt = 0;
    pacedPart = 0;
    tickGate.reset();
    pad.id.store(noController);
    pad.readsOfOthers.store(0);
    pad.held.store(0);
    pad.pressed.store(0);
    pad.sticks.store({});
    pad.hidden.store(0);
    pad.hideRule.store({});
    pad.featureButtons.store(0);
    pad.returnedButtons.store(0);
    pad.rightStickPart.store(wholeStick);
    pad.pretendedStick.store({});
    pad.isTaken.store(false);
    pad.readsSinceTick.store(0);
    pad.wheelCombo.store(0);
    pad.wheelButtons.store(0);
    pad.hotkeyHold.store(0);
    pad.hotkeyGuard.store(0);
    pad.hotkeys.store(0);
    pad.hiddenHold.store(0);
    pad.wheelStick.store(false);
    pad.colorStick.store(false);
    buttonsSeen.store(ButtonsSeen::Nothing);
    menuOpen.store(false);
    menuButtons.store(navigationButtons);
    renderSeen.store(false);
    controller = {};
    input = {};
    ofGame = 0;
    ofHold = 0;
    takenInput = {};
    isControllerTaken = false;

    if (menuDefinition.prepare) {
        menuDefinition.prepare();
    }
    resetLanguage();
    resetThemes();
    loadSettings(host->settings, host->settingsLength);
    discardGoneRows();
    fitOffsets(config.theme);
    resetView();
    resetRendering();
    resetSceneBlur();
    resetPreview();
    resetPlay();
    resetGameSpeed();
    resetHelp();
    resetFeedback();
    resetQuestion();
    resetMovement();
    resetKeyboard();
    resetColorPicker();
    resetMusic();
    forgetMade();
    resetPersonSpawning();
    resetClothes();
    resetOutfits();
    resetPropSpawning();
    resetVehicleSpawning();
    resetTeleport();
    resetTasks();
    resetWatcher();
    resetShortcuts();
    resetButtonUse();
    resetWheel();
    resetHotkeys();
    resetApi();
    resetExternalPad();
    resetScriptSlot();
    resetLeaving();
    waitsForRelease = false;
    greeted = false;
    openedOnce = false;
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
    /* All scripts run on one thread. Should the game ever use another one too, that does not get in meanwhile. */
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

void ol_core_external_pad(GamePad *read, int32_t controllerId) {
    /* Without a controller the game stands still, and then no other hook may start the core. */
    if (startup.load() == Startup::Done || (!read->isConnected && ensureStarted())) {
        addExternalPad(*read, controllerId);
        hidePulls(*read, controllerId);
    }
}

PadAnswer ol_core_pad(uint32_t held, int8_t leftX, int8_t leftY, int8_t rightX, int8_t rightY, int32_t controllerId) {
    endStaleSlowMotion();
    const Stick left = {.x = leftX, .y = leftY};
    const Stick right = {.x = rightX, .y = rightY};
    const Sticks sticks = {.left = left, .right = right};
    if (startup.load() == Startup::Gone || !listensTo(controllerId, held, sticks)) {
        return answerPad(0, left, right, wholeStick);
    }
    noteButtons(held);
    const uint32_t previous = pad.held.exchange(held);
    pad.pressed.fetchOr(held & ~previous);
    pad.sticks.store(sticks);

    if (isGamePaused()) {
        pad.pressed.store(0); /* they were for the pause menu */
        pad.hidden.store(0);
        return answerPad(0, left, right, wholeStick);
    }

    uint32_t hidden = pad.hidden.load() & ~pad.returnedButtons.load();
    if (menuOpen.load()) {
        hidden |= menuButtons.load();
    }
    const bool isForHotkey = areAllHeld(held, pad.hotkeyGuard.load());
    if (const uint32_t combo = openCombo.load(); !isForHotkey && areAllHeld(held, combo)) {
        hidden |= combo;
    }
    const uint32_t wheel = pad.wheelCombo.load();
    if (!isForHotkey && (held & wheel) == wheel && (held & ~previous & wheel) != 0) {
        hidden |= wheel;
    }
    hidden |= pad.wheelButtons.load();
    if (const HideRule rule = pad.hideRule.load(); (held & rule.holder) != 0) {
        hidden |= rule.hidden;
    }
    const bool hasFrames = hasFramesNow();
    if (hasFrames) {
        hidden |= pad.featureButtons.load() | hiddenForHotkeys(held);
    }
    /* A hidden button stays hidden until it is released, so that the game does not see the press that
     * closes the menu. */
    pad.hidden.store(hidden & held);

    if (!hasFrames) {
        return answerPad(hidden, left, right, wholeStick);
    }
    pad.readsSinceTick.store(pad.readsSinceTick.load() + 1);
    const bool isTaken = pad.isTaken.load();
    const Stick shownLeft = isTaken || pad.colorStick.load() ? Stick{} : left;
    if (const Stick pretended = pad.pretendedStick.load(); pretended.x != 0 || pretended.y != 0) {
        return answerPad(hidden, shownLeft, pretended, wholeStick);
    }
    return isTaken || pad.wheelStick.load() ? answerPad(hidden, shownLeft, {}, wholeStick)
                                            : answerPad(hidden, shownLeft, right, pad.rightStickPart.load());
}
}

} // namespace ol
