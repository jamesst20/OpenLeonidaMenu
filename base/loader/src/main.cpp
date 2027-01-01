#include <algorithm>
#include <cstddef>
#include <string>

#include <dlfcn.h>
#include <sys/stat.h>
#include <sys/thr.h>
#include <unistd.h>

#include <ps5/kernel.h>

#include "built_in_languages.hpp"
#include "ol_build.hpp"
#include "ol_loader/code_hooks.hpp"
#include "ol_loader/companion.hpp"
#include "ol_loader/external_input.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/handover.hpp"
#include "ol_loader/inject.hpp"
#include "ol_loader/languages.hpp"
#include "ol_loader/loader_lock.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/menu_api.hpp"
#include "ol_loader/music_player.hpp"
#include "ol_loader/remote.hpp"
#include "ol_loader/themes.hpp"
#include "ol_loader/update.hpp"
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

/* Does the file work for the core, which leaves its log and settings in the shared block. */
class CoreMailbox {
  public:
    CoreMailbox(const Process &process, uint64_t shared) : process_(process), shared_(shared) {}

    void poll() {
        copyLog();
        copySettings();
        if (polls_++ % pollsBetweenReadings == 0) {
            tellReadings();
        }
    }

  private:
    static constexpr uint32_t pollsBetweenReadings = 40;

