#pragma once

#include "ol/box.hpp"
#include "ol/theme.hpp"
#include "ol/types.hpp"

/* The game's GFx (Scaleform) value API, and the objects the menu builds with it. Everything here
 * runs on the render thread, so a menu uses it from the `render` hook of a feature. See base/docs/RENDERING.md. */

namespace ol::gfx {

/* A value as the engine keeps it. */
struct Value {
    enum class Type : uint32_t { Undefined = 0, Bool = 2, Int = 3, UInt = 4, Number = 5, String = 6 };

    /* Set in the type of what the engine counts the uses of, such as an object. */
    static constexpr uint32_t counted = 0x40;

    uint64_t links[3] = {UINT64_MAX, UINT64_MAX, 0};
    Type type = Type::Undefined;
    uint32_t flags = 0;
    uint64_t data = 0;
    uint64_t extra = 0;

    Value() = default;
    explicit Value(bool value) : type(Type::Bool), data(value ? 1U : 0U) {}
    explicit Value(double value) : type(Type::Number), data(__builtin_bit_cast(uint64_t, value)) {}
    explicit Value(float value) : Value(static_cast<double>(value)) {}
    explicit Value(uint32_t value) : Value(static_cast<double>(value)) {}
    explicit Value(const char *text) : type(Type::String), data(reinterpret_cast<uintptr_t>(text)) {}

    [[nodiscard]] bool isCounted() const { return (static_cast<uint32_t>(type) & counted) != 0 && data != 0; }

    /* Gives it back to the engine. */
    void release();
};

static_assert(sizeof(Value) == 0x30, "values must match the engine");

/* Looks up the engine's functions. */
void init();

/* The movie that everything below works in. nullptr for none. */
void setMovie(void *context);

/*
 * An object in the movie.
 *
 * The engine links the objects it returns into a list by the address they are written to, so an
 * Object must stay where it is for as long as the movie lives: in the UI state, never in a local
 * variable. That is also why it cannot be copied. When the movie is gone, so is the object.
 *
 * An object that is opened again while the movie lives has to be released first.
 */
class Object {
  public:
    Object() = default;
    Object(const Object &) = delete;
    Object &operator=(const Object &) = delete;

    /* The movie's own root. */
    bool openRoot();

    /* Makes an object of a class: create("Array") */
    template <typename... Args> bool create(const char *className, const Args &...args) {
        const Value values[] = {asValue(args)..., Value()};
        return construct(className, values, sizeof...(args));
    }

    /* The object another one has under this name. */
    bool openMember(const Object &owner, const char *name);

    /* What another one shows, counted from the back. */
    bool openChild(const Object &parent, uint32_t index);

    void release() { value_.release(); }

    /* For when the movie is gone. */
    void forget() { value_ = Value(); }

    template <typename T> void set(const char *name, const T &value) const { setValue(name, asValue(value)); }

    /* 0 when it is not a number. */
    [[nodiscard]] double number(const char *name) const;

    /* Empty when it is not a text, and cut when it is too long. */
    template <size_t N> void readText(const char *name, char (&out)[N]) const { copyText(name, out, N); }

    template <typename... Args> bool call(const char *name, const Args &...args) const {
        Value values[] = {asValue(args)..., Value()};
        return invoke(name, values, sizeof...(args));
    }

    [[nodiscard]] bool addChild(const Object &child) const { return call("addChild", child); }
    void removeChild(const Object &child) const { call("removeChild", child); }
    void setVisible(bool visible) const { set("visible", visible); }

  private:
    template <typename T> static Value asValue(const T &value) { return Value(value); }
    static Value asValue(const Object &object) { return object.value_; }

    bool construct(const char *className, const Value *args, uint32_t count);
    void setValue(const char *name, Value value) const;
    bool invoke(const char *name, Value *args, uint32_t count, Value *result = nullptr) const;
    void copyText(const char *name, char *out, size_t size) const;

    Value value_;
};

struct GradientColors {
    uint32_t left;
    uint32_t right;
};

/* From one color to another, across a box. */
class Gradient {
  public:
    bool create();
    void setColors(const GradientColors &colors, double alpha = 1.0) const;

    /* One color that becomes more or less transparent on the way. */
    void setFade(uint32_t color, double left, double right) const;

    /* Runs from left to right, turned clockwise by `turn` radians. */
    void place(const Box &box, float turn = 0.0F) const;

    void release();

  private:
    friend class Shape;

    static bool createPair(Object &out, double first, double second);

    Object colors_;
    Object alphas_;
    Object ratios_;
    Object matrix_;
};

/* A part of a ring around a point. Angles are in radians, clockwise from the top. */
struct RingPart {
    float x = 0.0F;
    float y = 0.0F;
    float inner = 0.0F; /* the radius */
    float outer = 0.0F;
    float from = 0.0F;
    float to = 0.0F;
    float gap = 0.0F; /* as wide everywhere, half of it at each end */
};

class Shape : public Object {
  public:
    bool create(const Object &parent);

