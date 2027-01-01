#include "core/preview.hpp"
#include "core/texture_abi.hpp"

#include "core/own_pictures.hpp"
#include "core/panel.hpp"
#include "core/texture_names.hpp"
#include "core/view.hpp"
#include "ol/game.hpp"
#include "ol/memory.hpp"
#include "ol/native.hpp"

namespace ol {

namespace {

/* The game's list of textures to load, here always with one. */
using detail::TextureRequest;

/* What scripts drew in one frame. */
struct DrawList {
    static constexpr uint32_t capacity = 400;

    Drawing drawings[capacity];
    uint32_t count;
    uint32_t reserved;
};

static_assert(sizeof(DrawList) == 0x7d08, "the draw list must match the game");

/* The game keeps the lists of two frames. */
DrawList &drawListOf(AddressId frame) {
    return reinterpret_cast<DrawList *>(addresses::drawLists.get())[frame.variable<uint32_t>() & 1U];
}

/* The textures that the menu asked the game to load. */
class TextureCache {
  public:
    /* Keeps the texture loaded for now, asking for it the first time. Returns false when the game does not have it. */
    bool use(uint64_t texture) {
        if (texture == 0) {
            return false;
        }
        if (Slot *slot = find(texture)) {
            slot->lastUsed = frameNumber();
            return true;
        }
        if (!hasTexture(texture)) {
            return false;
        }
        Slot *const free = find(0);
        if (!free) {
            return true; /* later */
        }
        const TextureRequest list = {.count = 1, .stride = sizeof texture, .texture = texture};
        const int32_t request = addresses::textureRequest.function<int32_t(const TextureRequest *)>()(&list);
        if (request >= 0) {
            *free = {.texture = texture, .request = request, .lastUsed = frameNumber()};
        }
        return request >= 0;
    }

    [[nodiscard]] bool isLoaded(uint64_t texture) {
        return find(texture) && natives::textureLoaded.call<bool>(texture);
    }

    /* A texture must outlive the frames that were drawn with it. */
    void releaseUnused() {
        constexpr uint32_t keepFrames = 5;
        for (Slot &slot : slots_) {
            if (slot.texture != 0 && frameNumber() - slot.lastUsed > keepFrames) {
                addresses::textureRelease.function<void(int32_t request)>()(slot.request);
                slot = {};
            }
        }
    }

    void forget() {
        for (Slot &slot : slots_) {
            slot = {};
        }
    }

  private:
    struct Slot {
        uint64_t texture = 0; /* 0 when the slot is free */
        int32_t request = 0;
        uint32_t lastUsed = 0;
    };

    Slot *find(uint64_t texture) {
        for (Slot &slot : slots_) {
            if (slot.texture == texture) {
                return &slot;
            }
        }
        return nullptr;
    }

