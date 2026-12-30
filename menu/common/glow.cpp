#include "common/glow.hpp"

#include "common/entity_data.hpp"

using namespace ol;

namespace {

constexpr uint32_t focusEffect = 0x0ccbb65b;
constexpr uint32_t glowEffect = 0x7cf6f87b; /* a copy of it, which only scripts could play */

/* --- The effect ------------------------------------------------------------------------------ */

constexpr uintptr_t layerCountField = 0x28;
constexpr uintptr_t layersField = 0x30;
constexpr uintptr_t partCountField = 0x11c;
constexpr uintptr_t partsField = 0x120;

/* One colour, or one change of the picture, for all that has a certain mask. */
constexpr uintptr_t layerSize = 0x38;
constexpr uintptr_t layerMaskField = 0x8;
constexpr uintptr_t layerPlainField = 0xd;
constexpr uintptr_t layerColorField = 0x10;
constexpr uintptr_t layerBrightnessField = 0x14;
constexpr uint32_t firstColorMask = 2;

/* What an effect does is made of parts, and each has a strength. */
constexpr uintptr_t partSize = 0x80;
constexpr uintptr_t partStrengthField = 0x24;
constexpr uintptr_t partPlaceField = 0x68; /* in the list for its kind */
constexpr uintptr_t partKindField = 0x6c;

enum class PartKind : uint32_t { Layer = 1 };

uintptr_t findEffect(uint32_t name) {
    constexpr uintptr_t entrySize = 0x30;
    const uintptr_t table = menu::addresses::pictureEffects.get();
    const uintptr_t entries = memory::readPointer(table);
    const int32_t size = entries != 0 ? memory::read<uint16_t>(table + sizeof(uintptr_t)) : 0;
    for (int32_t i = 0; i < size; i++) {
        const uintptr_t effect = memory::readPointer(entries + (static_cast<uintptr_t>(i) * entrySize));
        if (effect != 0 && memory::read<uint32_t>(effect) == name) {
            return effect;
        }
    }
    return 0;
}

uintptr_t partAt(uintptr_t effect, int32_t index) {
    return memory::readPointer(effect + partsField) + (static_cast<uintptr_t>(index) * partSize);
}

uintptr_t layerAt(uintptr_t effect, uint32_t place) {
    return memory::readPointer(effect + layersField) + (place * layerSize);
}

/* Whether it is one of the four layers for entities. The others change the world around. */
bool isColor(uintptr_t effect, uintptr_t part) {
    const auto place = memory::read<uint32_t>(part + partPlaceField);
    if (memory::read<PartKind>(part + partKindField) != PartKind::Layer ||
        place >= memory::read<uint32_t>(effect + layerCountField)) {
        return false;
    }
    const auto mask = memory::read<uint32_t>(layerAt(effect, place) + layerMaskField);
    return mask >= firstColorMask && mask < firstColorMask + GlowPicture::layerCount;
}

/* The layers paint light and not what is on the screen, so the middle of it is much darker. */
constexpr uint32_t lightOf(uint32_t color) {
    const auto light = [color](uint32_t shift) {
        const uint32_t part = (color >> shift) & 0xFFU;
        return part * part / 255U;
    };
    return light(16) | (light(8) << 8U) | (light(0) << 16U) | 0xFF000000U;
}

static_assert(lightOf(0xFF8000) == 0xFF0040FF);

/* Green for friends and green for animals can share a layer. */
constexpr bool areAlike(uint32_t a, uint32_t b) {
    constexpr int32_t most = 64;
    int32_t difference = 0;
    for (uint32_t shift = 0; shift < 24; shift += 8) {
        const int32_t part = static_cast<int32_t>((a >> shift) & 0xFFU) - static_cast<int32_t>((b >> shift) & 0xFFU);
        difference += part < 0 ? -part : part;
    }
    return difference < most;
}

bool isPlaying(uint32_t effect) {
    return menu::natives::pictureEffectOn.call<bool>(effect);
}

/* Two switches, and masks are drawn while one of them is on. */
struct MaskUsers {
    uint8_t game;
    uint8_t scripts;
};

MaskUsers maskUsers() {
    return memory::read<MaskUsers>(menu::addresses::entityMasksUsed.get());
}

/* --- The masks ------------------------------------------------------------------------------- */

constexpr uint8_t throughWalls = 255; /* twice the strength of the game, which is hard to see */

constexpr uintptr_t maskOthersField = 0x1c;
constexpr uintptr_t maskThroughWallsField = 0x22;
constexpr uintptr_t maskLayersField = 0x2c;

constexpr GlowMask maskFor(int32_t layer) {
    return {.layers = 0xFFU << (static_cast<uint32_t>(layer) * 8U), .throughWalls = throughWalls};
}

/* A bit for each layer that the mask has something of. */
constexpr uint32_t layersOf(const GlowMask &mask) {
    uint32_t layers = 0;
    for (uint32_t i = 0; i < GlowPicture::layerCount; i++) {
        layers |= ((mask.layers >> (i * 8U)) & 0xFFU) != 0 ? 1U << i : 0U;
    }
    return layers;
}

static_assert(layersOf(maskFor(0)) == 1 && layersOf(maskFor(3)) == 8);

/* What draws an entity is made of several things. This is the one with the mask, or 0 while it is not drawn. */
uintptr_t maskPlaceOf(uintptr_t object) {
    constexpr uintptr_t drawingField = 0x28;
    constexpr uintptr_t stateField = 0x14; /* negative until all of it is loaded */
    constexpr uintptr_t kindsField = 0x2d; /* the first bit: there is one with a mask */
    constexpr uintptr_t countField = 0x1c;
    constexpr uintptr_t thingsField = 0x20;
    constexpr uintptr_t kindField = 0x10;
    constexpr uint32_t maskKind = 9;
    constexpr uint32_t mostThings = 32;
    const uintptr_t drawing = object != 0 ? memory::readPointer(object + drawingField) : 0;
    if (drawing == 0 || memory::read<int16_t>(drawing + stateField) < 0 ||
        (memory::read<uint8_t>(drawing + kindsField) & 1U) == 0) {
        return 0;
    }
    const uintptr_t things = memory::readPointer(drawing + thingsField);
    const auto size = memory::read<uint32_t>(drawing + countField);
    for (uint32_t i = 0; things != 0 && i < size && i < mostThings; i++) {
        const uintptr_t thing = memory::readPointer(things + (i * sizeof(uintptr_t)));
        if (thing != 0 && memory::read<uint32_t>(thing + kindField) == maskKind) {
            return thing;
        }
    }
    return 0;
}

GlowMask readMask(uintptr_t place) {
    return {
        .layers = memory::read<uint32_t>(place + maskLayersField),
        .others = memory::read<uint16_t>(place + maskOthersField),
        .throughWalls = memory::read<uint8_t>(place + maskThroughWallsField),
    };
}

/* The game cuts off what is behind the point, so this ends up as the same byte again. */
constexpr float amountOf(uint32_t byte) {
    return byte == 0 ? 0.0F : (static_cast<float>(byte) + 0.5F) / 255.0F;
}

void writeMask(uintptr_t object, const GlowMask &mask) {
    using Write = void(uintptr_t object, const float *amounts, bool isForAttached, float throughWalls);
    const float amounts[] = {
        amountOf(mask.layers & 0xFFU),          amountOf((mask.layers >> 8U) & 0xFFU),
        amountOf((mask.layers >> 16U) & 0xFFU), amountOf(mask.layers >> 24U),
        amountOf(mask.others & 0xFFU),          amountOf(static_cast<uint32_t>(mask.others) >> 8U),
    };
    menu::addresses::entityMask.function<Write>()(object, amounts, false, amountOf(mask.throughWalls));
}

/* Calls `visit` for what somebody holds and wears. */
template <typename Visit> void eachAttached(uintptr_t object, Visit visit) {
    constexpr uintptr_t firstField = 0x18;
    constexpr uintptr_t nextField = 0x20;
    constexpr int32_t most = 8;
    const uintptr_t own = dataOf(object, menu::addresses::entityAttachment);
    uintptr_t attached = own != 0 ? memory::readPointer(own + firstField) : 0;
    for (int32_t i = 0; attached != 0 && i < most; i++) {
        if (memory::read<EntityKind>(attached + values::entityKind.get()) == EntityKind::Object) {
            visit(Entity::of(attached));
        }
        const uintptr_t place = dataOf(attached, menu::addresses::entityAttachment);
        attached = place != 0 ? memory::readPointer(place + nextField) : 0;
    }
}

} // namespace