    /* The same as for any object, for a shape of the game. */
    bool openShape(const Object &parent, uint32_t index);
    void releaseShape();
    void forgetShape();

    void clear() const { graphics_.call("clear"); }

    void drawRound(const Box &box, float radius, uint32_t color, double alpha = 1.0) const;
    void drawEllipse(const Box &box, uint32_t color, double alpha = 1.0) const;

    /* The gradient runs over the box it was placed at. */
    void drawRound(const Box &box, float radius, const Gradient &gradient) const;

    void drawRingPart(const RingPart &part, uint32_t color, double alpha = 1.0) const;
    void drawRingPart(const RingPart &part, const Gradient &gradient) const;

    /* A ">" whose tip is at (x, y), or a "<" when the width and thickness are negative. */
    void drawArrow(float x, float y, float width, float height, float thickness, uint32_t color, double alpha) const;

    /* A check mark that fills a square box. */
    void drawCheck(const Box &box, float thickness, uint32_t color, double alpha) const;

  private:
    void beginGradient(const Gradient &gradient) const;
    void finishRound(const Box &box, float radius) const;
    void finishRingPart(const RingPart &part) const;

    Object graphics_;
};

/* A layer that only shows inside the shape drawn in its mask. */
class MaskedLayer : public Object {
  public:
    bool create(const Object &parent);

    [[nodiscard]] const Shape &mask() const { return mask_; }

    void releaseLayer();

  private:
    Shape mask_;
};

/* Changes the colors of everything in an object. */
class Tint {
  public:
    bool create(const Object &object);
    void set(double red, double green, double blue) const; /* to multiply with */

    /* The color for what is white and the one for what is black. All others get one between them. */
    void set(uint32_t white, uint32_t black = 0) const;

    /* From now on, it is for another object. The one before keeps its colors. */
    void moveTo(const Object &object);

    void release();

  private:
    Object transform_;
    Object owner_;
};

/* One soft drop shadow, for text fields only: on any other object the engine fills the bounds with black. */
class TextShadow {
  public:
    bool create();
    void release();

  private:
    friend class Text;

    Object filters_;
    Object shadow_;
};

class Text : public Object {
  public:
    bool create(const Object &parent);
    bool create(const Object &parent, const TextShadow &shadow);
    void place(const char *html, const Box &box, bool visible = true) const;

    /* Of the text itself, not of its box. */
    [[nodiscard]] float textWidth() const { return static_cast<float>(number("textWidth")); }
    [[nodiscard]] float textHeight() const { return static_cast<float>(number("textHeight")); }
};

/* An image shown through a flash.display.Loader, which fills in asynchronously. */
class Image {
  public:
    bool create(const Object &parent);

    /* Points it at a URL, unless it already shows the content identified by the key. */
    void show(const char *url, uint32_t key = 0);

    /* Requests the image until it has a size. Call once per render. */
    void poll();

    /* Does nothing before it is loaded. */
    void place(const Box &box) const;
    void hide() const { loader_.setVisible(false); }

    void release();

    [[nodiscard]] bool isLoaded() const { return loaded_; }
    [[nodiscard]] const Object &object() const { return loader_; }

  private:
    Object loader_;
    Object request_;
    uint32_t key_ = 0;
    uint32_t renders_ = 0;
    bool requested_ = false;
    bool loaded_ = false;
};

/* What the game draws for a button of the controller, by its own numbers. */
enum class ButtonPicture : uint8_t {
    None = 0,
    PadUp = 4,
    PadDown = 5,
    PadLeft = 6,
    PadRight = 7,
    PadLeftRight = 9,
    PadUpDown = 10,
    L3 = 16,
    R3 = 25,
    Cross = 30,
    Circle = 31,
    Square = 32,
    Triangle = 33,
    L1 = 34,
    L2 = 35,
    R1 = 36,
    R2 = 37,
};

/* The picture of a button. It is made when it is shown for the first time. */
class ButtonIcon {
  public:
    /* In the middle of the box. Returns false when the game has no such pictures. */
    bool show(const Object &parent, ButtonPicture picture, const Box &box);
    void hide() const;
    void release();

  private:
    enum class State : uint8_t { New, Made, Failed };

    Object icon_;
    ButtonPicture picture_ = ButtonPicture::None;
    State state_ = State::New;
};

/* Shows a drawing of a feature in front of the game's HUD, but behind the menu. Works in `render`; take it out again in
 * `leaveHud`. */
[[nodiscard]] bool addBehindMenu(const Object &child);
void removeBehindMenu(const Object &child);

} // namespace ol::gfx