    Slot slots_[8];
};

TextureCache cache;
Texture wanted;   /* the selected item's */
Texture shown;    /* the last one that was ready */
float shownRatio; /* how much wider than high it is */
Drawing lastDrawing;
bool drawn;
PictureFacts facts; /* of the selected item */

Texture pictureAt(const Page &page, int32_t index) {
    if (!page.picture || !page.items.contains(index) || page.items[index].isOnlyText()) {
        return {};
    }
    return page.picture(page.items[index]);
}

PictureFacts factsAt(const Page &page, int32_t index) {
    PictureFacts out;
    if (page.facts) {
        page.facts(out, page.items[index]);
    }
    return out;
}

/* The largest box of this shape in the middle of a place. */
Box fitted(const Box &place, float ratio) {
    const bool isWide = ratio * place.height >= place.width;
    const float width = isWide ? place.width : place.height * ratio;
    const float height = isWide ? place.width / ratio : place.height;
    return {
        .x = place.x + ((place.width - width) * 0.5F),
        .y = place.y + ((place.height - height) * 0.5F),
        .width = width,
        .height = height,
    };
}

/* What it added to the game's list, or nullptr. */
const Drawing *draw(uint64_t texture, const Box &place, int32_t opacity) {
    const DrawList &list = drawListOf(addresses::frameIndex);
    const uint32_t before = list.count;
    /* The dictionary and the only texture in it have the same name. */
    natives::drawTexture.call(texture, texture, (place.x + (place.width * 0.5F)) / stageWidth,
                              (place.y + (place.height * 0.5F)) / stageHeight, place.width / stageWidth,
                              place.height / stageHeight, 0.0F, 255, 255, 255, opacity, 0.0F, 0.0F, 1.0F, 1.0F);
    return before < DrawList::capacity && list.count == before + 1 ? &list.drawings[before] : nullptr;
}

/* For one that is loaded. */
float ratioOf(const Texture &texture) {
    constexpr float wide = 2.0F;
    constexpr uint16_t largest = 0x2000;
    if (!texture.ownShape) {
        return texture.square ? 1.0F : wide;
    }
    const auto size = memory::read<detail::GameTexture>(textureOf(texture.name));
    const bool isKnown = size.width != 0 && size.height != 0 && size.width <= largest && size.height <= largest;
    return isKnown ? static_cast<float>(size.width) / static_cast<float>(size.height) : 1.0F;
}

bool canDraw() {
    return areKnown(needs<addresses::textureRequest, addresses::textureRelease, natives::textureLoaded,
                          natives::drawTexture, addresses::drawLists, addresses::frameIndex, addresses::frameDrawn>);
}

} // namespace

void resetPreview() {
    cache.forget();
    wanted = {};
    shown = {};
    drawn = false;
    facts = {};
}

bool isPreviewVisible() {
    return wanted.name != 0;
}

uint64_t ownPreview() {
    return isOwnPicture(wanted.name) ? wanted.name : 0;
}

const PictureFacts &pictureFacts() {
    return facts;
}

void PictureFacts::addBar(const char *label, const char *value, float fill) {
    if (barCount == mostBars) {
        return;
    }
    Bar &bar = bars[barCount++];
    ShownWriter(bar.label).append(MenuText{label});
    TextWriter(bar.value).append(value);
    bar.fill = clamp(fill, 0.0F, 1.0F);
}

PictureState loadPicture(uint64_t name) {
    if (!canDraw() || !cache.use(name)) {
        return PictureState::Missing;
    }
    return cache.isLoaded(name) ? PictureState::Loaded : PictureState::Loading;
}

/* The game looks it up to draw it, and the first number of what it adds to its list is the texture. */
uintptr_t textureOf(uint64_t name) {
    constexpr Box place = {.x = 0.0F, .y = 0.0F, .width = 1.0F, .height = 1.0F};
    constexpr int32_t invisible = 0;
    const Drawing *const drawing = draw(name, place, invisible);
    return drawing ? drawing->data[0] : 0;
}

bool lastPreviewDrawing(Drawing &out) {
    if (drawn) {
        out = lastDrawing;
    }
    return drawn;
}

/* The game empties the list of a frame before it runs the scripts, but some of them run earlier. What the tick drew
 * after one of those is missing in that frame. */
void restorePreview(const Drawing &drawing) {
    DrawList &list = drawListOf(addresses::frameDrawn);
    const uint32_t count = list.count;
    for (uint32_t i = 0; i < count && i < DrawList::capacity; i++) {
        if (__builtin_memcmp(&list.drawings[i], &drawing, sizeof drawing) == 0) {
            return;
        }
    }
    if (count < DrawList::capacity) {
        list.drawings[count] = drawing;
        list.count = count + 1;
    }
}

void updatePreview(const Navigation &navigation, const Theme &theme, float opacity) {
    if (!canDraw()) {
        return;
    }
    const Navigation::Level &level = navigation.top();
    const bool isFadingOut = !isMenuShown(navigation) && opacity > 0.0F;
    wanted = isMenuShown(navigation) && theme.showsPictures && !isPickingColor() ? pictureAt(*level.page, level.cursor)
                                                                                 : Texture{};
    if (isFadingOut) {
        cache.use(shown.name);
    } else if (isOwnPicture(wanted.name)) {
        facts = factsAt(*level.page, level.cursor);
        shown = {};
    } else if (!cache.use(wanted.name)) {
        wanted = {};
        shown = {};
    } else {
        facts = factsAt(*level.page, level.cursor);
        cache.use(pictureAt(*level.page, level.cursor + 1).name);
        cache.use(pictureAt(*level.page, level.cursor - 1).name);
        if (shown.name != wanted.name && cache.isLoaded(wanted.name)) {
            shown = wanted;
            shownRatio = ratioOf(shown);
        }
        cache.use(shown.name);
    }
    cache.releaseUnused();
    drawn = drawn && shown.name != 0;
    if (shown.name != 0) {
        const auto alpha = static_cast<int32_t>(255.0F * opacity);
        const Box place = Card(theme, Panel(theme, navigation.visibleRows()), facts.barCount).picture;
        if (const Drawing *const drawing = draw(shown.name, fitted(place, shownRatio), alpha)) {
            lastDrawing = *drawing;
            drawn = true;
        }
    }
}

} // namespace ol
