#include "ol_loader/game.hpp"

#include <algorithm>
#include <iterator>
#include <vector>

#include "ol_loader/kstuff.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

namespace {

/* A native's handler has its uid as a constant where it complains about wrong arguments, which can be several KB in
 * (at most about 0x2990 seen). This reads in parts and stops at the first match, or at the first part that will not
 * read. Uids are unique, so running into the next handler cannot match by mistake. */
bool hasUid(const Process &process, uint64_t handler, uint64_t uid) {
    constexpr size_t longest = 0x3000;
    constexpr size_t part = 0x400;
    std::vector<uint8_t> code;
    while (code.size() < longest) {
        const size_t have = code.size();
        code.resize(have + part);
        if (!process.readBytes(handler + have, std::span(code).subspan(have))) {
            return false;
        }
        if (containsUid(code, uid)) {
            return true;
        }
    }
    return false;
}

bool isKnownNative(const Build &build, uint32_t index) {
    return offsetEntries[index].kind == OffsetKind::Native && build.value[index] != unknownOffset;
}

bool isInPlace(const Game &game, const Build &build, uint32_t index) {
    return hasUid(game.process, build.entry(index, game.base), offsetEntries[index].uid);
}

/* A slot in the game's data and the routine that is in it when no other tool has changed it. */
struct KnownSlot {
    const char *name;
    AddressId place;
    AddressId routine;
};

constexpr KnownSlot knownSlots[] = {
    {"render", addresses::acquireSlot, addresses::acquireRoutine},
    {"image", addresses::imageSlot, addresses::imageRoutine},
    {"sound", addresses::soundSlot, addresses::soundRoutine},
};

/* Another tool's routine is outside the game, and is called in turn. */
bool holdsKnown(const Game &game, const Build &build, const KnownSlot &slot) {
    const uint64_t routine = game.process.read<uint64_t>(build.entry(slot.place.index, game.base)).value_or(0);
    return routine == build.entry(slot.routine.index, game.base) || (routine != 0 && !isInImage(game.base, routine));
}

/* The code cannot be read, but its size is different in each version. */
bool hasCodeOf(const Game &game, const Build &build) {
    constexpr int executable = 4;
    const uint64_t end = build.entry(addresses::codeEnd.index, game.base);
    const std::vector<Process::Mapping> all = game.process.mappings();
    return std::ranges::any_of(all, [&](const Process::Mapping &mapping) {
        return mapping.start == game.base && (mapping.protection & executable) != 0 &&
               mapping.end == game.base + kstuff::wholePages(end - game.base);
    });
}

/* Without a version to go by, the build whose code fits. */
const Build *guessBuild(const Game &game) {
    for (const Build &build : builds) {
        const bool isFitting =
            game.process.hidesCode() ? hasCodeOf(game, build) : isInPlace(game, build, natives::playerHandle.index);
        if (build.hasTitle(game.title) && isFitting) {
            return &build;
        }
    }
    return nullptr;
}

template <typename... Parts> std::string join(const Parts &...parts) {
    char text[256];
    TextWriter(text).append(detail::asText(parts)..., "");
    return text;
}

/* Whether the game's code and the controller's slot are as expected. */
void checkCode(GameCheck &check) {
    Game &game = check.game;
    int32_t total = 0;
    int32_t matched = 0;
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (isKnownNative(*game.build, i)) {
            total++;
            matched += isInPlace(game, *game.build, i) ? 1 : 0;
        }
    }

    const uint64_t stubAddress = game.address(addresses::padStub);
    const uint64_t slotAddress = game.address(addresses::padSlot);
    const auto stub = game.process.read<ImportStub>(stubAddress);
    const auto slot = game.process.read<uint64_t>(slotAddress);
    const bool isStubGood = stub && isImportStub(*stub, stubAddress, slotAddress);
    const bool isSlotGood = slot && isImportLoaded(*slot, game.base, stubAddress);
    const bool isPadLoaded = game.process.libraryFunction("libScePad.sprx", "scePadReadState", "YndgXqQVV7c") != 0;

    check.state = matched == total && isStubGood && isSlotGood ? GameState::Ready : GameState::NotReady;
    check.detail = join(game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base},
                        ": natives ", matched, "/", total, ", controller stub ", isStubGood ? "ok" : "MISMATCH",
                        ", slot ", isSlotGood ? "ok" : "not ready", isPadLoaded ? "" : " (scePadReadState not found)");
}

/* Whether the size of the code and the slots are as expected. */
void checkSlots(GameCheck &check) {
    Game &game = check.game;
    const auto matched =
        std::ranges::count_if(knownSlots, [&](const KnownSlot &slot) { return holdsKnown(game, *game.build, slot); });
    const bool isCodeGood = hasCodeOf(game, *game.build);
    const auto pad = game.process.read<uint64_t>(game.address(addresses::padSlot));
    const bool isPadGood = pad && isImportLoaded(*pad, game.base, game.address(addresses::padStub));

    check.state = isCodeGood && matched == std::ssize(knownSlots) && isPadGood ? GameState::Ready : GameState::NotReady;
    check.detail = join(game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base},
                        ": code size ", isCodeGood ? "ok" : "MISMATCH", ", slots ", int32_t(matched), "/",
                        int32_t(std::ssize(knownSlots)), ", controller ", isPadGood ? "ok" : "not ready");
}

} // namespace

GameCheck checkGame() {
    GameCheck check;
    if (!gainDebuggerRights()) {
        check.detail = "could not gain debugger rights";
        return check;
    }
    const std::optional<RunningTitle> running = findRunningTitle(titleIds);
    if (!running) {
        check.detail = "the game is not running";
        return check;
    }

    Game &game = check.game;
    game.process = running->process;
    game.title = running->title;
    if (const std::optional<std::string> version = installedVersion(game.title)) {
        check.version = *version;
        game.build = findBuild(game.title, *version);
        if (!game.build) {
            check.state = GameState::Unsupported;
            check.detail = join(game.title, " ", *version, " is not supported");
            return check;
        }
    }

    check.state = GameState::NotReady;
    game.base = game.process.base();
    if (game.base == 0) {
        check.detail = join("pid ", game.process.id(), " has no known map base");
        return check;
    }
    game.process.lookAtCode(game.base);
    if (!game.build) {
        game.build = guessBuild(game);
    }
    if (!game.build) {
        check.detail = join(game.title, ": could not read the game version, and its code matches no supported one");
        return check;
    }
    if (game.process.hidesCode()) {
        checkSlots(check);
    } else {
        checkCode(check);
    }
    return check;
}

void logMismatches(const Game &game) {
    if (!game.build || game.base == 0) {
        return;
    }
    if (game.process.hidesCode()) {
        for (const KnownSlot &slot : knownSlots) {
            const uint64_t place = game.address(slot.place);
            log("probe: the ", slot.name, " slot ", Hex{place}, " holds ",
                Hex{game.process.read<uint64_t>(place).value_or(0)}, ", expected ", Hex{game.address(slot.routine)});
        }
        return;
    }
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (isKnownNative(*game.build, i) && !isInPlace(game, *game.build, i)) {
            log("probe: ", offsetEntries[i].name, " is not at ", Hex{game.build->value[i]});
        }
    }
}

} // namespace ol::loader
