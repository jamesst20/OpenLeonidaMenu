#include "core/wheel_view.hpp"

#include "core/html.hpp"
#include "core/images.hpp"
#include "core/nav.hpp"
#include "core/play.hpp"
#include "core/translation.hpp"
#include "core/view.hpp"
#include "core/widget.hpp"
#include "ol/angle.hpp"
#include "ol/gfx.hpp"
#include "ol/log.hpp"
#include "ol/theme.hpp"

namespace ol {

namespace {

/* Sizes in stage units, at the normal size of the menu. */
constexpr float outerRadius = 660.0F;
constexpr float innerRadius = 300.0F;
constexpr float discRadius = 276.0F;
constexpr float textRadius = (outerRadius + innerRadius) * 0.5F;
constexpr float middleX = stageWidth * 0.5F;
constexpr float middleY = 1040.0F;

float scaled(float size) {
    return size * static_cast<float>(config.theme.scale) / static_cast<float>(layout::scale.initial);
}

int32_t sized(float size) {
    return static_cast<int32_t>(scaled(size));
}

bool isSwitchedOn(const Item &item) {
    return item.isSwitch() && item.isAvailable() && item.switchState() == SwitchState::On;
}

/* One of the equal parts of the ring. */
class Slice {
  public:
    Slice(int32_t index, int32_t size)
        : half_(pi / static_cast<float>(size)), angle_(static_cast<float>(index * 2) * half_), isRing_(size == 1) {}

    [[nodiscard]] Box middle() const {
        return {.x = middleX + (sin(angle_) * scaled(textRadius)), .y = middleY - (cos(angle_) * scaled(textRadius))};
    }

    [[nodiscard]] gfx::RingPart part(float inner) const {
        constexpr float gap = 9.0F;
        return {
            .x = middleX,
            .y = middleY,
            .inner = scaled(inner),
            .outer = scaled(outerRadius),
            .from = angle_ - half_,
            .to = angle_ + half_,
            .gap = isRing_ ? 0.0F : scaled(gap),
        };
    }

    /* What the gradient of the chosen one runs over. */
    [[nodiscard]] Box extent() const {
        const float all = scaled(outerRadius);
        const float thickness = scaled(outerRadius - innerRadius);
        return isRing_ ? Box{.x = middleX, .y = middleY}.grown(all) : middle().grown(thickness * 0.5F);
    }

    /* How wide its text can be, before scaling. A big slice at the top or the bottom has more room. */
    [[nodiscard]] float room() const {
        constexpr float usual = 300.0F;
        constexpr float most = 780.0F;
        const float side = sin(angle_);
        const float across = isRing_ ? most : (textRadius * 2.0F * sin(half_)) - 60.0F;
        return side * side < 0.01F ? clamp(across, usual, most) : usual;
    }

  private:
    float half_; /* of its angle */
    float angle_;
    bool isRing_;
};

/* Lines below each other, around a point. They become smaller when they do not fit. */
void placeLines(const gfx::Text &text, float x, float y, float room, List<TextSpan> lines) {
    constexpr float boxHeight = 300.0F; /* more than there is, so that nothing is cut off before it is measured */
    const auto place = [&] {
        char html[htmlCapacity * 2];
        TextWriter out(html);
        for (const TextSpan &line : lines) {
            writeHtmlLine(out, Align::Center, {&line, 1});
        }
        text.place(html, {.x = x - room, .y = y, .width = room * 2.0F, .height = scaled(boxHeight)});
    };
    place();
    if (const float width = text.textWidth(); width > room) {
        for (TextSpan &line : lines) {
            line.size = static_cast<int32_t>(static_cast<float>(line.size) * room / width);
        }
        place();
    }
    text.set("y", y - (text.textHeight() * 0.5F));
}

/* A label on one or two lines. */
class SplitLabel {
  public:
    SplitLabel(const RowText &label, float room) {
        constexpr float letterWidth = 29.0F; /* at most */
        const auto longestLine = static_cast<int32_t>(room / letterWidth);
        ShownWriter(second_).append(label);
        TextWriter(first_).append(second_);
        const int32_t width = widthOf(first_);
        size_t split = 0;
        int32_t before = 0;
        for (size_t i = 0; first_[i] != '\0' && width > longestLine; i += letterSize(&first_[i])) {
            if (i > 0 && canBreakAt(first_, i) &&
                (split == 0 || distance(before, width) < distance(splitWidth_, width))) {
                split = i;
                splitWidth_ = before;
            }
            before += widthOf(&first_[i], 1);
        }
        if (split > 0) {
            first_[split] = '\0';
            TextWriter(second_).append(&second_[split + (second_[split] == ' ' ? 1 : 0)]);
        } else {
            second_[0] = '\0';
        }
    }