/* --- The effect ------------------------------------------------------------------------------ */

bool GlowPicture::isFree() const {
    const MaskUsers users = maskUsers();
    return users.game == 0 && (users.scripts == 0 || hasMasks_) && !isPlaying(focusEffect);
}

/* Leaves only the colours of the effect. Returns false when it is not the effect we know. */
bool GlowPicture::borrowParts() {
    const uintptr_t effect = findEffect(glowEffect);
    const auto size = effect != 0 ? memory::read<uint32_t>(effect + partCountField) : 0;
    if (size == 0 || size > mostParts) {
        return false;
    }
    partCount_ = static_cast<int32_t>(size);
    int32_t colors = 0;
    for (int32_t i = 0; i < partCount_; i++) {
        const uintptr_t part = partAt(effect, i);
        strengths_[i] = memory::read<float>(part + partStrengthField);
        colors += isColor(effect, part) ? 1 : 0;
    }
    if (colors != layerCount) {
        return false;
    }
    for (int32_t i = 0; i < layerCount; i++) {
        const uintptr_t place = layerPlace(effect, i);
        if (place == 0) {
            return false;
        }
        layers_[i] = {.before = readLook(place)};
    }
    taken_ = 0;
    claimed_ = 0;
    for (int32_t i = 0; i < partCount_; i++) {
        const uintptr_t part = partAt(effect, i);
        if (!isColor(effect, part)) {
            memory::write<float>(part + partStrengthField, 0.0F);
        }
    }
    return true;
}

