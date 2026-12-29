#include "misc/minimap_shape.hpp"

#include "ol/gfx.hpp"

using namespace ol;

namespace {

using Shape = MinimapShape;

/* A box as the game keeps it. */
struct PartBox {
    float width;
    float height;
    float x;
    float y;

    friend bool operator==(const PartBox &a, const PartBox &b) = default;
};

/* Where the icons stay, on the picture of the map. */
struct Edges {
    float left;
    float bottom;
    float right;
    float top;

    friend bool operator==(const Edges &a, const Edges &b) = default;
};

/* How icons are kept inside. */
enum class Outline : uint8_t { Box = 1, Circle = 2 };

/* The map is drawn on a picture of this size, which is then stretched over the part with its margins. */
constexpr float pictureWidth = 994.0F;
constexpr float pictureHeight = 624.0F;

constexpr float normalCorners = 41.6F;
constexpr float squareCorners = 2.0F;
constexpr float normalPlayer = 0.7F;
constexpr float normalIcons = 1.0F;
constexpr float unknownIcons = 0.0F;

/* How far the map leans back, in degrees. The game cannot work with 0. Icons at the edge stay on a circle on the map,
 * which is only one on the screen as long as the map is flat. */
constexpr float normalTilt = 65.0F;
constexpr float flatTilt = 0.001F;

/* A flat map shows less of what is ahead, so it is seen from higher up. */
constexpr float flatScale = 0.18F;

constexpr float normalView = 46.25F; /* degrees */

/* What the game has of the minimap: the parts of its HUD, not the objects in the movie that show them. */
struct Parts {
    uintptr_t mask;
    uintptr_t map;
    uintptr_t part;
    uintptr_t inner;
    uintptr_t drawing;
};

/* How the game draws the map. */
struct Look {
    PartBox inner;
    Edges edges;
    float corners;
    Outline outline;
    float icons;
};

/* For the circle, whose map is moved and stretched as a whole. */
struct Frame {
    float x;
    float y;
    float scaleX;
    float scaleY;
};

uintptr_t parentOf(uintptr_t part) {
    return memory::readPointer(part + menu::values::hudPartParent.get());
}

PartBox boxOf(uintptr_t part) {
    return memory::read<PartBox>(part + menu::values::hudPartBox.get());
}

template <typename T> void change(uintptr_t place, const T &value) {
    if (!(memory::read<T>(place) == value)) {
        memory::write<T>(place, value);
    }
}

float share(float part, float whole) {
    const float value = part / whole;
    if (value < 0.0F) {
        return 0.0F;
    }
    return value > 1.0F ? 1.0F : value;
}

/* The same as the game works out when the size of the minimap changes. */
Look normalLook(const PartBox &box, const PartBox &whole) {
    const float left = share(box.x, whole.width) * pictureWidth;
    const float top = share(box.y, whole.height) * pictureHeight;
    return {
        .inner = box,
        .edges =
            {
                .left = left,
                .bottom = top + (share(box.height, whole.height) * pictureHeight),
                .right = left + (share(box.width, whole.width) * pictureWidth),
                .top = top,
            },
        .corners = normalCorners,
        .outline = Outline::Box,
        .icons = normalIcons,
    };
}

/* As high as the map. The picture is stretched, so what is round on it is narrower on the part. */
Look circleLook(const PartBox &box, const PartBox &whole) {
    constexpr float middleX = pictureWidth * 0.5F;
    constexpr float middleY = pictureHeight * 0.5F;
    const float size = box.height * pictureHeight / whole.height;
    const float radius = size * 0.5F;
    const float width = size * whole.width / pictureWidth;
    return {
        .inner = {.width = width, .height = box.height, .x = box.x + ((box.width - width) * 0.5F), .y = box.y},
        .edges =
            {
                .left = middleX - radius,
                .bottom = middleY + radius,
                .right = middleX + radius,
                .top = middleY - radius,
            },
        .corners = radius,
        .outline = Outline::Circle,
        .icons = normalIcons,
    };
}

struct Point {
    float x;
    float y;
};

/* Makes it round again, and larger, on the same corner of the screen. `box` is the one of the whole minimap, and
 * `origin` the point that the frame grows from. */
Frame frameOf(const Look &look, const PartBox &box, const Point &origin) {
    constexpr float smallMap = 400.0F; /* the large one is 464 high */
    const float diameter = box.height < smallMap ? 480.0F : 580.0F;
    const float scaleX = diameter / look.inner.width;
    const float scaleY = diameter / look.inner.height;
    const float bottom = box.y + box.height - origin.y;
    return {
        .x = box.x - origin.x - (scaleX * (look.inner.x - origin.x)),
        .y = bottom - (scaleY * bottom),
        .scaleX = scaleX,
        .scaleY = scaleY,
    };
}

/* Where the object that holds the map has its own 0, 0. The movie tells places in twentieths. */
Point originOf(const gfx::Object &map, const PartBox &box) {
    constexpr float twentieths = 20.0F;
    return {
        .x = box.x - (twentieths * static_cast<float>(map.number("x"))),
        .y = box.y - (twentieths * static_cast<float>(map.number("y"))),
    };
}

class Minimap {
  public:
    void render(Shape shape);
    void close();
    void forget();

