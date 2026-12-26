#include <algorithm>
#include <cstddef>
#include <string>

#include <dlfcn.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#ifdef OL_CHECK_ONLY
#include "ol_loader/diagnose.hpp"
#endif
#ifdef OL_CODE_TEST
#include "ol_loader/code_test.hpp"
#endif
#ifdef OL_HOOK_TEST
#include "ol_loader/hook_test.hpp"
#endif
#ifdef OL_SLOT_TEST
#include "ol_loader/slot_test.hpp"
#endif
#ifdef OL_WRITE_TEST
#include "ol_loader/write_test.hpp"
#endif
#include "ol_loader/files.hpp"
#include "ol_loader/inject.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/verify.hpp"
#include "ol_loader/wait.hpp"
#include "ol_version.hpp"

extern "C" {
int32_t sceKernelGetCpuTemperature(int32_t *degrees);
int32_t sceKernelGetSocSensorTemperature(int32_t sensor, int32_t *degrees);
}

using namespace ol;
using namespace ol::loader;

namespace {

/* In percent. Only one of the system's libraries has the function, and it may not be there. */
std::optional<int32_t> readFanSpeed() {
    using GetDuty = int32_t(uint16_t *duty, void *details);
    constexpr int32_t fullDuty = 1024;
    static auto *const getDuty = [] {
        void *const library = dlopen("libkernel_sys.sprx", RTLD_LAZY);
        return reinterpret_cast<GetDuty *>(library ? dlsym(library, "sceKernelGetCurrentFanDuty") : nullptr);
    }();
    uint16_t duty = 0;
    std::array<uint64_t, 16> details = {}; /* not known what it writes there */
    if (!getDuty || getDuty(&duty, details.data()) != 0 || duty > fullDuty) {
        return std::nullopt;
    }
    return (duty * 100 + (fullDuty / 2)) / fullDuty;
}

/* For some time after a teleport starts, logs once per second how far the game and the menu are. */
class TeleportWatcher {
  public:
    TeleportWatcher(const Game &game, uint64_t shared) : game_(game), shared_(shared) {}

    void start() { polls_ = longest; }

    /* Every 50 ms. */
    void poll() {
        if (polls_ == 0) {
            return;
        }
        const auto frame = game_.process.read<uint32_t>(game_.address(addresses::frameIndex));
        changes_ += frame && *frame != last_ ? 1 : 0;
        last_ = frame.value_or(last_);
        if (--polls_ % pollsPerSecond != 0) {
            return;
        }
        if (!frame) {
            log("watch: the game cannot be read");
            return;
        }
        log("watch: frame changes ", changes_, ", controller ", number(offsetof(SharedBlock, controllerCalls)), ", ticks ",
            number(offsetof(SharedBlock, ticksStarted)), "/", number(offsetof(SharedBlock, ticksDone)), ", loading ",
            variable(addresses::loading), ", focus ", variable(addresses::focus), ", warp ", variable(addresses::warp) & 0xffU);
        changes_ = 0;
    }

  private:
    static constexpr uint32_t pollsPerSecond = 20;
    static constexpr uint32_t longest = 40 * pollsPerSecond;

    [[nodiscard]] uint32_t number(size_t place) const { return game_.process.read<uint32_t>(shared_ + place).value_or(0); }
    [[nodiscard]] uint32_t variable(AddressId id) const {
        return game_.process.read<uint32_t>(game_.address(id)).value_or(0);
    }

    const Game &game_;
    uint64_t shared_;
    uint32_t polls_ = 0;
    uint32_t last_ = 0;
    uint32_t changes_ = 0;
};

/* Logs when the game draws no new frames, to tell a freeze from a long loading time. Leaving the game also counts. */
class StallWatcher {
  public:
    explicit StallWatcher(const Game &game)
        : process_(game.process), frameIndex_(game.address(addresses::frameIndex)) {}