void GlowPicture::giveBackParts() {
    const uintptr_t effect = findEffect(glowEffect);
    if (effect == 0 || memory::read<uint32_t>(effect + partCountField) != static_cast<uint32_t>(partCount_)) {
        return;
    }
    for (int32_t i = 0; i < partCount_; i++) {
        memory::write<float>(partAt(effect, i) + partStrengthField, strengths_[i]);
    }
    for (int32_t i = 0; i < layerCount; i++) {
        if (const uintptr_t place = layerPlace(effect, i); place != 0) {
            writeLook(place, layers_[i].before);
        }
    }
}

uintptr_t GlowPicture::layerPlace(uintptr_t effect, int32_t index) {
    const auto size = memory::read<uint32_t>(effect + layerCountField);
    for (uint32_t i = 0; i < size; i++) {
        const uintptr_t layer = layerAt(effect, i);
        if (memory::read<uint32_t>(layer + layerMaskField) == firstColorMask + static_cast<uint32_t>(index)) {
            return layer;
        }
    }
    return 0;
}

GlowPicture::Look GlowPicture::readLook(uintptr_t place) {
    return {
        .color = memory::read<uint32_t>(place + layerColorField),
        .brightness = memory::read<float>(place + layerBrightnessField),
        .isPlain = memory::read<uint8_t>(place + layerPlainField) != 0,
    };
}

void GlowPicture::writeLook(uintptr_t place, const Look &look) {
    memory::write<uint32_t>(place + layerColorField, look.color);
    memory::write<float>(place + layerBrightnessField, look.brightness);
    memory::write<uint8_t>(place + layerPlainField, look.isPlain ? 1 : 0);
}

void GlowPicture::paint(uintptr_t effect, int32_t index, uint32_t color) {
    constexpr float brightness = 2.0F; /* above 1, to stand out in the sun too */
    if (const uintptr_t place = effect != 0 ? layerPlace(effect, index) : 0; place != 0) {
        writeLook(place, {.color = lightOf(color), .brightness = brightness, .isPlain = true});
        layers_[index].color = color;
        exact_ |= 1U << static_cast<uint32_t>(index);
    }
}

int32_t GlowPicture::layerFor(uint32_t color) {
    for (int32_t i = 0; i < layerCount; i++) {
        const uint32_t bit = 1U << static_cast<uint32_t>(i);
        if ((taken_ & bit) == 0 || !areAlike(layers_[i].color, color)) {
            continue;
        }
        claimed_ |= bit;
        if (layers_[i].color == color) {
            exact_ |= bit;
        } else if (((exact_ | wasExact_) & bit) == 0) { /* nobody needs the old one, as while the player picks one */
            paint(findEffect(glowEffect), i, color);
        }
        return i;
    }
    const uintptr_t effect = findEffect(glowEffect);
    for (int32_t i = 0; effect != 0 && i < layerCount; i++) {
        const uint32_t bit = 1U << static_cast<uint32_t>(i);
        if ((taken_ & bit) == 0 && layerPlace(effect, i) != 0) {
            paint(effect, i, color);
            taken_ |= bit;
            claimed_ |= bit;
            return i;
        }
    }
    return -1;
}

void GlowPicture::keepLayers(uint32_t seen) {
    taken_ = claimed_ | seen;
    claimed_ = 0;
    wasExact_ = exact_;
    exact_ = 0;
}