    /* The next time will do when a write fails. */
    void tellReadings() const {
        constexpr int32_t firstSensor = 0;
        int32_t cpu = 0;
        int32_t chip = 0;
        if (sceKernelGetCpuTemperature(&cpu) == 0) {
            static_cast<void>(process_.write(shared_ + offsetof(SharedBlock, cpuTemperature), bytesOf(cpu)));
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

    void copyLog() {
        using Line = std::array<char, SharedBlock::logLineSize>;
        constexpr uint32_t lineCount = SharedBlock::logLineCount;
        const uint32_t tail = readNumber(offsetof(SharedBlock, logTail)).value_or(0);
        if (tail <= logSeen_) {
            return;
        }
        for (uint32_t i = std::max(logSeen_, tail > lineCount ? tail - lineCount : 0); i < tail; i++) {
            const uint64_t place = offsetof(SharedBlock, logLines) + ((i % lineCount) * sizeof(Line));
            auto line = process_.read<Line>(shared_ + place);
            if (!line) {
                break;
            }
            line->back() = '\0';
            log("core: ", line->data());
        }
        logSeen_ = tail;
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
};

/* Why this loader cannot take the place of the one that is there. */
const char *explain(LoaderLock::Turn turn) {
    using Turn = LoaderLock::Turn;
    switch (turn) {
    case Turn::TooOld:
        return "Already running, in a version that cannot be replaced. Restart the game, then send the menu again.";
    case Turn::NotNow:
        return "The menu in the game cannot be replaced now. Go back to the game, then send the menu again.";
    case Turn::CodeChanged:
        return "Another tool stands in the way of replacing the menu. Restart the game, then send the menu again.";
    case Turn::NoRoom:
        return "There is no room for one more menu, so this one stays. Restart the game to load the new one.";
    case Turn::Overtaken:
        return "A newer one waits.";
    case Turn::Starting:
    case Turn::Free:
    case Turn::MadeRoom:
        break;
    }
    return "Already running.";
}

/* A game that is not ready to be looked at has time until it is. */
bool hasRoomInGame() {
    const GameCheck check = checkGame();
    return check.state != GameState::Ready || hasRoomForCore(check.game);
}

/* Until story mode is up, also when the game closes on the way there and starts again. */
std::optional<Game> waitForStory(const LoaderLock &lock) {
    while (std::optional<Game> game = waitForGame(lock)) {
        switch (waitForStoryMode(*game, lock)) {
        case StoryWait::Ready:
            return game;
        case StoryWait::GameClosed:
            break;
        case StoryWait::Replaced:
            return std::nullopt;
        case StoryWait::TimedOut:
            notify("Story mode did not start. Send the menu again.");
            return std::nullopt;
        }
    }
    return std::nullopt;
}

/* It may still be starting when the loader is sent. Only call this in story mode: a game that is still starting does
 * not expect calls from outside. */
bool waitForRemoteCalls(const Process &process) {
    constexpr int mostSeconds = 20;
    for (int i = 0; i < mostSeconds; i++) {
        if (remote::isAvailable(process.id())) {
            return true;
        }
        if (i == 0) {
            log("wait: the game hides its code, and kstuff does not answer yet");
        }
        sleep(1);
    }
    return false;
}

struct Injected {
    LoadedCore core;
    Hooks hooks;
};

/* The place is told before the first hook, so that the next loader finds the menu even if this one ends right there. */
std::optional<Injected> inject(Game &game, LoaderLock &lock) {
    const std::optional<LoadedCore> core = loadCore(game);
    if (!core) {
        return std::nullopt;
    }
    lock.tellRunning({.game = game.process.id(), .trampolines = core->trampolines});
    std::optional<Hooks> hooks = game.process.hidesCode() ? installDataHooks(game, *core) : installHooks(game, *core);
    return hooks ? std::optional(Injected{.core = *core, .hooks = std::move(*hooks)}) : std::nullopt;
}

enum class End : uint8_t { GameClosed, Replaced };

/* Works for the menu until one of them happens. */
End serve(const Game &game, const Injected &menu, LoaderLock &lock, UpdateCheck &updateCheck,
          CompanionStart &companionStart) {
    const Process &process = game.process;
    const uint64_t shared = menu.core.shared;
    CoreMailbox mailbox(process, shared);
    const CodeHooks codeHooks(process, shared + offsetof(SharedBlock, codeHooks), menu.core.codeHooks);
    MusicPlayer music(process, shared + offsetof(SharedBlock, music), files::music);
    ThemePictures themes(process, shared + offsetof(SharedBlock, themes), files::themes);
    LanguageTexts languages(process, shared + offsetof(SharedBlock, languages), files::languages, builtInLanguages);
    MenuApi api(process, shared + offsetof(SharedBlock, api));
#if OL_TRACE >= 1
    api.passTraceFrom(shared + offsetof(SharedBlock, trace));
#endif
    ExternalInput input(process, shared + offsetof(SharedBlock, externalPad));
    Updates updates(process, shared + offsetof(SharedBlock, update), updateCheck, version::menu);
    CompanionLink companion(process, shared + offsetof(SharedBlock, companion), companionStart, files::companion);
    Handover handover(lock, process, shared + offsetof(SharedBlock, leave), menu.hooks, codeHooks);
    constexpr uint32_t stepsBetweenPolls = 5;
    bool hasController = true;
    for (uint32_t step = 0; !process.isGone(); step++) {
        const bool isPollDue = step % stepsBetweenPolls == 0;
        if (isPollDue) {
            mailbox.poll();
            codeHooks.poll();
            themes.poll();
            updates.poll();
            languages.poll();
            companion.poll();
            if (hasController && !isPadHookInPlace(game, menu.core)) {
                hasController = false;
                log("hooks: another tool now reads the controller before the menu");
            }
            if (handover.poll()) {
                mailbox.poll(); /* the last of the log and the settings */
                return End::Replaced;
            }
        }
        api.poll();
        input.poll();
        if (isPollDue || music.isPlaying()) {
            music.poll();
        }
        usleep(10'000);
    }
    return End::GameClosed;
}

/* So that it is there before the game, if the player had it on the last time. */
void startCompanion(CompanionStart &companion) {
    if (access(files::companion, F_OK) == 0 && companion.isThere() && !companion.connect()) {
        companion.start();
    }
}

int run(UpdateCheck &updateCheck, CompanionStart &companion) {
    using Turn = LoaderLock::Turn;
    constexpr long wholeProcess = -1;
    const int nameError = thr_set_name(wholeProcess, version::processName);
    mkdir(files::folder, 0777);
    LoaderLock lock(files::lock);
    const Turn turn = lock.waitForTurn({}, hasRoomInGame);
    const bool isMyTurn = turn == Turn::Free || turn == Turn::MadeRoom;
    /* Otherwise the log is still in use by the other loader. */
    if (isMyTurn) {
        startNewLog();
    }
    log(version::menuName, " ", version::menu, " (base ", version::base, "), Build ID ", version::build, ", firmware ",
        Hex{kernel_get_fw_version()});
    if (!isMyTurn) {
        log("another loader is already running; exiting: ", explain(turn));
        if (turn != Turn::Overtaken) {
            notify(explain(turn));
        }
        return 0;
    }
    if (nameError != 0) {
        log("process: could not be named ", version::processName, ", error ", nameError);
    }
    if (turn == Turn::MadeRoom) {
        log("lock: the loader before this one made room");
    }

    startCompanion(companion);
    std::optional<Game> game = waitForStory(lock);
    if (!game) {
        return 0;
    }
    if (const LoaderLock::Place &last = lock.lastMenu();
        last.game == game->process.id() && leadsToCore(*game, last.trampolines)) {
        log("hooks: the game still uses the menu at ", Hex{last.trampolines}, ", whose loader is gone");
        notify("A menu without its loader is still in the game. Restart the game, then send the menu again.");
        return 1;
    }
    if (game->process.hidesCode() && !waitForRemoteCalls(game->process)) {
        log("wait: no answer from kstuff; nothing was written");
        notify("This copy of the game needs kstuff. Load it, then send the menu again.");
        return 1;
    }

    const std::optional<Injected> menu = inject(*game, lock);
    if (!menu) {
        /* Each menu that was replaced keeps its memory until the game closes, so the room runs out at some point. */
        notify(turn == Turn::MadeRoom ? "There is no room for one more menu. Restart the game, then send it again."
                                      : "The menu could not be loaded. See loader.log.");
        return 1;
    }
    if (serve(*game, *menu, lock, updateCheck, companion) == End::Replaced) {
        log("handover: done, the memory of this menu stays until the game closes");
        lock.makeRoom(); /* the log is the next loader's from here on */
        return 0;
    }
    log("game exited");
    return 0;
}

} // namespace

int main() {
    /* These end last: they may have to wait for their threads, while the next loader already has the lock. */
    UpdateCheck updateCheck(version::updateUrl);
    CompanionStart companion(packedCompanion());
    return run(updateCheck, companion);
}