    /* Every 50 ms. */
    void poll() {
        constexpr uint32_t pollsPerSecond = 20;
        constexpr uint32_t longest = 3 * pollsPerSecond;
        const auto frame = process_.read<uint32_t>(frameIndex_);
        if (!frame) {
            return;
        }
        if (*frame == last_) {
            if (++still_ == longest) {
                log("game: no new frame for 3 seconds");
            }
            return;
        }
        if (still_ >= longest) {
            log("game: goes on after about ", still_ / pollsPerSecond, " seconds");
        }
        last_ = *frame;
        still_ = 0;
    }

  private:
    Process process_;
    uint64_t frameIndex_;
    uint32_t last_ = 0;
    uint32_t still_ = 0;
};

/* Does the file work for the core, which leaves its log and settings in the shared block. */
class CoreMailbox {
  public:
    CoreMailbox(const Process &process, uint64_t shared) : process_(process), shared_(shared) {}

    /* Returns whether a teleport has started. */
    bool poll() {
        const bool hasStarted = copyLog();
        copySettings();
        if (canTell_ && polls_++ % pollsBetweenReadings == 0) {
            tellReadings();
        }
        return hasStarted;
    }

  private:
    static constexpr uint32_t pollsBetweenReadings = 40;

    /* Not again after a write that was refused. */
    void tellReadings() {
        constexpr int32_t firstSensor = 0;
        int32_t cpu = 0;
        int32_t chip = 0;
        if (sceKernelGetCpuTemperature(&cpu) == 0 &&
            !process_.write(shared_ + offsetof(SharedBlock, cpuTemperature), bytesOf(cpu))) {
            log("readings: the system does not let the loader write, so the menu gets no temperatures");
            canTell_ = false;
            return;
        }
        if (sceKernelGetSocSensorTemperature(firstSensor, &chip) == 0) {
            static_cast<void>(process_.write(shared_ + offsetof(SharedBlock, chipTemperature), bytesOf(chip)));
        }
        if (const auto fan = readFanSpeed()) {
            static_cast<void>(process_.write(shared_ + offsetof(SharedBlock, fanSpeed), bytesOf(*fan)));
        }
    }

    [[nodiscard]] std::optional<uint32_t> readNumber(size_t place) const {
        return process_.read<uint32_t>(shared_ + place);
    }

    bool copyLog() {
        bool hasStarted = false;
        using Line = std::array<char, SharedBlock::logLineSize>;
        constexpr uint32_t lineCount = SharedBlock::logLineCount;
        const uint32_t tail = readNumber(offsetof(SharedBlock, logTail)).value_or(0);
        if (tail <= logSeen_) {
            return false;
        }
        for (uint32_t i = std::max(logSeen_, tail > lineCount ? tail - lineCount : 0); i < tail; i++) {
            const uint64_t place = offsetof(SharedBlock, logLines) + ((i % lineCount) * sizeof(Line));
            auto line = process_.read<Line>(shared_ + place);
            if (!line) {
                break;
            }
            line->back() = '\0';
            log("core: ", line->data());
            hasStarted = hasStarted || std::string_view(line->data()).starts_with("[ol] teleport: to ");
        }
        logSeen_ = tail;
        return hasStarted;
    }

    void copySettings() {
        const uint32_t sequence = readNumber(offsetof(SharedBlock, settingsSequence)).value_or(settingsSeen_);
        const uint32_t length = readNumber(offsetof(SharedBlock, settingsLength)).value_or(0);
        if (sequence == settingsSeen_ || length > SharedBlock::settingsCapacity) {
            return;
        }
        std::string text(length, '\0');
        const std::span bytes(reinterpret_cast<uint8_t *>(text.data()), text.size());
        if (!process_.readBytes(shared_ + offsetof(SharedBlock, settings), bytes)) {
            return;
        }
        const SettingsCopy copy = {
            .sequence = sequence,
            .text = text,
            .sequenceAfter = readNumber(offsetof(SharedBlock, settingsSequence)).value_or(0),
            .magic = readNumber(offsetof(SharedBlock, magic)).value_or(0),
        };
        if (!copy.isWhole()) {
            return;
        }
        if (replaceFile(files::settings, text)) {
            log("settings saved (", length, " bytes)");
        } else {
            log("settings: could not write ", files::settings);
        }
        settingsSeen_ = sequence;
    }

