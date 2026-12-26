/* Only in the check-only build: says why the game's code does not look as expected. It reads with the system's debugger
 * call alone, at a few addresses, and says in the log what it is about to do before it does it. */
#ifdef OL_CHECK_ONLY

#include "ol_loader/diagnose.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

#include <sys/sysctl.h>

#include <ps5/kernel.h>
#include <ps5/mdbg.h>

#include "ol_loader/log.hpp"

namespace ol::loader {

namespace {

/* What the buffer has before a read. If it is still there, the system said yes and copied nothing. */
constexpr uint8_t untouched = 0xcc;

void tellBytes(pid_t id, const char *name, uint64_t address) {
    std::array<uint8_t, 16> bytes;
    bytes.fill(untouched);
    log("look: ", name, " at ", Hex{address});
    const int result = mdbg_copyout(id, static_cast<intptr_t>(address), bytes.data(), bytes.size());
    constexpr char digits[] = "0123456789abcdef";
    char text[(bytes.size() * 3) + 1] = {};
    for (size_t i = 0; i < bytes.size(); i++) {
        text[i * 3] = digits[bytes[i] >> 4U];
        text[(i * 3) + 1] = digits[bytes[i] & 0xfU];
        text[(i * 3) + 2] = ' ';
    }
    const bool isSilent = std::ranges::all_of(bytes, [](uint8_t byte) { return byte == untouched; });
    log("look:   result ", result, isSilent ? ", NOTHING COPIED: " : ": ", static_cast<const char *>(text));
}

void tellLibrary(pid_t id, unsigned int handle) {
    dynlib_obj_t object = {};
    if (kernel_dynlib_obj(id, handle, &object) != 0) {
        log("look: library ", int32_t(handle), " not found");
        return;
    }
    char path[128] = {};
    if (kernel_dynlib_path(id, handle, path, sizeof path) != 0) {
        path[0] = '\0';
    }
    path[sizeof path - 1] = '\0';
    log("look: library ", int32_t(handle), " ", static_cast<const char *>(path), " base ", Hex{uint64_t(object.mapbase)},
        " size ", Hex{uint64_t(object.mapsize)}, " code ", Hex{uint64_t(object.textsize)});
    log("look:   data ", Hex{uint64_t(object.database)}, " size ", Hex{uint64_t(object.datasize)}, " entry ",
        Hex{uint64_t(object.entry)}, " vaddr ", Hex{uint64_t(object.vaddrbase)});
}

/* The system's own list of the memory around the program. */
void tellMappings(pid_t id, uint64_t base) {
    constexpr int mappings = 32; /* KERN_PROC_VMMAP */
    constexpr uint64_t around = 0x11000000;
    constexpr size_t smallest = 136;
    int query[] = {CTL_KERN, KERN_PROC, mappings, id};
    size_t size = 0;
    if (sysctl(query, std::size(query), nullptr, &size, nullptr, 0) != 0 || size == 0) {
        log("look: no list of mappings");
        return;
    }
    std::vector<uint8_t> records(size + (size / 4) + 0x2000);
    size = records.size();
    if (sysctl(query, std::size(query), records.data(), &size, nullptr, 0) != 0) {
        log("look: could not read the list of mappings");
        return;
    }
    int32_t told = 0;
    for (size_t at = 0; at + smallest <= size && told < 40;) {
        int32_t length = 0;
        int32_t type = 0;
        int32_t protection = 0;
        uint64_t start = 0;
        uint64_t end = 0;
        std::memcpy(&length, &records[at], sizeof length);
        std::memcpy(&type, &records[at + 4], sizeof type);
        std::memcpy(&start, &records[at + 8], sizeof start);
        std::memcpy(&end, &records[at + 16], sizeof end);
        std::memcpy(&protection, &records[at + 56], sizeof protection);
        if (length < static_cast<int32_t>(smallest)) {
            break;
        }
        at += static_cast<size_t>(length);
        if (end > base && start < base + around) {
            log("look: memory ", Hex{start}, " to ", Hex{end}, " type ", type, " protection ", Hex{uint64_t(protection)});
            told++;
        }
    }
}

} // namespace

void diagnose(const Game &game) {
    const pid_t id = game.process.id();
    if (id <= 0 || game.base == 0) {
        log("look: no game to look at");
        return;
    }
    tellLibrary(id, 0);
    tellMappings(id, game.base);
    tellBytes(id, "start of the program", game.base);
    if (game.build) {
        tellBytes(id, "player_handle", game.build->entry(natives::playerHandle.index, game.base));
        tellBytes(id, "entity_position", game.build->entry(natives::entityPosition.index, game.base));
        tellBytes(id, "controller stub", game.address(addresses::padStub));
        tellBytes(id, "before the end of the code", game.address(addresses::codeEnd) - 16);
        tellBytes(id, "controller slot (data)", game.address(addresses::padSlot));
        tellBytes(id, "frame number (data)", game.address(addresses::frameIndex));
        tellBytes(id, "player (data)", game.address(addresses::playerPed));
    }
    if (const uint64_t clock = game.process.systemFunction("sceKernelGetProcessTime")) {
        tellBytes(id, "a function of libkernel (code)", clock);
    }
    log("look: done");
}

bool isCodeReadable(const Game &game) {
    std::array<uint8_t, 16> bytes;
    bytes.fill(untouched);
    const uint64_t address = game.build->entry(natives::playerHandle.index, game.base);
    return mdbg_copyout(game.process.id(), static_cast<intptr_t>(address), bytes.data(), bytes.size()) == 0 &&
           !std::ranges::all_of(bytes, [](uint8_t byte) { return byte == untouched; });
}

bool checkRoutines(const Game &game) {
    struct Known {
        const char *name;
        AddressId slot;
        AddressId routine;
    };
    constexpr Known known[] = {
        {.name = "render", .slot = addresses::acquireSlot, .routine = addresses::acquireRoutine},
        {.name = "image", .slot = addresses::imageSlot, .routine = addresses::imageRoutine},
        {.name = "sound", .slot = addresses::soundSlot, .routine = addresses::soundRoutine},
    };
    int32_t same = 0;
    for (const Known &one : known) {
        const uint64_t expected = game.address(one.routine);
        const uint64_t found = game.process.read<uint64_t>(game.address(one.slot)).value_or(0);
        same += found == expected ? 1 : 0;
        log("data: ", one.name, " slot ", Hex{game.address(one.slot)}, " holds ", Hex{found}, ", expected ", Hex{expected},
            found == expected ? ": same" : ": DIFFERENT");
    }
    log("data: ", same, " of ", int32_t(std::size(known)), " routines are where the list says");
    return same == int32_t(std::size(known));
}

} // namespace ol::loader

#endif
