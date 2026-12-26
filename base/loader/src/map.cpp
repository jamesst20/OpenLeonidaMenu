/* Not in the test builds. */
#ifndef OL_CHECK_ONLY

#include "ol_loader/inject.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include <sys/ptrace.h>

#include "core/host.hpp"
#include "core_image.hpp"
#include "ol_loader/borrowed_thread.hpp"
#include "ol_loader/files.hpp"
#include "ol_loader/log.hpp"
#include "ol_loader/relocations.hpp"
#include "ol_loader/stub.hpp"
#include "ol_loader/verify.hpp"
#include "ol_version.hpp"
#include "ui_images.hpp"

namespace ol::loader {

namespace {

/* The game has 3.4 to 4 MB left for this, depending on its version. Some of it stays free, for the settings file and
 * for the game. */
constexpr size_t mostMemory = 0x350000;
static_assert(image::memorySize + sizeof(Host) + sizeof(SharedBlock) + sizeof artwork::headerData +
                      sizeof artwork::footerData <
                  mostMemory,
              "the menu needs more memory than the game has: make its arrays or images smaller");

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
        return (size_ + pageSize - 1) / pageSize * pageSize;
    }

  private:
    size_t size_;
};

/* Where each part goes in the region, after the core itself. */
struct Layout {
    size_t host;
    size_t version;
    size_t title;
    size_t settings;
    size_t shared;
    size_t header;
    size_t footer;
    size_t size;

    static Layout of(const Game &game, size_t settingsSize) {
        RegionPlan plan(image::memorySize);
        Layout at = {};
        at.host = plan.reserve(sizeof(Host));
        at.version = plan.reserve(std::strlen(game.build->version) + 1);
        at.title = plan.reserve(game.title.size() + 1);
        at.settings = plan.reserve(settingsSize);
        at.shared = plan.reserve(sizeof(SharedBlock));
        at.header = plan.reserve(sizeof artwork::headerData);
        at.footer = plan.reserve(sizeof artwork::footerData);
        at.size = plan.pages();
        return at;
    }
};

/* The routines that the menu's hooks lead to first, and the slots that get their addresses. */
struct Slot {
    const char *name;
    uint64_t address;
    uint64_t routine; /* in it before */
    uint64_t trampoline = 0;
};

struct Slots {
    Slot pad;
    Slot render;
    Slot image;
};

/* Everything that needs no look at the game while it stands still. */
struct Plan {
    Layout at;
    Slots slots;
    std::string settings;
    uint64_t clock;
};

std::optional<Slots> readSlots(const Game &game) {
    const auto read = [&game](const char *name, AddressId place) {
        const uint64_t address = game.address(place);
        return Slot{.name = name, .address = address, .routine = game.process.readPointer(address)};
    };
    const Slots slots = {.pad = read("controller", addresses::padSlot),
                         .render = read("render", addresses::acquireSlot),
                         .image = read("image", addresses::imageSlot)};
    /* An own routine that is left from an earlier start would run the menu twice. */
    if (slots.render.routine != game.address(addresses::acquireRoutine) ||
        slots.image.routine != game.address(addresses::imageRoutine)) {
        log("hooks: the render slot holds ", Hex{slots.render.routine}, " and the image slot ", Hex{slots.image.routine},
            ": a menu is in the game already. Restart the game");
        return std::nullopt;
    }
    if (isInImage(game.base, slots.pad.routine) ||
        !isImportLoaded(slots.pad.routine, game.base, game.address(addresses::padStub))) {
        log("hooks: the controller slot holds ", Hex{slots.pad.routine}, ", which is not a routine of the system");
        return std::nullopt;
    }
    return slots;
}

/* Puts trampolines one after the other in the room that the core has for them. */
class TrampolineWriter {
  public:
    TrampolineWriter(std::span<uint8_t> core, uint64_t region) : core_(core), region_(region) {}

    void add(Slot &slot, const MachineCode &trampoline) {
        constexpr size_t alignment = 16;
        slot.trampoline = region_ + next_;
        isFull_ = isFull_ || next_ + trampoline.size() > image::writableStart;
        if (!isFull_) {
            std::ranges::copy(trampoline, core_.begin() + static_cast<ptrdiff_t>(next_));
        }
        next_ = (next_ + trampoline.size() + alignment - 1) / alignment * alignment;
    }