    Process process_;
    uint64_t shared_;
    uint32_t logSeen_ = 0;
    uint32_t settingsSeen_ = 0;
    uint32_t polls_ = 0;
    bool canTell_ = true;
};

/* A waiting loader is easy to send twice, and two of them would both patch the game. The lock goes
 * away with the process that holds it. */
bool isOnlyLoader() {
    const int file = open(files::lock, O_CREAT | O_RDWR, 0666);
    return file < 0 || flock(file, LOCK_EX | LOCK_NB) == 0;
}

} // namespace

#ifdef OL_HOOK_TEST

namespace {

const char *textOf(HookResult result) {
    switch (result) {
    case HookResult::Works:
        return "Hook test PASSED. Everything is put back.";
    case HookResult::Failed:
        return "Hook test FAILED. Everything is put back.";
    case HookResult::NotTried:
        return "Hook test NOT RUN. Be in story mode, cheats off. Game unchanged.";
    case HookResult::NotCalled:
        return "Hook test FAILED: the game did not use the hook. Put back.";
    case HookResult::NoAnswer:
        return "Hook test FAILED: no answer from the game. Put back.";
    case HookResult::Stuck:
        return "Hook test FAILED: it got stuck. Restart the game.";
    case HookResult::LeftOver:
        return "Hook test: some memory is left over. Restart the game later.";
    case HookResult::NotUnhooked:
        return "Hook test: the hook is still in place. Restart the game.";
    case HookResult::NotReleased:
        return "Hook test: the game is still paused. Close it.";
    case HookResult::NotRestored:
        break;
    }
    return "Hook test: could not put the game back. It will close.";
}

} // namespace

int main() {
    log("hook test 4: ", version::menuName, " ", version::menu, ", a routine in the controller slot for 10 seconds");
    if (!isOnlyLoader()) {
        log("hook test: the menu or a check is already running; exiting");
        notify("Already running.");
        return 0;
    }
    if (!gainDebuggerRights()) {
        log("hook test: FAILED, no debugger rights; nothing was done");
        notify("Hook test failed: no debugger rights.");
        return 1;
    }
    const Game game = checkGame().game;
    if (!game.build || game.base == 0 || !checkRoutines(game)) {
        log("hook test: NOT RUN, no known game version is running; nothing was done");
        notify("Hook test not run: start the game first.");
        return 1;
    }
    log("hook test: ", game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base});
    notify("Hook test 1/3: pausing the game for a moment.");
    const HookResult result = testHook(game);
    constexpr useconds_t after = 10'000'000;
    usleep(after); /* whether the game goes on */
    log("hook test: 10 seconds later the game is ", game.process.isGone() ? "GONE" : "still running");
    log("hook test: DONE. ", textOf(result));
    notify(textOf(result));
    return result == HookResult::Works ? 0 : 1;
}

#elif defined(OL_SLOT_TEST)

int main() {
    log("slot test 3b: ", version::menuName, " ", version::menu, ", the render slot in read-only data of the game");
    if (!isOnlyLoader()) {
        log("slot test: the menu or a check is already running; exiting");
        notify("Already running.");
        return 0;
    }
    if (!gainDebuggerRights()) {
        log("slot test: FAILED, no debugger rights; nothing was done");
        notify("Slot test failed: no debugger rights.");
        return 1;
    }
    const Game game = checkGame().game;
    if (!game.build || game.base == 0 || !checkRoutines(game)) {
        log("slot test: NOT RUN, no known game version is running; nothing was done");
        notify("Slot test not run: start the game first.");
        return 1;
    }
    log("slot test: ", game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base});
    notify("Slot test 1/2: pausing the game for a moment.");
    const SlotResult result = testSlot(game);
    const char *text = "Slot test: could not clean up. Restart the game.";
    switch (result) {
    case SlotResult::Works:
        text = "Slot test PASSED. Everything is put back.";
        break;
    case SlotResult::Unproven:
        text = "Slot test: write accepted, but not proven. Game unchanged.";
        break;
    case SlotResult::Refused:
        text = "Slot test FAILED: write refused. Game unchanged.";
        break;
    case SlotResult::NoEffect:
        text = "Slot test FAILED: writes have no effect. Game unchanged.";
        break;
    case SlotResult::NotTried:
        text = "Slot test NOT RUN. Game unchanged.";
        break;
    case SlotResult::NotAttached:
        text = "Slot test FAILED: could not attach. Game unchanged.";
        break;
    case SlotResult::NotReleased:
        text = "Slot test: the game is still paused. Close it.";
        break;
    case SlotResult::NotRestored:
        break;
    }
    if (result != SlotResult::NotReleased) {
        notify("Slot test 2/2: game goes on. Watching it for 10 seconds.");
    }
    constexpr useconds_t after = 10'000'000;
    usleep(after); /* whether the game goes on */
    log("slot test: 10 seconds later the game is ", game.process.isGone() ? "GONE" : "still running");
    log("slot test: DONE. ", text);
    notify(text);
    return result == SlotResult::Works ? 0 : 1;
}

