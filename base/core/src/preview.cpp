#include "core/preview.hpp"

#include "core/panel.hpp"
#include "ol/game.hpp"
#include "ol/native.hpp"

namespace ol {

namespace {

/* The game's list of textures to load, here always with one. */
struct TextureRequest {
    uint64_t reserved;
    uint32_t count;
    uint32_t reserved2;
    uint32_t stride;
    uint32_t reserved3[5];
    uint64_t texture;
};

static_assert(offsetof(TextureRequest, texture) == 0x28, "texture requests must match the game");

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
    /* Keeps the texture loaded for now, asking for it the first time. */
    void use(uint64_t texture) {
        Slot *slot = find(texture);
        if (texture == 0 || slot) {
            if (slot) {
                slot->lastUsed = frameNumber();
            }
            return;
        }
        if (Slot *free = find(0)) {
            const TextureRequest list = {.count = 1, .stride = sizeof texture, .texture = texture};
            const int32_t request = addresses::textureRequest.function<int32_t(const TextureRequest *)>()(&list);
            if (request >= 0) {
                *free = {.texture = texture, .request = request, .lastUsed = frameNumber()};
            }
        }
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
Texture wanted; /* the selected item's */
Texture shown;  /* the last one that was ready */
Drawing lastDrawing;
bool drawn;

Texture pictureAt(const Page &page, int32_t index) {
    if (!page.picture || !page.items.contains(index) || page.items[index].kind() == ItemKind::Section) {
        return {};
    }
    return page.picture(page.items[index]);
}

void draw(const Texture &texture, const Box &place) {
    const float width = texture.square ? place.height : place.width;
    const DrawList &list = drawListOf(addresses::frameIndex);
    const uint32_t before = list.count;
    /* The dictionary and the only texture in it have the same name. */
    natives::drawTexture.call(texture.name, texture.name, (place.x + (place.width * 0.5F)) / stageWidth,
                              (place.y + (place.height * 0.5F)) / stageHeight, width / stageWidth,
                              place.height / stageHeight, 0.0F, 255, 255, 255, 255, 0.0F, 0.0F, 1.0F, 1.0F);
    if (before < DrawList::capacity && list.count == before + 1) {
        lastDrawing = list.drawings[before];
        drawn = true;
    }
}

} // namespace

void resetPreview() {
    cache.forget();
    wanted = {};
    shown = {};
    drawn = false;
}

bool isPreviewVisible() {
    return wanted.name != 0;
}

bool lastPreviewDrawing(Drawing &out) {
    if (drawn) {
        out = lastDrawing;
    }
    return drawn;
}

/* The game empties the list of a frame before it runs the scripts, but some of them run earlier, and sometimes the
 * frame hook is not called at all. What the tick drew is then missing in that frame. */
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

void updatePreview(const Navigation &navigation, const Theme &theme) {
    if (!areKnown(needs<addresses::textureRequest, addresses::textureRelease, natives::textureLoaded,
                        natives::drawTexture, addresses::drawLists, addresses::frameIndex, addresses::frameDrawn>)) {
        return;
    }
    const Navigation::Level &level = navigation.top();
    wanted = navigation.isOpen() && theme.showsPictures ? pictureAt(*level.page, level.cursor) : Texture{};
    if (wanted.name == 0) {
        shown = {};
    } else {
        cache.use(wanted.name);
        cache.use(pictureAt(*level.page, level.cursor + 1).name);
        cache.use(pictureAt(*level.page, level.cursor - 1).name);
        if (cache.isLoaded(wanted.name)) {
            shown = wanted;
        }
        cache.use(shown.name);
    }
    cache.releaseUnused();
    drawn = drawn && shown.name != 0;
    if (shown.name != 0) {
        draw(shown, Card(theme, Panel(theme, navigation.visibleRows())).picture);
    }
}

} // namespace ol
