#include "adult/naked_keep.hpp"

#include "self/body_sliders.hpp"

using namespace ol;

namespace {

constexpr uint32_t guardFrames = 300;
constexpr uint32_t defaultSlot = 0x9d26590d;
constexpr uint32_t characterIds[characterCount] = {0xd058819f, 0x072b3ff4}; /* Lucia, Jason */

struct Tracked {
    uintptr_t ped = 0;
    uint64_t beforeId = 0;
    uint32_t beforeVariant = 0;
    uint32_t strippedAt = 0;
};

Tracked tracked[characterCount];
uint32_t nowFrame;
uint32_t allowChange;
uintptr_t loadedOutfitsAddress;

List<uint32_t> savedSlotsOf(int32_t character) {
    return character == 0 ? List<uint32_t>(nakedKeep::savedLuciaClothes) : List<uint32_t>(nakedKeep::savedJasonClothes);
}

bool isPointer(uintptr_t p) {
    return p >= 0x10000 && (p & 3U) == 0;
}

/* Lock-free read of the loaded outfits table (see base/core/src/loaded_outfit.cpp). */
struct OutfitTable {
    uint32_t groupCount;
    uint32_t unknown;
    uintptr_t groups;
};

struct OutfitGroup {
    struct Entry {
        uint64_t key;
        uintptr_t outfit;
    };