  private:
    static constexpr uint32_t mapPlace = 3; /* in what holds it */
    static constexpr uint32_t maskPlace = 1;

    static uint32_t countOf(const gfx::Object &object) { return static_cast<uint32_t>(object.number("numChildren")); }
    static uintptr_t partOf(const gfx::Object &object);
    static Parts findDrawing(const Parts &parts);
    [[nodiscard]] Parts findParts() const;

    void search();
    bool open(uint32_t place);

    bool putInFrame();
    void takeOutOfFrame();
    void apply(const Parts &parts, const Look &look);
    void centerPlayer(const Parts &parts, bool isCentered);
    void changeIcons(const Parts &parts, float size);
    void drawMask(Shape shape, const PartBox &box, const Look &look);

    gfx::Object root_;
    gfx::Object holder_;
    gfx::Object map_;
    gfx::Shape mask_;
    gfx::Object frame_; /* ours, around the map while it is a circle */

    bool isOpen_ = false;
    bool hasFrame_ = false;
    bool isFramed_ = false;
    uint32_t renders_ = 0; /* without finding it */

    float player_ = normalPlayer;
    float icons_ = normalIcons; /* the size they were given last */
    Shape drawn_ = Shape::Normal;
    float drawnHeight_ = 0.0F;
    uint32_t sinceDrawn_ = 0;
};

/* The game names the objects in the movie after the address of their part. */
uintptr_t Minimap::partOf(const gfx::Object &object) {
    constexpr int32_t fewestDigits = 9;
    char name[17];
    int32_t digits = 0;
    uintptr_t address = 0;
    object.readText("name", name);
    for (; name[digits] != '\0'; digits++) {
        const char digit = name[digits];
        if (digit >= '0' && digit <= '9') {
            address = (address * 16) + static_cast<uintptr_t>(digit - '0');
        } else if (digit >= 'a' && digit <= 'f') {
            address = (address * 16) + static_cast<uintptr_t>(digit - 'a' + 10);
        } else {
            return 0;
        }
    }
    return digits >= fewestDigits ? address : 0;
}

template <typename Check> uintptr_t findChild(uintptr_t part, const Check &check) {
    constexpr uint32_t most = 24;
    const uintptr_t place = part + menu::values::hudPartChildren.get();
    const auto count = memory::read<uint32_t>(place);
    const uintptr_t children = memory::readPointer(place + sizeof count);
    for (uint32_t i = 0; children != 0 && i < count && i < most; i++) {
        const uintptr_t child = memory::readPointer(children + (i * sizeof(uintptr_t)));
        if (child != 0 && check(child)) {
            return child;
        }
    }
    return 0;
}

/* Adds the rest to the map and its mask. All 0 when something is not as expected. */
Parts Minimap::findDrawing(const Parts &parts) {
    Parts found = parts;
    const auto isMap = [](uintptr_t part) {
        return memory::read<uintptr_t>(part) == menu::addresses::mapPartClass.get();
    };
    findChild(parts.map, [&](uintptr_t child) {
        found.part = findChild(child, isMap);
        return found.part != 0;
    });
    if (found.part == 0) {
        return {};
    }
    found.inner = memory::readPointer(found.part + menu::values::mapPartInner.get());
    found.drawing = memory::readPointer(found.part + menu::values::mapPartDrawing.get());
    if (found.inner == 0 || parentOf(found.inner) != found.part || found.drawing == 0 ||
        memory::read<uintptr_t>(found.drawing) != menu::addresses::mapDrawingClass.get()) {
        return {};
    }
    return found;
}

Parts Minimap::findParts() const {
    const Parts parts = {.mask = partOf(mask_), .map = partOf(map_)};
    if (parts.mask == 0 || parts.map == 0 || parentOf(parts.mask) != parts.map || parentOf(parts.map) == 0) {
        return {};
    }
    return findDrawing(parts);
}

bool Minimap::open(uint32_t place) {
    constexpr uint32_t holderChildren = 4;
    constexpr uint32_t fewestMapChildren = 8;
    if (!holder_.openChild(root_, place) || countOf(holder_) != holderChildren || !map_.openChild(holder_, mapPlace)) {
        return false;
    }
    /* A frame that is still there from before the menu was started again. */
    if (countOf(map_) == 1) {
        map_.release();
        if (!frame_.openChild(holder_, mapPlace) || !map_.openChild(frame_, 0)) {
            return false;
        }
        hasFrame_ = true;
        isFramed_ = true;
        icons_ = unknownIcons;
    }
    return countOf(map_) >= fewestMapChildren && mask_.openShape(map_, maskPlace) && findParts().part != 0;
}

void Minimap::close() {
    holder_.release();
    map_.release();
    mask_.releaseShape();
    frame_.release();
    isOpen_ = false;
    hasFrame_ = false;
    isFramed_ = false;
}

/* The game may still be building its HUD, so it is tried again. */
void Minimap::search() {
    constexpr uint32_t interval = 30;
    constexpr uint32_t mostPlaces = 16;
    if (renders_++ % interval != 0) {
        return;
    }
    if (root_.openRoot()) {
        const uint32_t places = countOf(root_);
        for (uint32_t i = 0; i < places && i < mostPlaces && !isOpen_; i++) {
            close();
            isOpen_ = open(i);
        }
    }
    if (!isOpen_) {
        close();
    }
    root_.release();
    renders_ = isOpen_ ? 0 : renders_;
}

void Minimap::forget() {
    root_.forget();
    holder_.forget();
    map_.forget();
    mask_.forgetShape();
    frame_.forget();
    isOpen_ = false;
    hasFrame_ = false;
    isFramed_ = false;
    renders_ = 0;
    drawn_ = Shape::Normal;
}

bool Minimap::putInFrame() {
    if (isFramed_) {
        return true;
    }
    hasFrame_ = hasFrame_ || frame_.create("flash.display.Sprite");
    if (!hasFrame_ || !holder_.addChild(frame_)) {
        return false;
    }
    isFramed_ = frame_.addChild(map_);
    if (!isFramed_) {
        holder_.call("removeChild", frame_);
    }
    return isFramed_;
}

void Minimap::takeOutOfFrame() {
    if (isFramed_ && holder_.call("addChildAt", map_, mapPlace)) {
        holder_.call("removeChild", frame_);
        isFramed_ = false;
    }
}

void Minimap::centerPlayer(const Parts &parts, bool isCentered) {
    constexpr float middle = 0.5F;
    const uintptr_t place = parts.drawing + menu::values::mapPlayer.get();
    const auto now = memory::read<float>(place);
    if (isCentered && now != middle) {
        player_ = now;
        memory::write<float>(place, middle);
    } else if (!isCentered && now == middle) {
        memory::write<float>(place, player_);
    }
}

/* The game may use another size for a while. */
void Minimap::changeIcons(const Parts &parts, float size) {
    const uintptr_t place = parts.part + menu::values::mapPartIcons.get();
    const auto now = memory::read<float>(place);
    if (now == normalIcons || now == icons_ || icons_ == unknownIcons) {
        change(place, size);
        icons_ = size;
    }
}

/* The game takes the size of the circle at the far end of what its camera sees, 30 km away, to tell which icons are
 * inside. The camera moves away by itself to show the same with a narrower view. With this one, measured on the
 * console, the map is just before that end, where the size is right. A little less and the map disappears. */
float narrowView(float closeness) {
    constexpr float viewAtOne = 0.48F;
    return closeness > 0.0F ? viewAtOne / closeness : viewAtOne;
}

/* The scale is left to the zoom of the map menu when the map is not flat. */
void makeFlat(bool isFlat) {
    constexpr uintptr_t kindPlace = 0x118;
    constexpr uint32_t mapKind = 0x85C4987B;
    const uintptr_t record = memory::readPointer(menu::addresses::mapSettings.get());
    if (record == 0 || memory::read<uint32_t>(record + kindPlace) != mapKind) {
        return;
    }
    const uintptr_t tilt = record + menu::values::mapTilt.get();
    if (isFlat) {
        change(tilt, flatTilt);
        change(record + menu::values::mapScale.get(), flatScale * minimapScales[minimapZoom]);
    } else if (memory::read<float>(tilt) == flatTilt) {
        memory::write<float>(tilt, normalTilt);
    }
}

void Minimap::apply(const Parts &parts, const Look &look) {
    const bool isRound = look.outline == Outline::Circle;
    change(parts.inner + menu::values::hudPartBox.get(), look.inner);
    change(parts.drawing + menu::values::mapEdges.get(), look.edges);
    change(parts.drawing + menu::values::mapCorners.get(), look.corners);
    change(parts.drawing + menu::values::mapOutline.get(), look.outline);
    changeIcons(parts, look.icons);
    centerPlayer(parts, isRound);
    makeFlat(isRound);
    const auto closeness = memory::read<float>(parts.part + menu::values::mapPartCloseness.get());
    change(parts.part + menu::values::mapPartView.get(), isRound ? narrowView(closeness) : normalView);
}

/* The map only shows where the mask is drawn, whatever its color. */
void Minimap::drawMask(Shape shape, const PartBox &box, const Look &look) {
    constexpr uint32_t white = 0xFFFFFF;
    constexpr float normalRadius = 32.0F;
    const Box whole = {.width = box.width, .height = box.height};
    mask_.clear();
    if (shape == Shape::Circle) {
        mask_.drawEllipse({.x = look.inner.x - box.x, .width = look.inner.width, .height = look.inner.height}, white);
    } else {
        mask_.drawRound(whole, shape == Shape::Normal ? normalRadius : 0.0F, white);
    }
    drawn_ = shape;
    drawnHeight_ = box.height;
    sinceDrawn_ = 0;
}

void Minimap::render(Shape shape) {
    constexpr uint32_t patience = 60;
    if (!isOpen_) {
        search();
        return;
    }
    const Parts parts = findParts();
    const PartBox box = boxOf(parts.mask);
    const PartBox whole = boxOf(parts.part);
    if (parts.part == 0 || box.height <= 0.0F || whole.width <= box.width || whole.height <= box.height) {
        if (++renders_ > patience) {
            close();
            renders_ = 0;
        }
        return;
    }
    renders_ = 0;

    const auto corners = memory::read<float>(parts.drawing + menu::values::mapCorners.get());
    if (shape == Shape::Normal && corners == normalCorners && !isFramed_) {
        return;
    }
    Look look = normalLook(box, whole);
    if (shape == Shape::Circle) {
        if (!putInFrame()) {
            return;
        }
        look = circleLook(box, whole);
        const Frame frame = frameOf(look, box, originOf(map_, boxOf(parts.map)));
        frame_.set("x", frame.x);
        frame_.set("y", frame.y);
        frame_.set("scaleX", frame.scaleX);
        frame_.set("scaleY", frame.scaleY);
        look.icons = 2.0F / (frame.scaleX + frame.scaleY);
    } else {
        takeOutOfFrame();
        look.corners = shape == Shape::Square ? squareCorners : normalCorners;
    }
    apply(parts, look);
    /* The game draws its own again now and then, without a sign that could be seen from here. */
    constexpr uint32_t rendersBetween = 30;
    if (shape != drawn_ || box.height != drawnHeight_ || ++sinceDrawn_ >= rendersBetween) {
        drawMask(shape, box, look);
    }
}

Minimap minimap;

constexpr Setting settings[] = {
    {"minimap_shape", minimapShape, minimapShapeNames, 0},
};

} // namespace

const Feature minimapShapeFeature = {
    .settings = settings,
    .render =
        [] {
            if (minimapShapeItem.isAvailable()) {
                minimap.render(static_cast<Shape>(minimapShape));
            }
        },
    .hudGone = [] { minimap.forget(); },
    .leaveHud = [] { minimap.close(); },
};
