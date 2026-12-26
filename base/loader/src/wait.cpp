#include "ol_loader/wait.hpp"

#include <chrono>
#include <thread>

#include "ol_loader/log.hpp"
#include "ol_loader/story.hpp"

namespace ol::loader {

namespace {

using namespace std::chrono_literals;
using std::chrono::milliseconds;

void logSupported() {
    for (const Build &build : builds) {
        for (const char *const *id = build.titleIds; *id; id++) {
            log("probe: supported: ", *id, " ", build.version);
        }
    }
}

/* Follows the game's frames, which stop while it loads. */
class FrameWatch {
  public:
    explicit FrameWatch(const Game &game) : game_(game), last_(read()) {}

    /* Whether there was a new frame within the last two seconds. */
    bool isRunning(milliseconds passed) {
        const std::optional<uint32_t> frame = read();
        if (frame && frame != last_) {
            last_ = frame;
            still_ = 0ms;
        } else {
            still_ += passed;
        }
        return still_ < stall;
    }

  private:
    static constexpr milliseconds stall = 2s;

    [[nodiscard]] std::optional<uint32_t> read() const {
        return game_.process.read<uint32_t>(game_.address(addresses::frameIndex));
    }

    const Game &game_;
    std::optional<uint32_t> last_;
    milliseconds still_ = stall;
};

/* What story mode is still waiting for, or nullptr. */
const char *findMissing(const Game &game, bool isRunning) {
    if (game.process.readPointer(game.address(addresses::playerPed)) == 0) {
        return "the player";
    }
    if (!isStoryHudLoaded(game)) {
        return "the HUD";
    }
    return isRunning ? nullptr : "frames to advance";
}

} // namespace

std::optional<Game> waitForGame() {
    constexpr milliseconds poll = 500ms;
    constexpr std::chrono::minutes startLimit = 2min;
    constexpr milliseconds loadLimit = 1min;
    milliseconds missing = 0ms;
    milliseconds loading = 0ms;
    for (;; std::this_thread::sleep_for(poll)) {
        const GameCheck check = checkGame();
        switch (check.state) {
        case GameState::Ready:
            log("probe: ", check.detail);
#ifdef OL_CHECK_ONLY
            notify("Game found. Go to story mode to finish the check.");
#else
            notify("Game found. The menu loads in story mode.");
#endif
            return check.game;

        case GameState::Unsupported:
            log("probe: ", check.detail, "; nothing was written");
            logSupported();
            notify("Game version ", check.version, " is not supported.");
            return std::nullopt;

        case GameState::Missing:
            if (loading > 0ms) {
                log("probe: the game closed while starting; nothing was written");
                notify("The game closed. Send the menu again.");
                return std::nullopt;
            }
            if (missing == 0ms) {
                log("wait: ", check.detail, "; waiting up to ", startLimit.count(), " minutes for it to start");
                notify("Waiting ", startLimit.count(), " minutes for the game to start.");
            }
            if (missing >= startLimit) {
                log("wait: the game did not start; exiting");
                notify("The game did not start. Send the menu again.");
                return std::nullopt;
            }
            missing += poll;
            break;

        case GameState::NotReady:
            if (loading >= loadLimit) {
                log("probe: ", check.detail);
                logMismatches(check.game);
                log("probe: not ready; nothing was written");
                notify("The menu does not fit this game. See loader.log.");
                return std::nullopt;
            }
            if (loading == 0ms) {
                log("wait: ", check.detail, "; giving it time to load");
            }
            loading += poll;
            break;
        }
    }
}

bool waitForStoryMode(const Game &game) {
    constexpr milliseconds poll = 100ms;
    constexpr milliseconds settle = 1s; /* how long everything must be there */
    constexpr milliseconds limit = 15min;
    FrameWatch frames(game);
    milliseconds ready = 0ms;
    const char *lastMissing = nullptr;
    for (milliseconds elapsed = 0ms; elapsed < limit; elapsed += poll) {
        std::this_thread::sleep_for(poll);
        if (game.process.isGone()) {
            return false;
        }
        const char *missing = findMissing(game, frames.isRunning(poll));
        if (missing && missing != lastMissing) {
            log("wait: not in story mode yet, waiting for ", missing);
        }
        lastMissing = missing;
        ready = missing ? 0ms : ready + poll;
        if (ready >= settle) {
            log("wait: in story mode after ", elapsed.count(), " ms");
            return true;
        }
    }
    log("wait: timed out waiting for story mode");
    return false;
}

} // namespace ol::loader
