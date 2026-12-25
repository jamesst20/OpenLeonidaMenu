#include <algorithm>
#include <cstddef>
#include <string>

#include <dlfcn.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "ol_loader/code_hooks.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/inject.hpp"
#include "ol_loader/kstuff.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/music_player.hpp"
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

/* A waiting loader is easy to send twice, and two of them would both patch the game. The lock goes
 * away with the process that holds it. */
bool isOnlyLoader() {
    const int file = open(files::lock, O_CREAT | O_RDWR, 0666);
    return file < 0 || flock(file, LOCK_EX | LOCK_NB) == 0;
}

/* The system calls in the game need it. It may start a moment after the loader. */
bool waitForKstuff() {
    constexpr int mostSeconds = 120;
    for (int i = 0; i < mostSeconds; i++) {
        if (kstuff::isAvailable()) {
            return true;
        }
        if (i == 0) {
            log("wait: the game hides its code, and kstuff does not answer yet");
        }
        sleep(1);
    }
    return false;
}

/* Puts the core into the game and points the hooks at it. */
std::optional<LoadedCore> inject(const Game &game) {
    if (!game.process.hidesCode()) {
        const std::optional<LoadedCore> core = loadCore(game);
        return core && installHooks(game, *core) ? core : std::nullopt;
    }
    std::optional<DataHooks> hooks = DataHooks::prepare(game);
    if (!hooks) {
        return std::nullopt;
    }
    const std::optional<LoadedCore> core =
        loadHiddenCore(game, [&](const LoadedCore &loaded) { return hooks->trampolines(loaded); });
    return core && hooks->install(game.process) ? core : std::nullopt;
}

} // namespace

int main() {
    log(version::menuName, " ", version::menu, " (base ", version::base, ")");
    if (!isOnlyLoader()) {
        log("another loader is already running; exiting");
        notify("Already running.");
        return 0;
    }

    const std::optional<Game> game = waitForGame();
    if (!game) {
        return 0;
    }
    const bool hidesCode = game->process.hidesCode();
    if (hidesCode && !waitForKstuff()) {
        log("wait: no kstuff; nothing was written");
        notify("This firmware needs kstuff. Nothing was changed.");
        return 1;
    }
    if (!waitForStoryMode(*game)) {
        log("wait: never reached story mode; nothing was written");
        notify("Story mode did not start. Send the menu again.");
        return 0;
    }

    const std::optional<LoadedCore> core = inject(*game);
    if (!core) {
        notify("The menu could not be loaded. See loader.log.");
        return 1;
    }

    CoreMailbox mailbox(game->process, core->shared);
    const CodeHooks codeHooks(game->process, core->shared + offsetof(SharedBlock, codeHooks), core->codeHooks);
    MusicPlayer music(game->process, core->shared + offsetof(SharedBlock, music), files::music);
    constexpr uint32_t stepsBetweenPolls = 5;
    for (uint32_t step = 0; !game->process.isGone(); step++) {
        const bool isPollDue = step % stepsBetweenPolls == 0;
        if (isPollDue) {
            mailbox.poll();
            if (hidesCode) {
                codeHooks.refuse();
            } else {
                codeHooks.poll();
            }
        }
        if (isPollDue || music.isPlaying()) {
            music.poll();
        }
        usleep(10'000);
    }
    log("game exited");
    return 0;
}