    [[nodiscard]] bool isFull() const { return isFull_; }

  private:
    std::span<uint8_t> core_;
    uint64_t region_;
    size_t next_ = image::trampolines;
    bool isFull_ = false;
};

template <typename T> void put(std::vector<uint8_t> &region, size_t place, const T &value) {
    const Bytes bytes = bytesOf(value);
    std::ranges::copy(bytes, region.begin() + static_cast<ptrdiff_t>(place));
}

void put(std::vector<uint8_t> &region, size_t place, const std::string &text) {
    std::ranges::copy(text, region.begin() + static_cast<ptrdiff_t>(place)); /* zeros follow */
}

/* The core is linked at 0. This is a copy for the region that it goes to. */
std::vector<uint8_t> coreFor(uint64_t region, size_t size) {
    std::vector<uint8_t> core(size);
    std::ranges::copy(image::bytes, core.begin());
    std::vector<uint64_t> places((image::relocationsEnd - image::relocationsStart) / sizeof(uint64_t));
    std::memcpy(places.data(), image::bytes + image::relocationsStart, places.size() * sizeof(uint64_t));
    moveAddresses(core, places, region);
    return core;
}

/* The table that starts the core, with addresses in the game. */
std::unique_ptr<Host> hostFor(const Game &game, const Plan &plan, uint64_t region) {
    const Layout &at = plan.at;
    auto host = std::make_unique<Host>();
    for (uint32_t i = 0; i < offsetCount; i++) {
        const bool isNative = offsetEntries[static_cast<int32_t>(i)].kind == OffsetKind::Native;
        const uint64_t native = isNative && i < game.natives.size() ? game.natives[i] : 0;
        host->offsets[i] = isNative ? (native != 0 ? native : unknownOffset) : game.build->entry(i, game.base);
    }
    host->imageBase = game.base;
    host->clock = reinterpret_cast<uint64_t (*)()>(plan.clock);
    host->header = artwork::header;
    host->header.data = reinterpret_cast<const uint8_t *>(region + at.header);
    host->footer = artwork::footer;
    host->footer.data = reinterpret_cast<const uint8_t *>(region + at.footer);
    host->gameVersion = reinterpret_cast<const char *>(region + at.version);
    host->gameTitle = reinterpret_cast<const char *>(region + at.title);
    host->shared = reinterpret_cast<SharedBlock *>(region + at.shared);
    if (!plan.settings.empty()) {
        host->settings = reinterpret_cast<const char *>(region + at.settings);
        host->settingsLength = plan.settings.size();
    }
    return host;
}

/* The whole new memory as it has to be, and the trampolines of the slots. Empty when they do not fit. */
std::vector<uint8_t> regionFor(const Game &game, Plan &plan, uint64_t region) {
    const Layout &at = plan.at;
    std::vector<uint8_t> bytes = coreFor(region, at.size);
    TrampolineWriter trampolines(bytes, region);
    trampolines.add(plan.slots.pad, padTrampoline(plan.slots.pad.routine, region + image::controller));
    trampolines.add(plan.slots.render, renderTrampoline(plan.slots.render.routine, region + image::render));
    trampolines.add(plan.slots.image, imageTrampoline(plan.slots.image.routine, region + image::image));
    if (trampolines.isFull()) {
        return {};
    }
    const auto shared = std::make_unique<SharedBlock>();
    shared->magic = SharedBlock::expectedMagic;
    put(bytes, at.host, *hostFor(game, plan, region));
    put(bytes, at.version, std::string(game.build->version));
    put(bytes, at.title, game.title);
    put(bytes, at.settings, plan.settings);
    put(bytes, at.shared, *shared);
    put(bytes, at.header, artwork::headerData);
    put(bytes, at.footer, artwork::footerData);
    put(bytes, image::bootHost, region + at.host); /* with this, the core starts on the first call */
    return bytes;
}

/* All or none. */
bool setSlots(Attached &debugger, const std::array<const Slot *, 3> &slots) {
    for (const Slot *slot : slots) {
        uint64_t now = 0;
        if (!debugger.copy(PIOD_READ_D, slot->address, &now, sizeof now) || now != slot->routine) {
            log("hooks: the ", slot->name, " slot has changed");
            return false;
        }
    }
    return std::ranges::all_of(slots, [&](const Slot *slot) { return setSlot(debugger, slot->address, slot->trampoline); });
}