    uint8_t states[16];
    Entry entries[16];
};

uintptr_t findLoadedOutfit(uint64_t outfitId, uint32_t variant) {
    constexpr uint8_t isFree = 0x80;
    constexpr uint32_t maxGroups = 64;
    constexpr uintptr_t idField = 0x178;
    constexpr uintptr_t variantField = 0x180;

    uintptr_t tableAt = 0;
    __atomic_load(&loadedOutfitsAddress, &tableAt, __ATOMIC_ACQUIRE);
    if (!isPointer(tableAt)) {
        return 0;
    }
    const auto table = memory::read<OutfitTable>(tableAt);
    if (!isPointer(table.groups) || table.groupCount == 0 || table.groupCount > maxGroups) {
        return 0;
    }
    for (uint32_t i = 0; i < table.groupCount; i++) {
        const auto group = memory::read<OutfitGroup>(table.groups + (uintptr_t{i} * sizeof(OutfitGroup)));
        for (int32_t place = 0; place < count(group.states); place++) {
            const uintptr_t at = List<const OutfitGroup::Entry>(group.entries)[place].outfit;
            if ((List<const uint8_t>(group.states)[place] & isFree) != 0 || !isPointer(at)) {
                continue;
            }
            if (memory::read<uint64_t>(at + idField) == outfitId &&
                memory::read<uint32_t>(at + variantField) == variant) {
                return at;
            }
        }
    }
    return 0;
}

bool outfitHasPiece(uintptr_t pieces, uint32_t pieceCount, uint32_t id) {
    constexpr size_t pieceStride = 0x18;
    for (uint32_t p = 0; p < pieceCount; p++) {
        if (memory::read<uint32_t>(pieces + (uintptr_t{p} * pieceStride)) == id) {
            return true;
        }
    }
    return false;
}

bool outfitHasStrippedGarments(int32_t character, uint64_t outfitId, uint32_t variant) {
    constexpr uintptr_t pieceCountField = 0x18c;
    constexpr uintptr_t piecesField = 0x190;
    constexpr uint32_t maxPieces = 256;

    const uintptr_t matched = findLoadedOutfit(outfitId, variant);
    if (matched == 0) {
        return false;
    }
    const auto pieceCount = memory::read<uint32_t>(matched + pieceCountField);
    const uintptr_t pieces = memory::readPointer(matched + piecesField);
    if (pieceCount == 0 || pieceCount > maxPieces || !isPointer(pieces)) {
        return false;
    }
    const List<const uint32_t> saved = savedSlotsOf(character);
    int32_t checked = 0;
    for (int32_t k = 0; k < nakedKeep::mostSavedGarments; k++) {
        const uint32_t id = saved[k * 2];
        if (id == 0) {
            break;
        }
        checked++;
        if (!outfitHasPiece(pieces, pieceCount, id)) {
            return false;
        }
    }
    return checked > 0;
}

/* Pure memory-read CodeHook at apply_outfit(ped, outfitId, variant, ...). Zero game function calls. */
CodeHook::Next onApplyOutfit(Registers &registers) {
    uint32_t menuChanging = 0;
    __atomic_load(&allowChange, &menuChanging, __ATOMIC_ACQUIRE);
    if (menuChanging != 0) {
        return CodeHook::Next::GoOn;
    }
    const auto ped = static_cast<uintptr_t>(registers.rdi);
    if (ped == 0) {
        return CodeHook::Next::GoOn;
    }
    uint32_t frame = 0;
    __atomic_load(&nowFrame, &frame, __ATOMIC_ACQUIRE);
    for (int32_t c = 0; c < characterCount; c++) {
        uint32_t isUndressed = 0;
        __atomic_load(&List<uint32_t>(nakedKeep::savedUndressed)[c], &isUndressed, __ATOMIC_ACQUIRE);
        uintptr_t trackedPed = 0;
        __atomic_load(&List<Tracked>(tracked)[c].ped, &trackedPed, __ATOMIC_ACQUIRE);
        if (isUndressed == 0 || trackedPed != ped) {
            continue;
        }
        const Tracked &state = List<const Tracked>(tracked)[c];
        if (frame - state.strippedAt >= guardFrames) {
            return CodeHook::Next::GoOn;
        }
        const uint64_t outfitId = registers.rsi;
        const auto variant = static_cast<uint32_t>(registers.rdx);
        const bool isSameAsBefore = state.beforeId != 0 && outfitId == state.beforeId && variant == state.beforeVariant;
        if (isSameAsBefore || outfitHasStrippedGarments(c, outfitId, variant)) {
            registers.rax = 0;
            return CodeHook::Next::Return;
        }
    }
    return CodeHook::Next::GoOn;
}

const CodeHook applyOutfitHook(menu::addresses::applyOutfit, {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57}, onApplyOutfit);

/* Finds the active saved outfit slot draft handle for Lucia (0) or Jason (1), or 0xffff if unavailable. */
uint32_t savedSlotDraft(int32_t character) {
    constexpr uint32_t noHandle = 0xffff;
    constexpr size_t recordStride = 0x948;
    constexpr size_t slotStride = 16;
    constexpr uint16_t maxRecords = 16;
    constexpr uint16_t maxSlots = 64;
    if (!menu::addresses::characterOutfits.isKnown()) {
        return noHandle;
    }
    const uintptr_t base = menu::addresses::characterOutfits.get();
    const uintptr_t records = memory::readPointer(base);
    const auto count = memory::read<uint16_t>(base + sizeof(uintptr_t));
    if (!isPointer(records) || count == 0 || count > maxRecords) {
        return noHandle;
    }
    const uint32_t wantedId = List<const uint32_t>(characterIds)[character];
    for (uint16_t i = 0; i < count; i++) {
        const uintptr_t rec = records + (uintptr_t{i} * recordStride);
        if (memory::read<uint32_t>(rec) != wantedId) {
            continue;
        }
        const uintptr_t slots = memory::readPointer(rec + 0x10);
        const auto slotCount = memory::read<uint16_t>(rec + 0x18);
        const auto currentName = memory::read<uint32_t>(rec + 0x20);
        if (!isPointer(slots) || slotCount == 0 || slotCount > maxSlots) {
            return noHandle;
        }
        const uint32_t targets[2] = {currentName, defaultSlot};
        for (const uint32_t target : targets) {
            for (uint16_t k = 0; k < slotCount; k++) {
                const uintptr_t slot = slots + (uintptr_t{k} * slotStride);
                if (memory::read<uint32_t>(slot) == target) {
                    return memory::read<uint32_t>(slot + 4);
                }
            }
        }
    }
    return noHandle;
}

/* Script-thread save protection: if a script empties the saved outfit slot while naked, refill it with our garments. */
void protectSavedSlot(int32_t character) {
    constexpr uint32_t indexMask = 0xffff;
    constexpr size_t draftStride = 0x80;
    constexpr uintptr_t countField = 0x4c;
    if (!addresses::outfitDrafts.isKnown() || !natives::outfitDraftAdd.isKnown()) {
        return;
    }
    const uint32_t handle = savedSlotDraft(character);
    if ((handle & indexMask) == indexMask) {
        return;
    }
    const uintptr_t draft = addresses::outfitDrafts.get() + (uintptr_t{handle & indexMask} * draftStride);
    if (memory::read<uint32_t>(draft + countField) != 0) {
        return;
    }
    const List<const uint32_t> saved = savedSlotsOf(character);
    for (int32_t k = 0; k < nakedKeep::mostSavedGarments; k++) {
        const uint32_t id = saved[k * 2];
        if (id == 0) {
            break;
        }
        const uint32_t style = saved[(k * 2) + 1];
        natives::outfitDraftAdd.call<bool>(handle, id | (uint64_t{style} << 32U));
    }
}

} // namespace

