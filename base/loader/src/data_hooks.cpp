#include "ol_loader/inject.hpp"

#include "ol_loader/log.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

std::optional<DataHooks> DataHooks::prepare(const Game &game) {
    struct Wanted {
        const char *name;
        AddressId place;
        AddressId routine; /* in it when no other tool has changed it */
    };
    const std::array<Wanted, 4> wanted = {{
        {.name = "controller", .place = addresses::padSlot, .routine = addresses::padStub},
        {.name = "render", .place = addresses::acquireSlot, .routine = addresses::acquireRoutine},
        {.name = "image", .place = addresses::imageSlot, .routine = addresses::imageRoutine},
        {.name = "sound", .place = addresses::soundSlot, .routine = addresses::soundRoutine},
    }};
    DataHooks hooks;
    for (size_t i = 0; i < wanted.size(); i++) {
        const Wanted &slot = wanted[i];
        const uint64_t address = game.address(slot.place);
        const uint64_t routine = game.address(slot.routine);
        const uint64_t now = game.process.read<uint64_t>(address).value_or(0);
        /* Another tool's routine is outside the game. The trampoline calls it in turn. */
        const bool isGood = i == 0 ? isImportLoaded(now, game.base, routine)
                                   : now == routine || (now != 0 && !isInImage(game.base, now));
        if (!isGood) {
            log("hooks: the ", slot.name, " slot ", Hex{address}, " holds ", Hex{now});
            return std::nullopt;
        }
        hooks.slots_[i] = {.name = slot.name, .address = address, .before = now};
    }
    hooks.frame_ = {.tick = 0,
                    .lock = game.address(addresses::inventoryLock),
                    .lockEnter = game.address(addresses::lockEnter),
                    .lockLeave = game.address(addresses::lockLeave),
                    .player = game.address(addresses::playerPed)};
    return hooks;
}

MachineCode DataHooks::trampolines(const LoadedCore &core) {
    frame_.tick = core.tick;
    const std::array<MachineCode, 4> codes = {
        padTrampoline(slots_[0].before, core.pad, &frame_),
        renderTrampoline(slots_[1].before, core.render),
        imageTrampoline(slots_[2].before, core.image),
        soundTrampoline(slots_[3].before, core.sound),
    };
    MachineCode all;
    for (size_t i = 0; i < codes.size(); i++) {
        constexpr size_t alignment = 16;
        all.resize((all.size() + alignment - 1) / alignment * alignment);
        slots_[i].after = core.trampolines + all.size();
        all.insert(all.end(), codes[i].begin(), codes[i].end());
    }
    return all;
}

void DataHooks::undo(const Process &process, size_t count) const {
    while (count-- > 0) {
        const Slot &slot = slots_[count];
        if (!process.replacePointer(slot.address, slot.after, slot.before)) {
            log("hooks: could not restore the ", slot.name, " hook at ", Hex{slot.address});
        }
    }
}

bool DataHooks::install(const Process &process) const {
    for (size_t i = 0; i < slots_.size(); i++) {
        const Slot &slot = slots_[i];
        if (slot.after == 0 || !process.replacePointer(slot.address, slot.before, slot.after)) {
            log("hooks: could not write the ", slot.name, " hook, undoing the others");
            undo(process, i);
            return false;
        }
    }
    log("hooks: controller, render, image and sound in place, frames come from the controller");
    return true;
}

} // namespace ol::loader