#elif defined(OL_CODE_TEST)

int main() {
    log("code test 2: ", version::menuName, " ", version::menu, ", two instructions in new memory of the game");
    if (!isOnlyLoader()) {
        log("code test: the menu or a check is already running; exiting");
        notify("Already running.");
        return 0;
    }
    if (!gainDebuggerRights()) {
        log("code test: FAILED, no debugger rights; nothing was done");
        notify("Code test failed: no debugger rights.");
        return 1;
    }
    const Game game = checkGame().game;
    if (!game.build || game.base == 0 || !checkRoutines(game)) {
        log("code test: NOT RUN, no known game version is running; nothing was done");
        notify("Code test not run: start the game first.");
        return 1;
    }
    log("code test: ", game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base});
    notify("Code test starts.");
    const CodeResult result = testCode(game);
    const char *text = "Code test: could not put the game back. It will close.";
    switch (result) {
    case CodeResult::Works:
        text = "Code test PASSED. Everything is put back.";
        break;
    case CodeResult::Failed:
        text = "Code test FAILED. Everything is put back.";
        break;
    case CodeResult::NotTried:
        text = "Code test NOT RUN. Game unchanged.";
        break;
    case CodeResult::NotCleaned:
        text = "Code test: some memory is left over. Restart the game.";
        break;
    case CodeResult::NotReleased:
        text = "Code test: the game is still paused. Close it.";
        break;
    case CodeResult::NotRestored:
        break;
    }
    constexpr useconds_t after = 10'000'000;
    usleep(after); /* whether the game goes on */
    log("code test: 10 seconds later the game is ", game.process.isGone() ? "GONE" : "still running");
    log("code test: DONE. ", text);
    notify(text);
    return result == CodeResult::Works ? 0 : 1;
}

#elif defined(OL_WRITE_TEST)

int main() {
    log("write test 1b, attached: ", version::menuName, " ", version::menu, ", a few bytes in unused data of the game");
    if (!isOnlyLoader()) {
        log("write test: the menu or a check is already running; exiting");
        notify("Already running.");
        return 0;
    }
    if (!gainDebuggerRights()) {
        log("write test: FAILED, no debugger rights; nothing was written");
        notify("Write test failed: no debugger rights.");
        return 1;
    }
    const Game game = checkGame().game;
    if (!game.build || game.base == 0 || !checkRoutines(game)) {
        log("write test: NOT RUN, no known game version is running; nothing was written");
        notify("Write test not run: start the game first.");
        return 1;
    }
    log("write test: ", game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base});
    notify("Write test starts.");
    const WriteResult result = testWrite(game);
    const char *text = "Write test: could not clean up. Restart the game.";
    switch (result) {
    case WriteResult::Works:
        text = "Write test PASSED. Everything is put back.";
        break;
    case WriteResult::NoEffect:
        text = "Write test FAILED: writes have no effect. Game unchanged.";
        break;
    case WriteResult::NotTried:
        text = "Write test NOT RUN: no safe place. Game unchanged.";
        break;
    case WriteResult::NotAttached:
        text = "Write test FAILED: could not attach. Game unchanged.";
        break;
    case WriteResult::NotReleased:
        text = "Write test: the game is still paused. Close it.";
        break;
    case WriteResult::NotRestored:
        break;
    }
    constexpr useconds_t after = 5'000'000;
    usleep(after); /* whether the game goes on */
    log("write test: 5 seconds later the game is ", game.process.isGone() ? "GONE" : "still running");
    log("write test: DONE. ", text);
    notify(text);
    return result == WriteResult::Works ? 0 : 1;
}

