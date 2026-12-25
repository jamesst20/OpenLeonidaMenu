#include "ol_loader/inject.hpp"

#include <algorithm>
#include <cstring>
#include <memory>

#include "core/host.hpp"
#include "core_image.hpp"
#include "ol_loader/code_hooks.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/kstuff.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/relocations.hpp"
#include "ol_version.hpp"
#include "ui_images.hpp"

namespace ol::loader {

namespace {

/* Next to the game image, so a call in the game can reach the trampolines. */
constexpr uint64_t regionHint = 0x10000000;

/* The game has 3.4 to 4 MB left for this, depending on its version. Some of it stays free, for the settings file and
 * for the game. */
constexpr size_t mostMemory = 0x350000;
static_assert(image::memorySize + sizeof(Host) + sizeof(SharedBlock) + sizeof artwork::headerData +
                      sizeof artwork::footerData <
                  mostMemory,
              "the menu needs more memory than the game has: make its arrays or images smaller");

/* For a game that hides its code, the core gets memory of its own:
 *
 *     trampolines and the code of the core     can be run, but not written
 *     constants and variables of the core      can be written, but not run
 *
 * All that follows it in the other case is in memory shared with the loader. */
constexpr size_t trampolinePages = kstuff::wholePages(LoadedCore::trampolinesSize);
constexpr size_t runnableSize = trampolinePages + kstuff::wholePages(image::textEnd);
constexpr size_t hiddenSize = trampolinePages + kstuff::wholePages(image::memorySize);
static_assert(hiddenSize < mostMemory, "the menu needs more memory than the game has: make its arrays smaller");

/* Gives out parts of the region one after the other. */
class RegionPlan {
  public:
    explicit constexpr RegionPlan(size_t used) : size_(used) {}

    constexpr size_t reserve(size_t size) {
        constexpr size_t alignment = 16;
        const size_t start = (size_ + alignment - 1) / alignment * alignment;
        size_ = start + size;
        return start;
    }

    [[nodiscard]] constexpr size_t pages() const {
        return (size_ + Process::pageSize - 1) / Process::pageSize * Process::pageSize;
    }

  private:
    size_t size_;
};

/* Where each part goes in the region, which may start with the core itself. */
struct Layout {
    size_t host;
    size_t version;
    size_t title;
    size_t trampolines;
    size_t codeHooks;
    size_t settings;
    size_t shared;
    size_t header;
    size_t footer;
    size_t size;