bool GlowPicture::start() {
    if (isPlaying(glowEffect) || !borrowParts()) {
        return false;
    }
    keepOn();
    return true;
}

/* A script may have stopped it. */
void GlowPicture::keepOn() {
    if (maskUsers().scripts == 0) {
        menu::natives::entityMasksOn.call();
        hasMasks_ = true;
    }
    if (!isPlaying(glowEffect)) {
        menu::natives::pictureEffectStart.call(glowEffect);
    }
}

void GlowPicture::update(bool isWanted) {
    constexpr uint32_t checkFrames = 30;
    switch (stage_) {
    case Stage::Off:
        if (isWanted && isFree() && start()) {
            stage_ = Stage::On;
        }
        break;
    case Stage::On:
        if (!isWanted || !isFree()) {
            menu::natives::pictureEffectStop.call(glowEffect);
            if (hasMasks_) {
                menu::natives::entityMasksOff.call();
                hasMasks_ = false;
            }
            stage_ = Stage::Ending;
        } else if (frameNumber() % checkFrames == 0) {
            keepOn();
        }
        break;
    case Stage::Ending: /* what the parts do would be seen until the game has stopped it */
        if (!isPlaying(glowEffect)) {
            giveBackParts();
            stage_ = Stage::Off;
        }
        break;
    }
}

/* --- The masks ------------------------------------------------------------------------------- */

Glow::Mark *Glow::markOf(const Entity &entity, const GlowMask &current) {
    for (Mark &mark : marks_) {
        if (mark.entity == entity) {
            return &mark;
        }
    }
    return marks_.add({.entity = entity, .before = current, .shown = current}) ? &marks_[marks_.size() - 1] : nullptr;
}

/* Without a mask it stays as the game has it. */
void Glow::setMask(const Entity &entity, const GlowMask *mask) {
    const uintptr_t object = entity.object();
    const uintptr_t place = maskPlaceOf(object);
    if (place == 0) {
        return;
    }
    const GlowMask current = readMask(place);
    Mark *const mark = markOf(entity, current);
    if (!mark) {
        return;
    }
    mark->isWanted = true;
    if (current != mark->shown) { /* the game changed it meanwhile */
        mark->before = current;
        mark->shown = current;
    }
    const GlowMask wanted = mask ? *mask : mark->before;
    if (wanted != current && changesLeft_ > 0) {
        changesLeft_--;
        writeMask(object, wanted);
        mark->shown = wanted;
    }
}

void Glow::show(const Entity &entity, uint32_t color, bool onlyBehindWalls) {
    constexpr uint32_t checkFrames = 4;
    isWanted_ = true;
    if (!picture_.isOn()) {
        return;
    }
    const uintptr_t object = entity.object();
    const uintptr_t place = maskPlaceOf(object);
    Mark *const mark = place != 0 ? markOf(entity, readMask(place)) : nullptr;
    if (!mark) {
        return;
    }
    if (onlyBehindWalls && (frameNumber() + entity.handle().lo) % checkFrames == 0) {
        mark->isHidden = menu::natives::entityOccluded.call<bool>(entity);
    }
    /* Without a layer it has to give up its old one, or two choices could wait for each other. */
    const int32_t layer = !onlyBehindWalls || mark->isHidden ? picture_.layerFor(color) : -1;
    const GlowMask glow = maskFor(layer < 0 ? 0 : layer);
    const GlowMask *const mask = layer >= 0 ? &glow : nullptr;
    setMask(entity, mask);
    if (entity.asPerson()) {
        eachAttached(object, [this, mask](const Entity &attached) { setMask(attached, mask); });
    }
}

void Glow::giveBack(const Mark &mark) {
    const uintptr_t object = mark.entity.object();
    const uintptr_t place = maskPlaceOf(object);
    if (place != 0 && mark.before != mark.shown && readMask(place) == mark.shown) {
        writeMask(object, mark.before);
    }
}

void Glow::update() {
    uint32_t seen = 0;
    picture_.update(isWanted_);
    for (int32_t i = marks_.size() - 1; i >= 0; i--) {
        if (!marks_[i].isWanted || !picture_.isOn()) {
            giveBack(marks_[i]);
            marks_.remove(i);
        } else {
            marks_[i].isWanted = false;
            seen |= marks_[i].shown != marks_[i].before ? layersOf(marks_[i].shown) : 0;
        }
    }
    picture_.keepLayers(seen);
    changesLeft_ = mostChanges;
    isWanted_ = false;
}