namespace nakedKeep {

uint32_t savedLuciaClothes[wordsPerCharacter];
uint32_t savedJasonClothes[wordsPerCharacter];
uint32_t savedUndressed[characterCount];

void markStripped(const Person &person, List<const ClothesPiece> garments) {
    const int32_t character = characterOf(person.model());
    if (character == noCharacter) {
        return;
    }
    const List<uint32_t> dst = savedSlotsOf(character);
    int32_t used = 0;
    for (const ClothesPiece &piece : garments) {
        if (used >= mostSavedGarments) {
            break;
        }
        dst[used * 2] = piece.id;
        dst[(used * 2) + 1] = piece.style;
        used++;
    }
    for (int32_t k = used; k < mostSavedGarments; k++) {
        dst[k * 2] = 0;
        dst[(k * 2) + 1] = 0;
    }
    if (addresses::outfitsLoaded.isKnown()) {
        uintptr_t addr = addresses::outfitsLoaded.get();
        __atomic_store(&loadedOutfitsAddress, &addr, __ATOMIC_RELEASE);
    }
    const Outfit before = person.outfit();
    Tracked &state = List<Tracked>(tracked)[character];
    state.beforeId = before.id;
    state.beforeVariant = before.variant;
    uint32_t frame = frameNumber();
    state.strippedAt = frame;
    __atomic_store(&nowFrame, &frame, __ATOMIC_RELEASE);
    uint32_t changing = Clothes::isChanging() ? 1U : 0U;
    __atomic_store(&allowChange, &changing, __ATOMIC_RELEASE);
    uintptr_t object = person.object();
    __atomic_store(&state.ped, &object, __ATOMIC_RELEASE);
    uint32_t one = 1;
    __atomic_store(&List<uint32_t>(savedUndressed)[character], &one, __ATOMIC_RELEASE);
    applyOutfitHook.install();
}

void markDressed(int32_t character) {
    if (character < 0 || character >= characterCount) {
        return;
    }
    uint32_t zero = 0;
    uintptr_t noPed = 0;
    __atomic_store(&List<uint32_t>(savedUndressed)[character], &zero, __ATOMIC_RELEASE);
    __atomic_store(&List<Tracked>(tracked)[character].ped, &noPed, __ATOMIC_RELEASE);
}

List<ClothesPiece> savedGarmentsFor(int32_t character, List<ClothesPiece> room) {
    if (character < 0 || character >= characterCount) {
        return {};
    }
    const List<const uint32_t> saved = savedSlotsOf(character);
    int32_t used = 0;
    for (int32_t k = 0; k < mostSavedGarments && used < room.size(); k++) {
        const uint32_t id = saved[k * 2];
        if (id == 0) {
            break;
        }
        ClothesPiece piece = pieceOf(id);
        if (piece) {
            piece.style = saved[(k * 2) + 1];
            room[used++] = piece;
        }
    }
    return {room.begin(), used};
}

void update() {
    constexpr uint32_t checkInterval = 30;
    constexpr uint32_t settleFrames = 15;
    uint32_t frame = frameNumber();
    __atomic_store(&nowFrame, &frame, __ATOMIC_RELEASE);
    uint32_t changing = Clothes::isChanging() ? 1U : 0U;
    __atomic_store(&allowChange, &changing, __ATOMIC_RELEASE);

    if (savedUndressed[0] != 0 || savedUndressed[1] != 0) {
        if (addresses::outfitsLoaded.isKnown()) {
            uintptr_t addr = addresses::outfitsLoaded.get();
            __atomic_store(&loadedOutfitsAddress, &addr, __ATOMIC_RELEASE);
        }
        applyOutfitHook.install();
    }
    if (frame % checkInterval != 0 || changing != 0) {
        return;
    }
    for (int32_t c = 0; c < characterCount; c++) {
        if (List<uint32_t>(savedUndressed)[c] != 0) {
            protectSavedSlot(c);
        }
    }
    const Player player = Player::current();
    const int32_t character = player ? characterOf(player.model()) : noCharacter;
    if (character == noCharacter || List<uint32_t>(savedUndressed)[character] == 0) {
        return;
    }
    const Tracked &state = List<const Tracked>(tracked)[character];
    if (state.ped == player.object() && frame - state.strippedAt < settleFrames) {
        return;
    }
    static ClothesPiece room[mostClothesOnPerson];
    if (player.clothes().garments(room).size() > 0) {
        markDressed(character);
    }
}

void reset() {
    for (Tracked &state : tracked) {
        state = {};
    }
    uint32_t zero = 0;
    uintptr_t noAddr = 0;
    __atomic_store(&nowFrame, &zero, __ATOMIC_RELEASE);
    __atomic_store(&allowChange, &zero, __ATOMIC_RELEASE);
    __atomic_store(&loadedOutfitsAddress, &noAddr, __ATOMIC_RELEASE);
}

} // namespace nakedKeep