    [[nodiscard]] const char *first() const { return first_; }
    [[nodiscard]] const char *second() const { return second_[0] != '\0' ? second_ : nullptr; }

  private:
    /* In letters of the usual width. */
    static int32_t widthOf(const char *text, int32_t most = INT32_MAX) {
        int32_t width = 0;
        for (int32_t i = 0; i < most && *text != '\0'; i++) {
            width += isWideLetter(text) ? 2 : 1;
            text += letterSize(text);
        }
        return width;
    }

    /* From the middle, doubled. */
    static int32_t distance(int32_t index, int32_t length) {
        const int32_t offset = (index * 2) - length;
        return offset < 0 ? -offset : offset;
    }

    char first_[96];
    char second_[96];
    int32_t splitWidth_ = 0;
};

struct SliceObjects {
    gfx::Image icon;
    gfx::Text text;

    bool create(const gfx::Object &wheel) {
        if (!icon.create(wheel) || !text.create(wheel)) {
            return false;
        }
        text.set("multiline", true);
        return true;
    }

    void hide() const {
        icon.hide();
        text.setVisible(false);
    }

    void release() {
        icon.release();
        text.release();
    }
};

/* The game destroys them together with the movie. */
class WheelObjects {
  public:
    /* Makes them when the wheel is shown for the first time. */
    bool prepare() {
        constexpr int32_t mostTries = 3;
        if (!isReady_ && tries_ < mostTries) {
            const int32_t tries = tries_ + 1;
            isReady_ = build();
            if (!isReady_) {
                log("[ol] gfx quick wheel failed");
                forget();
            }
            tries_ = tries;
        }
        return isReady_;
    }

    void forget() { __builtin_memset(static_cast<void *>(this), 0, sizeof *this); }

    void leave() {
        if (isReady_) {
            root_.removeChild(wheel_);
            release();
        }
        forget();
    }

    void hide() const {
        if (isReady_) {
            wheel_.setVisible(false);
        }
    }

    void update();
    void showChanged(const Item &item);

  private:
    bool build() {
        if (!root_.openRoot() || !wheel_.create("flash.display.Sprite") || !root_.addChild(wheel_) ||
            !sheet_.create(wheel_) || !iconTint_.create(sheet_) || !gradient_.create()) {
            return false;
        }
        for (SliceObjects &slice : slices_) {
            if (!slice.create(wheel_)) {
                return false;
            }
        }
        if (!title_.create(wheel_) || !note_.create(wheel_) || !page_.create(wheel_)) {
            return false;
        }
        note_.set("multiline", true);
        return true;
    }

    void release() {
        for (SliceObjects &slice : slices_) {
            slice.release();
        }
        page_.release();
        note_.release();
        title_.release();
        iconTint_.release();
        gradient_.release();
        sheet_.releaseShape();
        wheel_.release();
        root_.release();
    }

    void drawPart(const Slice &slice, const gfx::RingPart &part, const Fill &fill) const;
    void drawSlice(const Slice &slice, const Item &item, bool isChosen) const;
    void updateSlice(SliceObjects &objects, const Slice &slice, const Item &item, bool isChosen);
    void updatePage() const;