/* Whether none of them leads to our memory any more. */
bool resetSlots(Attached &debugger, const std::array<const Slot *, 3> &slots) {
    bool isReset = true;
    for (const Slot *slot : slots) {
        uint64_t now = 0;
        const bool isRead = debugger.copy(PIOD_READ_D, slot->address, &now, sizeof now);
        isReset = isRead && (now != slot->trampoline || setSlot(debugger, slot->address, slot->routine)) && isReset;
    }
    return isReset;
}

} // namespace

LoadedMenu loadMenu(const Game &game) {
    static_assert(image::trampolines % 16 == 0 && image::writableStart % pageSize == 0 && image::bootHost >= image::writableStart);
    const pid_t id = game.process.id();
    const uint64_t systemCall = findSystemCall(game);
    std::optional<Slots> slots = readSlots(game);
    if (systemCall == 0 || !slots || mappingsOf(id).empty()) {
        log("map: something the loader needs is missing; nothing was changed");
        return {.result = LoadResult::NotTried};
    }
    Plan plan = {.at = {}, .slots = *slots, .settings = readFile(files::settings).value_or(""),
                 .clock = game.process.systemFunction("sceKernelGetProcessTime")};
    plan.settings.resize(std::min(plan.settings.size(), size_t{SharedBlock::settingsCapacity}));
    plan.at = Layout::of(game, plan.settings.size() + 1);
    if (plan.clock == 0) {
        log("map: sceKernelGetProcessTime not found, and without a clock the menu cannot tell a pause");
        return {.result = LoadResult::NotTried};
    }

    uint64_t region = 0;
    log("map: about to pause the game and put in ", Hex{plan.at.size}, " bytes, ", Hex{image::writableStart}, " of them code");
    const Visit visit = ol::loader::visit(game, systemCall, [&](Attached &debugger, BorrowedThread &thread, Visit &result) -> const char * {
        region = thread.mapPages(plan.at.size);
        if (region == 0) {
            return "the game has no memory for it";
        }
        const std::array<const Slot *, 3> all = {&plan.slots.pad, &plan.slots.render, &plan.slots.image};
        const auto put = [&]() -> const char * {
            if (region % pageSize != 0) {
                return "the new memory is not at the start of a page";
            }
            const std::vector<uint8_t> bytes = regionFor(game, plan, region);
            /* Writing all of it, also the zeros, shows that the game really has that much memory. */
            if (bytes.empty() || !writeWhileStopped(debugger, region, bytes)) {
                return "the menu could not be written";
            }
            if (const char *problem = makeExecutable(thread, id, region, image::writableStart)) {
                return problem;
            }
            log("hooks: about to change the slots");
            return setSlots(debugger, all) ? nullptr : "the hooks could not be placed";
        };
        const char *problem = put();
        if (problem) {
            /* The game has not gone on, so nothing can be in the new code yet. */
            result.isHooked = !resetSlots(debugger, all);
            result.isClean = !result.isHooked && thread.unmapPages(id, region, plan.at.size);
        }
        return problem;
    });

    if (!visit.isRestored) {
        log("map: the borrowed thread could NOT be put back", visit.problem ? ": " : "", visit.problem ? visit.problem : "");
        return {.result = LoadResult::NotRestored};
    }
    if (visit.problem) {
        log("map: ", visit.problem, ". Hooks gone ", visit.isHooked ? "NO" : "yes", ", memory given back ", visit.isClean ? "yes" : "NO",
            ", let go ", visit.isFree ? "yes" : "NO");
    }
    if (!visit.isFree) {
        return {.result = LoadResult::NotReleased};
    }
    if (visit.problem) {
        return {.result = visit.isHooked || !visit.isClean ? LoadResult::LeftOver : LoadResult::Failed};
    }
    log("map: core at ", Hex{region}, ", settings ", plan.settings.size(), " bytes; controller, render and image hooks in place");
    return {.result = LoadResult::Loaded, .shared = region + plan.at.shared};
}

} // namespace ol::loader

#endif
