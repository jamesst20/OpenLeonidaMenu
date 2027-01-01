#include "fake_gfx.hpp"

#include "game.hpp"
#include "ol/gfx.hpp"

#include <cstring>
#include <map>
#include <numeric>
#include <set>
#include <string_view>

namespace ol {

FakeGfxState fakeGfx;

namespace {

/* The game reports success as a non-zero byte, not as 1. */
constexpr uint8_t success = 0xe5;

/* How the engine keeps a value: its type and what it holds. */
constexpr size_t typePlace = 0x18;
constexpr size_t dataPlace = 0x20;
constexpr uint32_t numberType = 5;
constexpr uint32_t countType = 4;
constexpr uint32_t countedText = 0x46;
constexpr uint32_t countedObject = 0x48;
constexpr size_t valueSize = 0x30;

uint64_t lastObject;
std::set<uint64_t> loaders;
bool hasPlainFill; /* what is drawn now */

/* The engine links the values it returns objects in by address, so they must stay where they are. */
std::map<const uint8_t *, uint64_t> linked;

template <typename T> T readData(const void *value) {
    T data;
    std::memcpy(&data, static_cast<const uint8_t *>(value) + dataPlace, sizeof data);
    return data;
}

void returnOldObject(void *value, uint64_t object) {
    const uint64_t link = 0;
    std::memcpy(value, &link, sizeof link);
    std::memcpy(static_cast<uint8_t *>(value) + typePlace, &countedObject, sizeof countedObject);
    std::memcpy(static_cast<uint8_t *>(value) + dataPlace, &object, sizeof object);
    linked.emplace(static_cast<const uint8_t *>(value), object);
}

void returnObject(void *value) {
    const uint64_t object = ++lastObject;
    returnOldObject(value, object);
}

/* The game counts the uses of a text too, and keeps a pointer to it. */
void returnText(void *value, const std::string &text) {
    static const char *kept;
    kept = text.c_str();
    const char *const *place = &kept;
    const uint64_t link = 0;
    std::memcpy(value, &link, sizeof link);
    std::memcpy(static_cast<uint8_t *>(value) + typePlace, &countedText, sizeof countedText);
    std::memcpy(static_cast<uint8_t *>(value) + dataPlace, &place, sizeof place);
    fakeGfx.unreleasedTexts++;
}

void returnNumber(void *value, double number) {
    std::memcpy(static_cast<uint8_t *>(value) + typePlace, &numberType, sizeof numberType);
    std::memcpy(static_cast<uint8_t *>(value) + dataPlace, &number, sizeof number);
}

/* The engine has a type of its own for whole numbers. */
void returnCount(void *value, uint64_t count) {
    std::memcpy(static_cast<uint8_t *>(value) + typePlace, &countType, sizeof countType);
    std::memcpy(static_cast<uint8_t *>(value) + dataPlace, &count, sizeof count);
}

int32_t countMovedValues() {
    int32_t moved = 0;
    for (const auto &[value, object] : linked) {
        moved += readData<uint64_t>(value) != object ? 1 : 0;
    }
    return moved;
}

void noteCall(const void *context) {
    fakeGfx.lastContext = context;
    fakeGfx.calls++;
}

double textWidthOf(std::string_view html) {
    if (fakeGfx.letterWidth == 0.0) {
        return fakeGfx.textWidth;
    }
    int32_t letters = 0;
    bool isTag = false;
    for (const char letter : html) {
        isTag = isTag || letter == '<';
        letters += isTag ? 0 : 1;
        isTag = isTag && letter != '>';
    }
    return letters * fakeGfx.letterWidth;
}

uint8_t invoke(void *context, gfx::Value *result, const char *name, const gfx::Value * /*args*/, uint32_t /*count*/,
               uint64_t /*extra*/) {
    if (!fakeGfx.hasButtonIcons && std::string_view(name).ends_with(".InputIconV2")) {
        return 0;
    }
    returnObject(result);
    if (std::string_view(name) == "flash.display.Loader") {
        loaders.insert(lastObject);
        fakeGfx.loaders++;
    }
    noteCall(context);
    return success;
}

uint8_t setMember(void *context, uint64_t object, const char *member, gfx::Value *value, uint32_t /*a*/,
                  uint32_t /*b*/) {
    const std::string_view name = member;
    if (loaders.contains(object) && (name == "width" || name == "height")) {
        fakeGfx.loaderResizes++;
    }
    uint32_t type = 0;
    std::memcpy(&type, reinterpret_cast<const uint8_t *>(value) + typePlace, sizeof type);
    if (type == numberType) {
        fakeGfx.objects[object].numbers[member] = readData<double>(value);
    }
    constexpr const char *parts[] = {"red", "green", "blue"};
    for (int32_t i = 0; i < 3; i++) {
        if (name == std::string(parts[i]) + "Multiplier") {
            fakeGfx.tint[i].factor = readData<double>(value);
        } else if (name == std::string(parts[i]) + "Offset") {
            fakeGfx.tint[i].offset = readData<double>(value);
        }
    }
    if (name == "url") {
        fakeGfx.url = readData<const char *>(value);
    } else if (name == "htmlText") {
        fakeGfx.objects[object].html = readData<const char *>(value);
        fakeGfx.text.append(fakeGfx.objects[object].html).append("\n");
    }
    noteCall(context);
    fakeGfx.draws++;
    return success;
}

uint8_t getVariable(void *context, gfx::Value * /*out*/, const char *name, uint32_t /*a*/, uint32_t /*b*/,
                    uint32_t /*c*/) {
    noteCall(context);
    if (std::string_view(name) != "root") {
        return success;
    }
    fakeGfx.builds++;
    linked.clear();
    return fakeGfx.isBroken ? 0 : success;
}

uint8_t getMember(void *context, uint64_t object, const char *member, gfx::Value *out, uint32_t /*a*/, uint32_t /*b*/) {
    const std::string_view name = member;
    if (loaders.contains(object) && name == "width") {
        returnNumber(out, fakeGfx.imageWidth);
    } else if (name == "textWidth") {
        returnNumber(out, textWidthOf(fakeGfx.objects[object].html));
    } else if (name == "numChildren") {
        returnCount(out, fakeGfx.objects[object].children.size());
    } else if (name == "name") {
        returnText(out, fakeGfx.objects[object].name);
    } else if (fakeGfx.objects[object].numbers.contains(member)) {
        returnNumber(out, fakeGfx.objects[object].numbers[member]);
    } else if (name == "graphics") {
        returnOldObject(out, object); /* its calls are kept with the shape */
    } else {
        returnObject(out);
    }
    noteCall(context);
    return success;
}

/* An object is in one place only. */
void removeFromParent(uint64_t child) {
    for (auto &[number, object] : fakeGfx.objects) {
        std::erase(object.children, child);
    }
}

void changeChildren(uint64_t parent, std::string_view name, const void *args) {
    const auto child = readData<uint64_t>(args);
    removeFromParent(child);
    std::vector<uint64_t> &children = fakeGfx.objects[parent].children;
    if (name == "addChild") {
        children.push_back(child);
    } else if (name == "addChildAt") {
        const auto place = readData<double>(static_cast<const uint8_t *>(args) + valueSize);
        children.insert(children.begin() + static_cast<ptrdiff_t>(place), child);
    }
}

void release(gfx::Value *value, uint64_t /*data*/) {
    fakeGfx.unreleasedTexts -= linked.erase(reinterpret_cast<const uint8_t *>(value)) == 0 ? 1 : 0;
}

uint8_t invokeMember(void *context, uint64_t object, gfx::Value *result, const char *member, gfx::Value *args,
                     uint32_t /*count*/) {
    const std::string_view name = member;
    if (name == "getChildAt") {
        const auto place = static_cast<size_t>(readData<double>(args));
        const std::vector<uint64_t> &children = fakeGfx.objects[object].children;
        if (place >= children.size()) {
            return 0;
        }
        returnOldObject(result, children[place]);
    } else if (name == "addChild" || name == "addChildAt" || name == "removeChild") {
        changeChildren(object, name, args);
    } else if (name == "clear") {
        fakeGfx.objects[object].drawn.clear();
    } else if (name.starts_with("draw")) {
        fakeGfx.objects[object].drawn.emplace_back(name);
        if (name == "drawRoundRect" && hasPlainFill) {
            const auto number = [args](size_t place) {
                return readData<double>(reinterpret_cast<const uint8_t *>(args) + (place * valueSize));
            };
            fakeGfx.rounds.push_back(
                {.color = fakeGfx.fills.back(), .x = number(0), .width = number(2), .height = number(3)});
        }
    }
    const bool isLoader = loaders.contains(object);
    fakeGfx.loads += isLoader && name == "load" ? 1 : 0;
    fakeGfx.unloads += isLoader && name == "unload" ? 1 : 0;
    if (name == "initializePress") {
        fakeGfx.buttonIcons.push_back(static_cast<int32_t>(readData<double>(args)));
    }
    if (name == "beginGradientFill") {
        fakeGfx.gradients++;
        hasPlainFill = false;
    }
    if (name == "beginFill") {
        hasPlainFill = true;
        fakeGfx.fills.push_back(static_cast<uint32_t>(readData<double>(args)));
    }
    noteCall(context);
    return success;
}

/* The layout of the fake objects, the same as in the game. */
void putLayout() {
    using test::put;
    put(values::hudAsset, 824569);
    put(values::blurTexture, 0xdd31fa76);
    put(values::holderMovie, 0xc0);
    put(values::movieContext, 0x18);
    put(values::movieDef, 0x48);
    put(values::movieStage, 0x58);
    put(values::defPath, 0x68);
    put(values::stageRoot, 0xd8);
    put(values::rootChildren, 0xe0);
    put(values::movieListCount, 0x1c);
    put(values::movieListEntries, 0x20);
    put(values::entryHolder, 0x1348);
    put(values::stringText, 0xc);
    put(values::creatorTextures, 0x10);
    put(values::createArgsFlags, 0x10);
    put(values::imageReleaseSlot, 3);
    put(values::imageTexture, 0x38);
    put(values::texturePitch, 0x8);
    put(values::textureSize, 0x10);
    put(values::textureData, 0x18);
}

} // namespace

void putPointer(void *object, size_t place, const void *pointer) {
    std::memcpy(static_cast<uint8_t *>(object) + place, &pointer, sizeof pointer);
}

FakeMovie::FakeMovie(const char *path, uint32_t children) : rootSlot_(root_) {
    putPointer(holder_, 0xc0, movie_);
    putPointer(movie_, 0x18, &context_);
    putPointer(movie_, 0x48, definition_);
    putPointer(movie_, 0x58, stage_);
    putPointer(definition_, 0x68, path);
    putPointer(stage_, 0xd8, &rootSlot_);
    std::memcpy(root_ + 0xe0, &children, sizeof children);
}

void FakeMovie::render(int32_t times) {
    for (int32_t i = 0; i < times; i++) {
        fakeGfx.text.clear();
        fakeGfx.gradients = 0;
        fakeGfx.calls = 0;
        fakeGfx.fills.clear();
        fakeGfx.rounds.clear();
        ol_core_render(holder_);
    }
    fakeGfx.movedValues = countMovedValues();
    fakeGfx.keptValues = static_cast<int32_t>(linked.size());
}

void FakeMovie::replaceWith(FakeMovie *next) {
    putPointer(holder_, 0xc0, next ? next->movie_ : nullptr);
}

void FakeMovie::shareContextOf(const FakeMovie &other) {
    putPointer(movie_, 0x18, &other.context_);
}

uint64_t addFakeObject(uint64_t parent, const FakeObject &object) {
    const uint64_t number = ++lastObject;
    fakeGfx.objects[number] = object;
    fakeGfx.objects[parent].children.push_back(number);
    return number;
}

void installFakeGfx(Host &host) {
    /* Four pixels, each with a colour of its own. */
    static uint8_t data[(Picture::colors * 3) + (2 * 2)] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    std::iota(std::end(data) - 4, std::end(data), uint8_t{0});
    fakeGfx = {};
    lastObject = 0;
    loaders.clear();
    linked.clear();
    test::put(addresses::gfxInvoke, invoke);
    test::put(addresses::gfxSetMember, setMember);
    test::put(addresses::gfxGetMember, getVariable);
    test::put(addresses::gfxGetMemberObj, getMember);
    test::put(addresses::gfxInvokeMember, invokeMember);
    test::put(addresses::gfxRelease, release);
    putLayout();
    for (const char *name : {"Red", "Green"}) { /* two of the themes of the test menu */
        HeaderPicture &header = host.headers[name[0] == 'R' ? 0 : 1];
        copyText(header.name, name);
        header.picture = {.data = data, .width = 2, .height = 2};
    }
}

} // namespace ol
