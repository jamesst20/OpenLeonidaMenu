#include "ol/gfx.hpp"

#include "ol/angle.hpp"
#include "ol/log.hpp"
#include "ol/native.hpp"
#include "ol/offsets.hpp"
#include "ol/text.hpp"

namespace ol::gfx {

namespace {

/* These report success as any non-zero byte. They must not be declared bool: the compiler would
 * then assume 0 or 1 and may test for exactly 1. */
using Invoke = uint8_t(void *context, Value *result, const char *name, const Value *args, uint32_t count,
                       uint64_t extra);
using SetMember = uint8_t(void *context, uint64_t object, const char *name, Value *value, uint32_t, uint32_t);
using GetVariable = uint8_t(void *context, Value *out, const char *name, uint32_t, uint32_t, uint32_t);
using GetMember = uint8_t(void *context, uint64_t object, const char *name, Value *out, uint32_t, uint32_t);
using InvokeMember = uint8_t(void *context, uint64_t object, Value *result, const char *name, Value *args,
                             uint32_t count);
using Release = void(Value *value, uint64_t data);

struct Engine {
    void *context;
    Invoke *invoke;
    SetMember *setMember;
    GetVariable *getVariable;
    GetMember *getMember;
    InvokeMember *invokeMember;
    Release *release;
};

Engine engine;

} // namespace

void init() {
    engine = {
        .context = nullptr,
        .invoke = addresses::gfxInvoke.function<Invoke>(),
        .setMember = addresses::gfxSetMember.function<SetMember>(),
        .getVariable = addresses::gfxGetMember.function<GetVariable>(),
        .getMember = addresses::gfxGetMemberObj.function<GetMember>(),
        .invokeMember = addresses::gfxInvokeMember.function<InvokeMember>(),
        .release = addresses::gfxRelease.function<Release>(),
    };
}

void setMovie(void *context) {
    engine.context = context;
}

/* --- Values ---------------------------------------------------------------------------------- */

void Value::release() {
    const bool isLinked = links[0] != UINT64_MAX;
    if (isCounted() && isLinked) {
        engine.release(this, data);
    }
    *this = Value();
}

/* --- Objects --------------------------------------------------------------------------------- */

bool Object::openRoot() {
    return engine.getVariable(engine.context, &value_, "root", 0, 0, 0) != 0;
}

bool Object::construct(const char *className, const Value *args, uint32_t count) {
    value_ = Value();
    return engine.invoke(engine.context, &value_, className, args, count, 0) != 0;
}

bool Object::openMember(const Object &owner, const char *name) {
    value_ = Value();
    return engine.getMember(engine.context, owner.value_.data, name, &value_, 0, 0) != 0;
}

bool Object::openChild(const Object &parent, uint32_t index) {
    value_ = Value();
    Value place(index);
    return parent.invoke("getChildAt", &place, 1, &value_) && value_.isCounted();
}

void Object::setValue(const char *name, Value value) const {
    engine.setMember(engine.context, value_.data, name, &value, 0, 0);
}

double Object::number(const char *name) const {
    Value value;
    double number = 0.0;
    if (engine.getMember(engine.context, value_.data, name, &value, 0, 0)) {
        switch (value.type) {
        case Value::Type::Int:
            number = static_cast<int32_t>(value.data);
            break;
        case Value::Type::UInt:
            number = static_cast<uint32_t>(value.data);
            break;
        case Value::Type::Number:
            number = __builtin_bit_cast(double, value.data);
            break;
        default:
            break;
        }
    }
    value.release();
    return number;
}

bool Object::invoke(const char *name, Value *args, uint32_t count, Value *result) const {
    return engine.invokeMember(engine.context, value_.data, result, name, args, count) != 0;
}

void Object::copyText(const char *name, char *out, size_t size) const {
    TextWriter text(out, size);
    Value value;
    if (engine.getMember(engine.context, value_.data, name, &value, 0, 0) != 0) {
        const auto type = static_cast<uint32_t>(value.type);
        if (type == static_cast<uint32_t>(Value::Type::String)) {
            text.append(reinterpret_cast<const char *>(value.data));
        } else if (type == (static_cast<uint32_t>(Value::Type::String) | Value::counted) && value.data != 0) {
            text.append(*reinterpret_cast<const char *const *>(value.data));
        }
    }
    value.release();
}

/* --- Colors ---------------------------------------------------------------------------------- */

bool Gradient::createPair(Object &out, double first, double second) {
    return out.create("Array") && out.call("push", first, second);
}

bool Gradient::create() {
    return createPair(colors_, 0.0, 0.0) && createPair(alphas_, 1.0, 1.0) && createPair(ratios_, 0.0, 255.0) &&
           matrix_.create("flash.geom.Matrix");
}

void Gradient::setColors(const GradientColors &colors, double alpha) const {
    colors_.call("splice", 0.0, 2.0, colors.left, colors.right); /* replaces both elements */
    alphas_.call("splice", 0.0, 2.0, alpha, alpha);
}

void Gradient::setFade(uint32_t color, double left, double right) const {
    colors_.call("splice", 0.0, 2.0, color, color);
    alphas_.call("splice", 0.0, 2.0, left, right);
}

void Gradient::place(const Box &box, float turn) const {
    matrix_.call("createGradientBox", box.width, box.height, turn, box.x, box.y);
}

void Gradient::release() {
    colors_.release();
    alphas_.release();
    ratios_.release();
    matrix_.release();
}

bool Tint::create(const Object &object) {
    return transform_.create("flash.geom.ColorTransform") && owner_.openMember(object, "transform");
}

void Tint::set(double red, double green, double blue) const {
    transform_.set("redMultiplier", red);
    transform_.set("greenMultiplier", green);
    transform_.set("blueMultiplier", blue);
    owner_.set("colorTransform", transform_);
}

void Tint::set(uint32_t white, uint32_t black) const {
    constexpr double most = 255.0;
    const auto part = [](uint32_t color, uint32_t shift) { return static_cast<double>((color >> shift) & 0xFFU); };
    const auto factor = [&](uint32_t shift) { return (part(white, shift) - part(black, shift)) / most; };
    transform_.set("redOffset", part(black, 16));
    transform_.set("greenOffset", part(black, 8));
    transform_.set("blueOffset", part(black, 0));
    set(factor(16), factor(8), factor(0));
}

void Tint::moveTo(const Object &object) {
    owner_.release();
    owner_.openMember(object, "transform");
}

void Tint::release() {
    transform_.release();
    owner_.release();
}

/* --- Shapes ---------------------------------------------------------------------------------- */

bool Shape::create(const Object &parent) {
    if (!Object::create("flash.display.Shape") || !parent.addChild(*this) || !graphics_.openMember(*this, "graphics")) {
        log("[ol] gfx shape failed");
        return false;
    }
    return true;
}

bool Shape::openShape(const Object &parent, uint32_t index) {
    return openChild(parent, index) && graphics_.openMember(*this, "graphics");
}

void Shape::releaseShape() {
    graphics_.release();
    release();
}

void Shape::forgetShape() {
    graphics_.forget();
    forget();
}

void Shape::finishRound(const Box &box, float radius) const {
    graphics_.call("drawRoundRect", box.x, box.y, box.width, box.height, radius * 2.0F, radius * 2.0F);
    graphics_.call("endFill");
}

void Shape::drawRound(const Box &box, float radius, uint32_t color, double alpha) const {
    graphics_.call("beginFill", color, alpha);
    finishRound(box, radius);
}

void Shape::drawEllipse(const Box &box, uint32_t color, double alpha) const {
    graphics_.call("beginFill", color, alpha);
    graphics_.call("drawEllipse", box.x, box.y, box.width, box.height);
    graphics_.call("endFill");
}

void Shape::beginGradient(const Gradient &gradient) const {
    graphics_.call("beginGradientFill", "linear", gradient.colors_, gradient.alphas_, gradient.ratios_,
                   gradient.matrix_);
}

void Shape::drawRound(const Box &box, float radius, const Gradient &gradient) const {
    beginGradient(gradient);
    finishRound(box, radius);
}

/* Along the outside and back along the inside, in straight lines that are too short to be seen. */
void Shape::finishRingPart(const RingPart &part) const {
    constexpr float longestLine = 5.0F * degree;
    const auto lines = static_cast<int32_t>((part.to - part.from) / longestLine) + 1;
    for (int32_t i = 0; i < 2 * (lines + 1); i++) {
        const bool isOutside = i <= lines;
        const float radius = isOutside ? part.outer : part.inner;
        const float cut = radius > 0.0F ? part.gap * 0.5F / radius : 0.0F;
        const float share = static_cast<float>(isOutside ? i : (2 * lines) + 1 - i) / static_cast<float>(lines);
        const float angle = part.from + cut + ((part.to - part.from - (2.0F * cut)) * share);
        graphics_.call(i == 0 ? "moveTo" : "lineTo", part.x + (sin(angle) * radius), part.y - (cos(angle) * radius));
    }
    graphics_.call("endFill");
}

void Shape::drawRingPart(const RingPart &part, uint32_t color, double alpha) const {
    graphics_.call("beginFill", color, alpha);
    finishRingPart(part);
}

void Shape::drawRingPart(const RingPart &part, const Gradient &gradient) const {
    beginGradient(gradient);
    finishRingPart(part);
}

void Shape::drawArrow(float x, float y, float width, float height, float thickness, uint32_t color,
                      double alpha) const {
    const float left = x - width;
    const float half = height * 0.5F;
    graphics_.call("beginFill", color, alpha);
    graphics_.call("moveTo", left, y - half);
    graphics_.call("lineTo", left + thickness, y - half);
    graphics_.call("lineTo", x, y);
    graphics_.call("lineTo", left + thickness, y + half);
    graphics_.call("lineTo", left, y + half);
    graphics_.call("lineTo", x - thickness, y);
    graphics_.call("endFill");
}

/* Two bars at 45 degrees that meet at the bottom, the right one twice as long. */
void Shape::drawCheck(const Box &box, float thickness, uint32_t color, double alpha) const {
    constexpr float diagonal = 0.70710678F;
    const float side = thickness * diagonal;
    const float reach = box.width - side; /* of both bars, from left to right */
    const float shorter = reach / 3.0F;
    const float longer = reach - shorter;
    const float x = box.x + shorter + (side * 0.5F);
    const float y = box.y + (box.height * 0.5F) + (longer * 0.5F) + (side * 0.5F);
    graphics_.call("beginFill", color, alpha);
    graphics_.call("moveTo", x, y);
    graphics_.call("lineTo", x + longer, y - longer);
    graphics_.call("lineTo", x + longer - side, y - longer - side);
    graphics_.call("lineTo", x, y - (2.0F * side));
    graphics_.call("lineTo", x - shorter + side, y - shorter - side);
    graphics_.call("lineTo", x - shorter, y - shorter);
    graphics_.call("endFill");
}

bool MaskedLayer::create(const Object &parent) {
    if (!Object::create("flash.display.Sprite") || !parent.addChild(*this) || !mask_.create(parent)) {
        return false;
    }
    set("mask", static_cast<const Object &>(mask_));
    return true;
}

void MaskedLayer::releaseLayer() {
    mask_.releaseShape();
    release();
}

/* --- Text ------------------------------------------------------------------------------------ */

bool TextShadow::create() {
    /* distance, angle, color, alpha, blur x, blur y, strength, quality, inner, knockout, hide */
    return filters_.create("Array") &&
           shadow_.create("flash.filters.DropShadowFilter", 3.0, 45.0, 0.0, 0.75, 7.0, 7.0, 1.2, 2.0, 0.0, 0.0, 0.0) &&
           filters_.call("push", shadow_);
}

void TextShadow::release() {
    filters_.release();
    shadow_.release();
}

bool Text::create(const Object &parent) {
    if (!Object::create("flash.text.TextField")) {
        return false;
    }
    set("embedFonts", true);
    set("wordWrap", false);
    set("multiline", false);
    set("selectable", false);
    set("mouseEnabled", false);
    setVisible(false);
    return parent.addChild(*this);
}

bool Text::create(const Object &parent, const TextShadow &shadow) {
    if (!create(parent)) {
        return false;
    }
    set("filters", shadow.filters_);
    return true;
}

void Text::place(const char *html, const Box &box, bool visible) const {
    set("x", box.x);
    set("y", box.y);
    set("width", box.width);
    set("height", box.height);
    set("htmlText", html);
    setVisible(visible);
}

/* --- Images ---------------------------------------------------------------------------------- */

namespace {

constexpr uint32_t retryRenders = 15; /* between requests */
constexpr uint32_t mostRenders = 40 * retryRenders;

} // namespace

bool Image::create(const Object &parent) {
    if (!loader_.create("flash.display.Loader")) {
        return false;
    }
    hide();
    return parent.addChild(loader_) && request_.create("flash.net.URLRequest");
}

void Image::show(const char *url, uint32_t key) {
    if (requested_ && key_ == key) {
        return;
    }
    if (requested_) {
        hide();
        loader_.call("unload");
    }
    request_.set("url", url);
    requested_ = true;
    key_ = key;
    loaded_ = false;
    renders_ = 0;
}

void Image::poll() {
    if (!requested_ || loaded_ || renders_ >= mostRenders) {
        return;
    }
    if (renders_ > 0 && loader_.number("width") > 0.0) {
        loaded_ = true;
        return;
    }
    if (renders_ % retryRenders == 0) {
        loader_.call("load", request_);
    }
    if (++renders_ == mostRenders) {
        log("[ol] gfx image did not load");
    }
}

/* An empty Loader must not be resized: the width is stored as a scale of the content, so sizing a zero-width one
 * corrupts the transform of the whole menu. A box without a size would leave a scale of 0, with which the next image
 * never gets a size. */
void Image::place(const Box &box) const {
    if (!loaded_) {
        return;
    }
    if (box.width <= 0.0F || box.height <= 0.0F) {
        hide();
        return;
    }
    loader_.set("x", box.x);
    loader_.set("y", box.y);
    loader_.set("width", box.width);
    loader_.set("height", box.height);
    loader_.setVisible(true);
}

void Image::release() {
    if (requested_) {
        loader_.call("unload");
    }
    loader_.release();
    request_.release();
    requested_ = false;
    loaded_ = false;
}

/* The class that the game uses in its own help texts. It begins with the name of a company, which is spelled in
 * character codes to keep it out of the sources. */
constexpr const char *buttonIconClass = "\x72\x6f\x63\x6b\x73\x74\x61\x72"
                                        ".input_icons.InputIconV2";

bool ButtonIcon::show(const Object &parent, ButtonPicture picture, const Box &box) {
    constexpr float pictureSize = 64.0F;
    if (state_ == State::New) {
        const bool isMade = icon_.create(buttonIconClass) && parent.addChild(icon_);
        state_ = isMade ? State::Made : State::Failed;
    }
    if (state_ == State::Failed) {
        return false;
    }
    if (picture_ != picture) {
        constexpr uint32_t controller = 0;
        constexpr uint32_t blinks = 0;
        constexpr bool enabled = true;
        picture_ = picture;
        icon_.call("initializePress", static_cast<uint32_t>(picture), controller, enabled, blinks, false);
    }
    icon_.set("x", box.x + ((box.width - box.height) * 0.5F));
    icon_.set("y", box.y);
    icon_.set("scaleX", box.height / pictureSize);
    icon_.set("scaleY", box.height / pictureSize);
    icon_.setVisible(true);
    return true;
}

void ButtonIcon::hide() const {
    if (state_ == State::Made) {
        icon_.setVisible(false);
    }
}

void ButtonIcon::release() {
    icon_.release();
    picture_ = ButtonPicture::None;
    state_ = State::New;
}

} // namespace ol::gfx