    static Layout of(const Game &game, size_t settingsSize, size_t coreSize) {
        RegionPlan plan(coreSize);
        Layout at = {};
        at.host = plan.reserve(sizeof(Host));
        at.version = plan.reserve(std::strlen(game.build->version) + 1);
        at.title = plan.reserve(game.title.size() + 1);
        at.trampolines = plan.reserve(LoadedCore::trampolinesSize);
        at.codeHooks = plan.reserve(CodeHooks::roomSize);
        at.settings = plan.reserve(settingsSize);
        at.shared = plan.reserve(sizeof(SharedBlock));
        at.header = plan.reserve(sizeof artwork::headerData);
        at.footer = plan.reserve(sizeof artwork::footerData);
        at.size = plan.pages();
        return at;
    }
};

/* The core is linked at 0. This is a copy for the region that it goes to. */
std::vector<uint8_t> coreFor(uint64_t region) {
    std::vector<uint8_t> core(std::begin(image::bytes), std::end(image::bytes));
    std::vector<uint64_t> places((image::relocationsEnd - image::relocationsStart) / sizeof(uint64_t));
    std::memcpy(places.data(), image::bytes + image::relocationsStart, places.size() * sizeof(uint64_t));
    moveAddresses(core, places, region);
    return core;
}

/* With the zero at its end. */
Bytes bytesOfText(const char *text) {
    return {reinterpret_cast<const uint8_t *>(text), std::strlen(text) + 1};
}

/* Writes the host table and what it points to. */
bool writeHost(const Game &game, const std::string &settings, uint64_t region, const Layout &at) {
    const Process &process = game.process;
    const uint64_t clock = process.systemFunction("sceKernelGetProcessTime");
    if (clock == 0) {
        log("map: sceKernelGetProcessTime not found, the menu has no clock");
    }

    const auto host = std::make_unique<Host>();
    for (uint32_t i = 0; i < offsetCount; i++) {
        host->offsets[i] = game.build->entry(i, game.base);
    }
    /* These are addresses in the game, not here. */
    host->imageBase = game.base;
    host->clock = reinterpret_cast<uint64_t (*)()>(clock);
    host->header = artwork::header;
    host->header.data = reinterpret_cast<const uint8_t *>(region + at.header);
    host->footer = artwork::footer;
    host->footer.data = reinterpret_cast<const uint8_t *>(region + at.footer);
    host->gameVersion = reinterpret_cast<const char *>(region + at.version);
    host->gameTitle = reinterpret_cast<const char *>(region + at.title);
    host->shared = reinterpret_cast<SharedBlock *>(region + at.shared);
    host->ticksOutsideScripts = process.hidesCode();
    if (!settings.empty()) {
        host->settings = reinterpret_cast<const char *>(region + at.settings);
        host->settingsLength = settings.size();
    }
    const auto shared = std::make_unique<SharedBlock>();
    shared->magic = SharedBlock::expectedMagic;

    return process.write(region + at.version, bytesOfText(game.build->version)) &&
           process.write(region + at.title, bytesOfText(game.title.c_str())) &&
           process.write(region + at.shared, bytesOf(*shared)) &&
           process.write(region + at.settings, {reinterpret_cast<const uint8_t *>(settings.data()), settings.size()}) &&
           process.writeVerified(region + at.host, bytesOf(*host));
}

std::string readSettings() {
    std::string settings = readFile(files::settings).value_or("");
    settings.resize(std::min(settings.size(), size_t{SharedBlock::settingsCapacity}));
    return settings;
}

bool writeImages(const Process &process, uint64_t region, const Layout &at) {
    if (process.writeVerified(region + at.header, artwork::headerData) &&
        process.writeVerified(region + at.footer, artwork::footerData)) {
        return true;
    }
    log("map: could not write the menu images");
    return false;
}

/* Puts the trampolines and the core in new memory of the game. Nothing leads there yet. */
bool placeHiddenCore(const Process &process, uint64_t memory, const LoadedCore &loaded,
                     const TrampolineMaker &trampolines) {
    const uint64_t core = memory + trampolinePages;
    const MachineCode code = trampolines(loaded);
    if (code.empty() || code.size() > LoadedCore::trampolinesSize || !process.writeVerified(memory, code) ||
        !process.writeVerified(core, coreFor(core))) {
        log("map: could not write the core at ", Hex{core});
        return false;
    }
    if (!process.makeRunnable(memory, runnableSize)) {
        log("map: could not make ", Hex{memory}, " runnable");
        return false;
    }
    log("map: ", Hex{hiddenSize}, " bytes at ", Hex{memory}, ", core at ", Hex{core});
    return true;
}

} // namespace

std::optional<LoadedCore> loadCore(const Game &game) {
    const Process &process = game.process;
    const std::string settings = readSettings();
    const Layout at = Layout::of(game, settings.size(), image::memorySize);
    const std::optional<uint64_t> allocated = allocateInGame(game, regionHint, at.size);
    if (!allocated) {
        log("map: could not allocate ", Hex{at.size}, " bytes in pid ", process.id());
        return std::nullopt;
    }
    const uint64_t region = *allocated;
    if (!process.makeExecutable(region, at.size)) {
        log("map: could not make ", Hex{region}, " executable");
        return std::nullopt;
    }
    if (!process.writeVerified(region, coreFor(region))) {
        log("map: could not write the core at ", Hex{region});
        return std::nullopt;
    }
    log("map: core at ", Hex{region}, ", settings ", settings.size(), " bytes");
    if (!writeImages(process, region, at)) {
        return std::nullopt;
    }
    /* The core starts by itself on the first hooked call once it sees the host table. */
    const uint64_t host = region + at.host;
    if (!writeHost(game, settings, region, at) || !process.writeVerified(region + image::bootHost, bytesOf(host))) {
        log("map: could not write the host table");
        return std::nullopt;
    }
    log("map: ", Hex{at.size}, " bytes at ", Hex{region});
    return LoadedCore{
        .trampolines = region + at.trampolines,
        .codeHooks = region + at.codeHooks,
        .shared = region + at.shared,
        .tick = region + image::tick,
        .pad = region + image::pad,
        .render = region + image::render,
        .image = region + image::image,
        .sound = region + image::sound,
    };
}

std::optional<LoadedCore> loadHiddenCore(const Game &game, const TrampolineMaker &trampolines) {
    const Process &process = game.process;
    const std::string settings = readSettings();
    const Layout at = Layout::of(game, settings.size(), 0);
    const std::optional<kstuff::SharedMemory> shared = kstuff::SharedMemory::create(at.size);
    const std::optional<uint64_t> region = shared ? shared->mapInto(process.id()) : std::nullopt;
    if (shared) {
        shared->unlinkName();
    }
    if (!region) {
        log("map: could not share ", Hex{at.size}, " bytes with pid ", process.id());
        return std::nullopt;
    }
    Process::useSharedMemory(*region, shared->data(), shared->size());
    log("map: shared ", Hex{shared->size()}, " bytes at ", Hex{*region}, ", settings ", settings.size(), " bytes");
    if (!writeImages(process, *region, at) || !writeHost(game, settings, *region, at)) {
        log("map: could not write the host table");
        return std::nullopt;
    }

    const std::optional<uint64_t> memory = kstuff::allocate(process.id(), hiddenSize);
    if (!memory) {
        return std::nullopt;
    }
    const uint64_t core = *memory + trampolinePages;
    const LoadedCore loaded = {
        .trampolines = *memory,
        .codeHooks = 0,
        .shared = *region + at.shared,
        .tick = core + image::tick,
        .pad = core + image::pad,
        .render = core + image::render,
        .image = core + image::image,
        .sound = core + image::sound,
    };
    /* The core starts by itself on the first hooked call once it sees the host table. */
    const uint64_t host = *region + at.host;
    if (!placeHiddenCore(process, *memory, loaded, trampolines) ||
        !process.writeVerified(core + image::bootHost, bytesOf(host))) {
        kstuff::release(process.id(), *memory, hiddenSize);
        return std::nullopt;
    }
    return loaded;
}

} // namespace ol::loader