    gfx::Object root_;
    gfx::Object wheel_;
    gfx::Shape sheet_; /* behind the texts and icons */
    gfx::Gradient gradient_;
    gfx::Tint iconTint_; /* of one after the other */
    SliceObjects slices_[mostSlices];
    gfx::Text title_;
    gfx::Text note_;
    gfx::Text page_;
    WheelLook look_ = {}; /* of this render */
    bool isReady_ = false;
    int32_t tries_ = 0;
};

void WheelObjects::drawPart(const Slice &slice, const gfx::RingPart &part, const Fill &fill) const {
    const double alpha = static_cast<double>(fill.opacity) * 0.01;
    if (fill.isPlain()) {
        sheet_.drawRingPart(part, fill.from, alpha);
        return;
    }
    gradient_.setColors({.left = fill.from, .right = fill.to}, alpha);
    gradient_.place(slice.extent(), fill.direction == Direction::Down ? pi * 0.5F : 0.0F);
    sheet_.drawRingPart(part, gradient_);
}

void WheelObjects::drawSlice(const Slice &slice, const Item &item, bool isChosen) const {
    constexpr float edge = 14.0F;
    const gfx::RingPart part = slice.part(innerRadius);
    drawPart(slice, part, look_.slice.background);
    if (isChosen) {
        drawPart(slice, part, look_.selectedSlice.background);
    }
    if (isSwitchedOn(item)) {
        sheet_.drawRingPart(slice.part(outerRadius - edge), look_.switchedOn, 1.0);
    }
}

void WheelObjects::updateSlice(SliceObjects &objects, const Slice &slice, const Item &item, bool isChosen) {
    const SliceLook &colors = isChosen ? look_.selectedSlice : look_.slice;
    const Icon icon = item.currentIcon();
    const Box middle = slice.middle();
    const bool hasIcon = config.theme.showsIcons && icon.texture != 0;
    const SplitLabel label(item.labelText(), slice.room());
    const uint32_t color = item.isAvailable() ? colors.text : colors.disabled;
    const auto [font, textSize] = look_.style;
    const auto whole = static_cast<float>(textSize);
    TextSpan lines[3];
    int32_t size = 0;
    const char *const texts[] = {label.first(), label.second()};
    for (const char *text : texts) {
        if (text) {
            lines[size++] = {.text = text, .size = sized(whole), .color = color, .font = font};
        }
    }
    if (item.isSwitch() && item.isAvailable()) {
        lines[size++] = {
            .text = shownText(nameOf(item.switchState())),
            .size = sized(whole * 0.73F),
            .color = isSwitchedOn(item) ? colors.state : colors.disabled,
            .font = font,
        };
    }
    const float half = scaled(hasIcon ? 37.0F : 0.0F); /* of what the icon takes */
    placeLines(objects.text, middle.x, middle.y + half, scaled(slice.room()), {lines, size});
    if (!hasIcon) {
        objects.icon.hide();
        return;
    }
    const float side = scaled(66.0F);
    const float bottom = middle.y + half - (objects.text.textHeight() * 0.5F);
    objects.icon.show(iconUrl(icon.texture).text(), icon.texture);
    objects.icon.poll();
    objects.icon.place({.x = middle.x - (side * 0.5F), .y = bottom - side, .width = side, .height = side});
    iconTint_.moveTo(objects.icon.object());
    if (icon.color != 0) {
        iconTint_.set(icon.color);
    } else {
        iconTint_.set(colors.icon, isChosen ? colors.background.from : 0);
    }
}

/* Which page it is, small at the bottom of the disc. */
void WheelObjects::updatePage() const {
    const int32_t page = wheelView.page.load();
    if (page == 0) {
        page_.setVisible(false);
        return;
    }
    char text[64];
    TextSpan line = {
        .text = ShownWriter(text).write("L1 / R1: page {1}", page).text(),
        .size = sized(static_cast<float>(look_.middle.style.size) * 0.83F),
        .color = look_.page,
        .font = look_.middle.style.font,
    };
    placeLines(page_, middleX, middleY + scaled(176.0F), scaled(400.0F), {&line, 1});
}

/* All of it on every render, or the engine does not show it. */
void WheelObjects::update() {
    look_ = lookOf(config.theme).wheel;
    const int32_t size = wheelView.size.load();
    const int32_t chosen = wheelView.chosen.load();
    sheet_.clear();
    sheet_.drawRound({.width = stageWidth, .height = stageHeight}, 0.0F, 0, dimAlpha);
    for (int32_t i = 0; i < mostSlices; i++) {
        const Item *const item = i < size ? wheelView.slices[i].load() : nullptr;
        if (item) {
            const Slice slice(i, size);
            drawSlice(slice, *item, i == chosen);
            updateSlice(slices_[i], slice, *item, i == chosen);
        } else {
            slices_[i].hide();
        }
    }
    const Box middle = {.x = middleX, .y = middleY};
    const Box disc = middle.grown(scaled(discRadius));
    drawFill(sheet_, gradient_, disc, disc.width * 0.5F, look_.middle.background);

    char notes[2][128];
    ShownWriter first(notes[0]);
    ShownWriter second(notes[1]);
    const Item *const item = chosen >= 0 && chosen < size ? wheelView.slices[chosen].load() : nullptr;
    writeWheelNotes(first, second, wheelView.mode.load(), item);
    char name[96];
    TextSpan title = {
        .text = ShownWriter(name).append(item ? item->labelText() : RowText("Quick wheel")).text(),
        .size = sized(static_cast<float>(look_.titleStyle.size)),
        .color = look_.title,
        .font = look_.titleStyle.font,
    };
    TextSpan below[2];
    for (int32_t i = 0; i < count(below); i++) {
        below[i] = {
            .text = notes[i],
            .size = sized(static_cast<float>(look_.middle.style.size)),
            .color = look_.middle.text,
            .font = look_.middle.style.font,
        };
    }
    const bool hasSecond = second.length() > 0;
    placeLines(title_, middleX, middleY - scaled(26.0F), scaled(490.0F), {&title, 1});
    placeLines(note_, middleX, middleY + scaled(hasSecond ? 62.0F : 40.0F), scaled(480.0F), {below, hasSecond ? 2 : 1});
    updatePage();
    wheel_.setVisible(true);
}

/* Under the middle, where it does not hide what the player looks at. */
void WheelObjects::showChanged(const Item &item) {
    constexpr float y = 1560.0F;
    constexpr float halfHeight = 44.0F;
    constexpr float padding = 40.0F;
    look_ = lookOf(config.theme).wheel;
    char text[144];
    ShownWriter out(text);
    writeLabelAndValue(item, out);
    TextSpan line = {
        .text = text,
        .size = sized(static_cast<float>(look_.titleStyle.size) * 0.82F),
        .color = look_.title,
        .font = look_.titleStyle.font,
    };
    placeLines(title_, middleX, y, scaled(900.0F), {&line, 1});
    const float width = title_.textWidth() + scaled(2.0F * padding);
    const float height = scaled(2.0F * halfHeight);
    const Box box = {.x = middleX - (width * 0.5F), .y = y - (height * 0.5F), .width = width, .height = height};
    sheet_.clear();
    drawFill(sheet_, gradient_, box, height * 0.5F, look_.middle.background);
    note_.setVisible(false);
    page_.setVisible(false);
    for (const SliceObjects &slice : slices_) {
        slice.hide();
    }
    wheel_.setVisible(true);
}

/* Render-thread state. */
WheelObjects objects;

} // namespace

constinit WheelView wheelView = {};

void renderWheel() {
    const Item *const changed = wheelView.changed.load();
    if (isGamePaused() || (wheelView.mode.load() == WheelMode::Closed && !changed) || !objects.prepare()) {
        objects.hide();
    } else if (wheelView.mode.load() != WheelMode::Closed) {
        objects.update();
    } else {
        objects.showChanged(*changed);
    }
}

void forgetWheelObjects() {
    objects.forget();
}

void takeWheelOutOfHud() {
    objects.leave();
}

} // namespace ol