#elif defined(OL_CHECK_ONLY)

/* Goes through what the menu needs before it writes anything. Each step is in the log before it starts. */
int main() {
    log("check: ", version::menuName, " ", version::menu, ", check only: the game is not changed");
    if (!isOnlyLoader()) {
        log("check: the menu or another check is already running; exiting");
        notify("Already running.");
        return 0;
    }
    log("check 1/5: debugger rights");
    if (!gainDebuggerRights()) {
        log("check: FAILED, no debugger rights");
        notify("Check failed: no debugger rights.");
        return 1;
    }
    log("check: a first look at the game's memory");
    const Game seen = checkGame().game;
    diagnose(seen);
    if (seen.build && seen.base != 0 && !isCodeReadable(seen)) {
        log("check: the game's code cannot be read, so this goes by its data");
        const bool isListRight = checkRoutines(seen);
        notify("Checking the game's data. Go to story mode if you are not there.");
        const bool isInStory = waitForStoryMode(seen);
        log("check: DONE BY DATA, list ", isListRight ? "right" : "WRONG", ", story mode ", isInStory ? "found" : "NOT FOUND");
        notify(isListRight && isInStory ? "Data check passed. Nothing was changed." : "Data check failed. Nothing was changed.");
        return 0;
    }
    log("check 2/5: the game, its version and its known code");
    std::optional<Game> game = waitForGame();
    if (!game) {
        log("check: FAILED at the game");
        return 1;
    }
    log("check 3/5: the clock function");
    log("check: sceKernelGetProcessTime at ", Hex{game->process.systemFunction("sceKernelGetProcessTime")});
    log("check 4/5: the code with the natives");
    settleNatives(*game);
    log("check 5/5: story mode");
    if (!waitForStoryMode(*game)) {
        log("check: FAILED, no story mode");
        notify("Check failed: story mode was not found.");
        return 1;
    }
    log("check: ALL PASSED, nothing was changed");
    notify("Check passed. Nothing was changed.");
    return 0;
}

#else

namespace {

const char *textOf(LoadResult result) {
    switch (result) {
    case LoadResult::Loaded:
        return "The menu is in the game.";
    case LoadResult::NotTried:
        return "The menu was not loaded. Restart the game and send it again.";
    case LoadResult::Failed:
        return "The menu could not be loaded. The game is unchanged.";
    case LoadResult::LeftOver:
        break;
    }
    return "The menu could not be loaded. Restart the game.";
}

} // namespace

int main() {
    log(version::menuName, " ", version::menu, " (base ", version::base, ")");
    if (!isOnlyLoader()) {
        log("another loader is already running; exiting");
        notify("Already running.");
        return 0;
    }

    std::optional<Game> game = waitForGame();
    if (!game) {
        return 0;
    }
    if (!waitForStoryMode(*game)) {
        log("wait: never reached story mode; nothing was written");
        notify("Story mode did not start. Send the menu again.");
        return 0;
    }

    settleNatives(*game);
    const LoadedMenu menu = loadMenu(*game);
    if (menu.result != LoadResult::Loaded) {
        notify(textOf(menu.result));
        return 1;
    }

    CoreMailbox mailbox(game->process, menu.shared);
    StallWatcher watcher(*game);
    TeleportWatcher teleports(*game, menu.shared);
    constexpr useconds_t betweenPolls = 50'000;
    while (!game->process.isGone()) {
        if (mailbox.poll()) {
            teleports.start();
        }
        watcher.poll();
        teleports.poll();
        usleep(betweenPolls);
    }
    log("game exited");
    return 0;
}

#endif
