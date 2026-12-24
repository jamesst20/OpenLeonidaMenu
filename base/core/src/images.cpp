#include "core/images.hpp"

#include "core/host.hpp"
#include "ol/log.hpp"
#include "ol/text.hpp"
#include "ol/theme.hpp"

namespace ol {

namespace {

/* The game passes it by value as two packed floats in one register. */
struct Vec2 {
    float x, y;
};

struct ImageSize {
    uint32_t width;
    uint32_t height;
};

using CreateImage = void *(uint64_t, uint64_t, ImageSize *size, uint64_t, uint64_t, uint64_t);

/* Wraps a texture the game already has, named by hash, as a GFx image. */
using WrapTexture = void *(uint64_t manager, uint64_t dictionary, uint32_t texture, uint32_t flags, uint32_t, uint32_t,
                           Vec2 origin, Vec2 size);

uint64_t field(const void *object, ValueId place) {
    return *reinterpret_cast<const uint64_t *>(static_cast<const uint8_t *>(object) + place.get());
}

void releaseImage(void *image) {
    using Release = void(void *image);
    Release *const *functions = *static_cast<Release *const *const *>(image);
    functions[values::imageReleaseSlot.get()](image);
}

/* What one of our URLs shows: pixels from the loader, or a horizontal gradient. */
struct ImageSource {
    Picture picture = {};
    Accent gradient = {};

    void writePixel(int32_t x, int32_t y, uint8_t *rgb) const;
    void write(uint8_t *data, uint64_t pitch) const;
};

void ImageSource::writePixel(int32_t x, int32_t y, uint8_t *rgb) const {
    if (picture.rgb) {
        const auto pixel = (static_cast<size_t>(y) * static_cast<size_t>(picture.width)) + static_cast<size_t>(x);
        __builtin_memcpy(rgb, picture.rgb + (pixel * 3), 3);
        return;
    }
    const float way = static_cast<float>(x) / static_cast<float>(picture.width - 1);
    for (uint32_t i = 0; i < 3; i++) {
        const uint32_t shift = 16 - (8 * i);
        const auto left = static_cast<float>((gradient.left >> shift) & 0xFFU);
        const auto right = static_cast<float>((gradient.right >> shift) & 0xFFU);
        rgb[i] = static_cast<uint8_t>(left + ((right - left) * way) + 0.5F);
    }
}

void ImageSource::write(uint8_t *data, uint64_t pitch) const {
    for (int32_t y = 0; y < picture.height; y++) {
        uint8_t *pixel = data + (static_cast<uint64_t>(y) * pitch);
        for (int32_t x = 0; x < picture.width; x++, pixel += 4) {
            writePixel(x, y, pixel);
            pixel[3] = 255;
        }
    }
}

bool isUsable(const Picture &picture) {
    return picture.rgb && picture.width > 0 && picture.height > 0;
}

bool findImage(const char *url, ImageSource &out) {
    if (sameText(url, urls::header)) {
        out.picture = host()->header;
        return isUsable(out.picture);
    }
    if (sameText(url, urls::footer)) {
        out.picture = host()->footer;
        return isUsable(out.picture);
    }
    for (int32_t i = 0; accentNames[i]; i++) {
        if (sameText(url, accentUrl(i).text())) {
            out.picture = {.rgb = nullptr, .width = 512, .height = 4};
            out.gradient = accents[i];
            return true;
        }
    }
    return false;
}

void *blurredScene(const void *creator, const void *args) {
    constexpr int32_t largest = 0x2000;
    const uint64_t manager = field(creator, values::creatorTextures);
    const auto *size = reinterpret_cast<const volatile int32_t *>(addresses::blurSize.get());
    const int32_t width = size[0];
    const int32_t height = size[1];
    if (!manager || width <= 0 || height <= 0 || width > largest || height > largest) {
        return nullptr;
    }
    auto *const wrap = addresses::gfxTextureImage.function<WrapTexture>();
    return wrap(manager, 0, static_cast<uint32_t>(values::blurTexture.get()),
                static_cast<uint32_t>(field(args, values::createArgsFlags)), 0x3fffff, 0, {.x = 0.0F, .y = 0.0F},
                {.x = static_cast<float>(width), .y = static_cast<float>(height)});
}

void *newImage(const ImageSource &source) {
    ImageSize size = {
        .width = static_cast<uint32_t>(source.picture.width),
        .height = static_cast<uint32_t>(source.picture.height),
    };
    void *image = addresses::gfxCreateImage.function<CreateImage>()(1, 1, &size, 0, 0, 0);
    if (!image) {
        return nullptr;
    }
    const auto *texture = reinterpret_cast<const void *>(field(image, values::imageTexture));
    if (!texture) {
        releaseImage(image);
        return nullptr;
    }
    const uint64_t pitch = field(texture, values::texturePitch);
    auto *data = reinterpret_cast<uint8_t *>(field(texture, values::textureData));
    if (__builtin_memcmp(texture, &size, sizeof size) != 0 || !data || pitch < uint64_t{size.width} * 4 ||
        field(texture, values::textureSize) < pitch * size.height) {
        log("[ol] gfx image texture unexpected");
        releaseImage(image);
        return nullptr;
    }
    source.write(data, pitch);
    return image;
}

/* Whether we hold one of the game's blur requests. */
bool blurWanted;

} // namespace

NumberedUrl::NumberedUrl(const char *start, int32_t number) {
    TextWriter(text_).append(start, number);
}

NumberedUrl accentUrl(int32_t accent) {
    return {"img://0/186937550", accent};
}

/* The dictionary of the game's map icons, and in it a texture as a signed 32-bit number. */
NumberedUrl iconUrl(uint32_t icon) {
    return {"img://7862371198674901435/", static_cast<int32_t>(icon)};
}

void *createImage(const void *creator, const void *args, const void *url) {
    if (!url) {
        return nullptr;
    }
    /* The game's string: a tagged pointer to a header and then the text. */
    const uintptr_t string = *static_cast<const uintptr_t *>(url) & ~uintptr_t{3};
    if (!string) {
        return nullptr;
    }
    const auto *text = reinterpret_cast<const char *>(string + values::stringText.get());
    if (sameText(text, urls::blur)) {
        return blurredScene(creator, args);
    }
    ImageSource source;
    return findImage(text, source) ? newImage(source) : nullptr;
}

void resetSceneBlur() {
    blurWanted = false;
}

void setSceneBlur(bool wanted) {
    if (wanted == blurWanted) {
        return;
    }
    __atomic_fetch_add(reinterpret_cast<int32_t *>(addresses::blurRequests.get()), wanted ? 1 : -1, __ATOMIC_ACQ_REL);
    blurWanted = wanted;
}

} // namespace ol
