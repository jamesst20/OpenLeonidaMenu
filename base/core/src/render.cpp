#include "core/render.hpp"

#include "core/atomic.hpp"
#include "core/color_picker_view.hpp"
#include "core/explanation.hpp"
#include "core/hud.hpp"
#include "core/images.hpp"
#include "core/own_pictures.hpp"
#include "core/panel.hpp"
#include "core/play.hpp"
#include "core/translation.hpp"
#include "core/view.hpp"
#include "core/widget.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/gfx.hpp"
#include "ol/log.hpp"

namespace ol {

namespace {

constexpr uint32_t white = 0xFFFFFF;

/* Panel layout in stage units at a scale of 100%. */
constexpr float paddingLeft = 13.7F;
constexpr float paddingRight = 17.1F;
constexpr float labelAfterIcon = 72.5F;
constexpr float partIndent = 30.0F; /* of a row that belongs to the one above it */

/* Text for one text field. */
class Html {
  public:
    Html(Align align, const TextSpan &span) {
        TextWriter out(text_);
        writeHtmlLine(out, align, {&span, 1});
    }

    Html(const TextSpan &name, uint32_t slashColor, int32_t position, int32_t count) {
        TextWriter out(text_);
        writeHtmlChoice(out, name, slashColor, position, count);
    }

    [[nodiscard]] const char *text() const { return text_; }

  private:
    char text_[htmlCapacity];
};

TextSpan spanOf(const TextBarLook &look, const char *text, int32_t size) {
    return {.text = text, .size = size, .color = look.text, .font = look.style.font};
}

/* A line of text goes in the middle of a box. */
Box textLine(const Box &box, int32_t size) {
    return box.moved(0.0F, (box.height - (static_cast<float>(size) * textLineHeight)) * 0.5F);
}

/* The place of a line with a smaller text, which stays in the middle. */
Box smallerLine(const Box &line, int32_t size, int32_t smaller) {
    return line.moved(0.0F, static_cast<float>(size - smaller) * textLineHeight * 0.5F);
}

int32_t fontSize(const Panel &panel, const TextStyle &style, float part = 1.0F) {
    return static_cast<int32_t>(panel.content * static_cast<float>(style.size) * part);
}

/* The objects of one row. */
/* The icons of the game are white with black lines. */
struct IconColors {
    uint32_t white = noColor;
    uint32_t black = 0;

    bool operator==(const IconColors &) const = default;
};

struct RowObjects {
    gfx::Text label;
    gfx::Text value;
    gfx::Image iconBack;
    gfx::Image icon;
    gfx::Tint iconTint;
    IconColors iconColors;

    bool createIcons(const gfx::Object &menu) {
        return iconBack.create(menu) && icon.create(menu) && iconTint.create(icon.object());
    }

    bool createTexts(const gfx::Object &menu) { return label.create(menu) && value.create(menu); }

    void hideIcon() const {
        icon.hide();
        iconBack.hide();
    }

    void hide() const {
        label.setVisible(false);
        value.setVisible(false);
        hideIcon();
    }

    void release() {
        label.release();
        value.release();
        iconBack.release();
        icon.release();
        iconTint.release();
    }

    void updateIcon(const RowPainter &painter, const Box &box, const Icon &look);
    void updateHeading(const RowPainter &painter, int32_t index, const ViewRow &row) const;
    void updateNote(const RowPainter &painter, int32_t index, int32_t line, const ViewRow &row) const;
    void update(const RowPainter &painter, int32_t index, const ViewRow &row);

  private:
    void updateValue(const RowPainter &painter, int32_t index, const ViewRow &row, float labelEnd) const;
    void showChoice(const Box &box, const TextSpan &name, uint32_t slashColor, const ViewRow &row, float space) const;
    void showNumber(const Box &box, const TextSpan &text) const;
};

void showIcon(gfx::Image &image, uint32_t texture, const Box &box) {
    if (texture == 0) {
        image.hide();
        return;
    }
    image.show(iconUrl(texture).text(), texture);
    image.poll();
    image.place(box);
}

/* An icon keeps the color that its item gives it. On the bar of the selected row, others look as if they were cut out
 * of one color: black lines would not show in a dark one. */
void RowObjects::updateIcon(const RowPainter &painter, const Box &box, const Icon &look) {
    const Panel &panel = painter.panel();
    const float size = panel.content * 42.75F;
    const Box place = {
        .x = box.x + (panel.scale * 36.7F) - (size * 0.5F),
        .y = box.y + ((box.height - size) * 0.5F),
        .width = size,
        .height = size,
    };
    showIcon(iconBack, look.back, place);
    showIcon(icon, look.texture, place);
    IconColors colors = {.white = look.color};
    if (look.color == 0) {
        colors = {
            .white = painter.colors().icon,
            .black = painter.isSelected() ? painter.look().selection.background.from : 0,
        };
    }
    if (iconColors != colors) {
        iconColors = colors;
        iconTint.set(colors.white, colors.black);
    }
}

void RowObjects::updateHeading(const RowPainter &painter, int32_t index, const ViewRow &row) const {
    const Panel &panel = painter.panel();
    const HeadingLook &look = painter.look().heading;
    const int32_t size = fontSize(panel, look.style);
    const Html html(Align::Center, {.text = row.label, .size = size, .color = look.text, .font = look.style.font});
    label.place(html.text(), textLine(panel.row(index), size));
    value.setVisible(false);
    hideIcon();
    painter.drawHeadingLines(index, label.textWidth());
}

/* The notes of a row are one text below it: their lines are closer together than rows are, which leaves a gap before
 * the next row. A long line gets smaller. */
void RowObjects::updateNote(const RowPainter &painter, int32_t index, int32_t line, const ViewRow &row) const {
    constexpr float usualSize = 0.8F; /* of that of a row */
    constexpr float firstLineUp = 0.15F;
    constexpr float nextLineUp = 0.28F;
    const Panel &panel = painter.panel();
    const TextStyle &style = painter.look().rows.style;
    const int32_t size = fontSize(panel, style, usualSize);
    TextSpan text = {.text = row.label, .size = size, .color = painter.colors().value, .font = style.font};
    const Box rowBox = painter.rowBox(index);
    const float up = rowBox.height * (firstLineUp + (nextLineUp * static_cast<float>(line)));
    Box box = textLine(rowBox.moved(0.0F, -up), size);
    const float indent = panel.scale * (row.isIndented ? labelAfterIcon : paddingLeft);
    box.x += indent;
    box.width -= indent + (panel.scale * paddingRight);
    label.place(Html(Align::Left, text).text(), box);
    if (const float width = label.textWidth(); width > box.width) {
        text.size = static_cast<int32_t>(static_cast<float>(size) * box.width / width);
        label.place(Html(Align::Left, text).text(), smallerLine(box, size, text.size));
    }
    value.setVisible(false);
    hideIcon();
}

/* Shows a name with its position, if it has one, or only one of them when both would cover the label. A long name gets
 * smaller. */
void RowObjects::showChoice(const Box &box, const TextSpan &name, uint32_t slashColor, const ViewRow &row,
                            float space) const {
    const float gap = static_cast<float>(name.size) * 0.4F;
    const auto fits = [&] { return value.textWidth() + gap < space; };
    if (row.choices > 0) {
        value.place(Html(name, slashColor, row.position, row.choices).text(), box);
        if (fits()) {
            return;
        }
    }
    value.place(Html(Align::Right, name).text(), box, name.text[0] != '\0');
    if (fits()) {
        return;
    }
    constexpr float smaller[] = {0.85F, 0.7F, 0.55F};
    for (const float part : smaller) {
        TextSpan small = name;
        small.size = static_cast<int32_t>(static_cast<float>(name.size) * part);
        value.place(Html(Align::Right, small).text(), smallerLine(box, name.size, small.size));
        if (fits()) {
            return;
        }
    }
    if (row.choices == 0) {
        value.setVisible(false);
        return;
    }
    const TextSpan none = {.text = "", .size = name.size, .color = name.color};
    value.place(Html(none, slashColor, row.position, row.choices).text(), box);
    value.setVisible(fits());
}

/* Beside a slider. A long text gets smaller. */
void RowObjects::showNumber(const Box &box, const TextSpan &text) const {
    constexpr float sizes[] = {1.0F, 0.85F, 0.7F, 0.55F};
    for (const float part : sizes) {
        TextSpan span = text;
        span.size = static_cast<int32_t>(static_cast<float>(text.size) * part);
        value.place(Html(Align::Center, span).text(), smallerLine(box, text.size, span.size));
        if (value.textWidth() <= box.width * 0.85F) { /* with some space on both sides */
            return;
        }
    }
}

/* How far from the right edge a dot or the sample of a color ends, which leaves room for the control. */
constexpr float endBeside(Control control) {
    switch (control) {
    case Control::Submenu:
        return 48.0F;
    case Control::Switch:
        return 78.0F;
    case Control::Slider:
        return 95.0F; /* between the slider and its number */
    case Control::Choice:
        return 125.2F; /* between the name and the arrows */
    case Control::None:
        break;
    }
    return paddingRight;
}

constexpr float widestLabel = 0.6F; /* of a row, when a value stands beside it */

/* The value and the control. `labelEnd` is where the label ends. */
void RowObjects::updateValue(const RowPainter &painter, int32_t index, const ViewRow &row, float labelEnd) const {
    const Panel &panel = painter.panel();
    const RowLook &colors = painter.colors();
    const TextStyle &style = painter.look().rows.style;
    const int32_t size = fontSize(panel, style);
    const TextSpan text = {
        .text = row.value,
        .size = size,
        .color = row.disabled ? colors.disabled : colors.value,
        .font = style.font,
    };
    Box box = textLine(painter.rowBox(index), size);
    const float right = box.right();
    box.width -= panel.scale * paddingRight;
    const float end = endBeside(row.control);
    const float dot = row.hasDot ? painter.drawDot(index, end) : 0.0F;
    const float sample = row.sample != noColor ? RowPainter::sampleWidth + RowPainter::gapBeside : 0.0F;
    const float extra = dot > 0.0F && sample > 0.0F ? dot : 0.0F; /* sliders and choices leave room for one of them */
    if (row.sample != noColor) {
        painter.drawSample(index, end + dot, row.sample);
    }
    switch (row.control) {
    case Control::Submenu:
        painter.drawSubmenuArrow(index);
        if (row.value[0] != '\0') {
            box.width = right - box.x - (panel.scale * (end + dot + sample));
            showChoice(box, text, colors.counter, row, box.right() - labelEnd);
            return;
        }
        break;
    case Control::Switch:
        painter.drawSwitch(index, row.on, row.fill);
        box.width = right - box.x - (panel.scale * (end + dot + sample));
        break;
    case Control::Slider:
        painter.drawSlider(index, labelEnd, RowPainter::sliderEnd + extra, row.fill);
        box.width = 2.0F * panel.scale * RowPainter::sliderTextMiddle;
        box.x = right - box.width;
        showNumber(box, text);
        return;
    case Control::Choice:
        painter.drawChoiceArrows(index);
        box.width = right - box.x - (panel.scale * (RowPainter::choiceTextEnd + extra));
        showChoice(box, text, colors.counter, row, box.right() - labelEnd);
        return;
    case Control::None:
        box.width -= panel.scale * (dot + sample);
        break;
    }
    value.place(Html(Align::Right, text).text(), box, row.value[0] != '\0');
}

void RowObjects::update(const RowPainter &painter, int32_t index, const ViewRow &row) {
    const Panel &panel = painter.panel();
    const TextStyle &style = painter.look().rows.style;
    const Box box = painter.rowBox(index);
    const int32_t size = fontSize(panel, style);
    const float before = row.isPart ? partIndent : 0.0F;
    const float indent = panel.scale * (before + (row.isIndented ? labelAfterIcon : paddingLeft));
    updateIcon(painter, box.moved(panel.scale * before, 0.0F), row.icon);

    Box text = textLine(box, size);
    text.x += indent;
    text.width -= indent + (panel.scale * paddingRight);
    const TextSpan name = {
        .text = row.label,
        .size = size,
        .color = row.disabled ? painter.colors().disabled : painter.colors().text,
        .font = style.font,
    };
    label.place(Html(Align::Left, name).text(), text);
    const float room = box.width * widestLabel;
    if (row.value[0] != '\0' && label.textWidth() > room) {
        TextSpan small = name;
        small.size = static_cast<int32_t>(static_cast<float>(size) * room / label.textWidth());
        label.place(Html(Align::Left, small).text(), smallerLine(text, size, small.size));
    }
    const float labelEnd = text.x + label.textWidth();
    const float end = row.changed ? painter.drawChangedDot(index, labelEnd) : labelEnd;
    painter.drawMark(index, end, row);
    updateValue(painter, index, row, end);
}

/* The three texts of a title bar. */
struct TitleTexts {
    gfx::Text left;
    gfx::Text middle;
    gfx::Text right;

    bool create(const gfx::Object &menu) { return left.create(menu) && middle.create(menu) && right.create(menu); }

    void hide() const {
        left.setVisible(false);
        middle.setVisible(false);
        right.setVisible(false);
    }

    void release() {
        left.release();
        middle.release();
        right.release();
    }

    void place(const Panel &panel, const TextBarLook &look, const char *leftText, const char *middleText,
               const char *rightText) const;

    /* Where the player is: the title, behind that of the page before it when there is room. */
    void placePath(const Panel &panel, const View &view) const;
};

void TitleTexts::place(const Panel &panel, const TextBarLook &look, const char *leftText, const char *middleText,
                       const char *rightText) const {
    const int32_t size = fontSize(panel, look.style);
    const Box line = textLine(panel.titleBar, size);
    Box leftBox = line;
    leftBox.x += panel.scale * paddingLeft;
    leftBox.width *= 0.4F;
    Box rightBox = line;
    rightBox.x += line.width * 0.6F;
    rightBox.width = (line.width * 0.4F) - (panel.scale * paddingRight);
    const auto html = [&](Align align, const char *text) { return Html(align, spanOf(look, text, size)); };
    left.place(html(Align::Left, leftText).text(), leftBox);
    middle.place(html(Align::Center, middleText).text(), line, middleText[0] != '\0');
    right.place(html(Align::Right, rightText).text(), rightBox);
}

void TitleTexts::placePath(const Panel &panel, const View &view) const {
    constexpr float gap = 20.0F;
    constexpr float sizes[] = {1.0F, 0.85F, 0.7F, 0.6F};
    const TextBarLook &look = view.look.title.bar;
    const int32_t whole = fontSize(panel, look.style);
    Box box = textLine(panel.titleBar, whole);
    box.x += panel.scale * paddingLeft;
    box.width -= panel.scale * (paddingLeft + paddingRight);
    TextSpan counter = spanOf(look, view.position, whole);
    counter.color = view.look.title.counter;
    right.place(Html(Align::Right, counter).text(), box);
    middle.setVisible(false);
    const float room = box.width - right.textWidth() - (panel.scale * gap);

    if (view.before[0] != '\0') {
        TextSpan spans[] = {
            spanOf(look, view.before, whole),
            spanOf(look, "  \u203A  ", whole),
            spanOf(look, view.title, whole),
        };
        spans[0].color = view.look.title.previousPage;
        spans[1].color = spans[0].color;
        char html[htmlCapacity];
        TextWriter out(html);
        writeHtmlLine(out, Align::Left, spans);
        if (!out.isFull()) {
            left.place(html, box);
            if (left.textWidth() <= room) {
                return;
            }
        }
    }
    for (const float part : sizes) {
        const int32_t size = fontSize(panel, look.style, part);
        Box title = textLine(panel.titleBar, size);
        title.x = box.x;
        title.width = box.width;
        left.place(Html(Align::Left, spanOf(look, view.title, size)).text(), title);
        if (left.textWidth() <= room) {
            return;
        }
    }
}

/* What is cut to the shape of a panel. */
struct PanelArt {
    gfx::MaskedLayer layer;
    gfx::Shape bars; /* behind the title and the selected row */
    gfx::Image header;
    bool isReady = false;

    bool create(const gfx::Object &menu) { return layer.create(menu) && bars.create(layer) && header.create(layer); }

    /* Returns whether the panel can be shown. That only waits for the picture the first time: after that, another theme
     * may change it while the panel is on the screen. */
    bool load(uint32_t picture) {
        header.show(headerUrl(picture).text(), picture);
        header.poll();
        isReady = isReady || header.isLoaded();
        return isReady;
    }

    void release() {
        isReady = false;
        header.release();
        bars.releaseShape();
        layer.releaseLayer();
    }
};

/* What one button does. */
struct HintObjects {
    gfx::ButtonIcon icon;
    gfx::Text text;
    float width = 0.0F; /* of the text */
};

struct CardBarTexts {
    gfx::Text name;
    gfx::Text value;
};

/* The picture keeps its shape above a narrower panel, which cuts off what is too wide. */
void showHeader(const gfx::Image &image, const Box &box, const HeaderLook &look, bool isShown) {
    if (!isShown) {
        image.hide();
        return;
    }
    const float width = box.height * static_cast<float>(layout::width.initial) / static_cast<float>(look.height);
    const float extra = width > box.width ? width - box.width : 0.0F;
    const float before = static_cast<float>(look.align) * 0.5F; /* the part of it that is cut off at the left */
    image.place({.x = box.x - (extra * before), .y = box.y, .width = box.width + extra, .height = box.height});
}

/* A message starts bright, but never so much that a bright text cannot be read. */
TextBarLook messageLook(const View &view) {
    TextBarLook look = view.message == NoticeKind::Problem ? view.look.problem : view.look.message;
    const float brightest = isBright(look.text) ? 0.35F : 0.7F;
    look.background.from = mixColors(look.background.from, white, view.flash * brightest);
    look.background.to = mixColors(look.background.to, white, view.flash * brightest);
    return look;
}

/* Everything the menu has in the movie. The game destroys it together with the movie. */
class MenuObjects {
  public:
    /* Builds the objects, unless they are there. The game may still be setting up its HUD, in which case building
     * works a moment later. */
    bool prepare();

    /* The objects are gone with their movie, so they are forgotten rather than released. */
    void forget() { __builtin_memset(static_cast<void *>(this), 0, sizeof *this); }

    /* With what the features draw. */
    [[nodiscard]] const gfx::Object &behindMenu() const { return behindMenu_; }

    /* For when the movie stays. */
    void leave();

    /* Loads what is not there yet. Returns whether the menu can be shown. */
    bool loadImages(const View &view);

    void updateOverlay(const Overlay &overlay);

    /* What the player is told while the menu is closed. */
    void updateMessage(const char *text, const View &view);
    void updateMenu(const View &view);
    void hideMenu() const { menu_.setVisible(false); }

  private:
    void release();

    bool build();
    bool buildBackground();
    bool buildFront();
    bool buildCard();

    void clearPanels() const;
    void drawPanel(const Panel &panel, const PanelArt &art, const MenuLook &look) const;

    /* Behind a text that stands outside of the panel. */
    void drawStrip(const gfx::Shape &shape, const Box &box, const Panel &panel, const Fill &fill) const;
    void updateCategories(const Panel &page, const View &view);
    void updateHints(const Panel &panel, const View &view);
    float placeHints(const Box &line, const View &view, float size);
    void updateCategoryButtons(const Panel &panel, const TextBarLook &look);
    void drawBars(const gfx::Shape &shape, const Panel &panel, const Look &look, List<const ViewRow> rows,
                  float place) const;
    void placePage(const Panel &panel, const Movement &movement) const;
    void updateBrightness(int32_t percent);
    void updateCard(const Panel &panel, const View &view);
    void updateCardPicture(const Box &place, uint64_t name);
    void updateCardBars(const Card &card, const Panel &panel, const View &view) const;
    void updateExplanation(const Panel &panel, const View &view);

    gfx::Object root_;
    gfx::Object menu_;
    gfx::Shape backShape_;
    gfx::MaskedLayer blurLayer_; /* the blurred scene, cut to the panel */
    gfx::Image blur_;
    gfx::Tint blurTint_;
    int32_t brightness_ = 0; /* of the blurred scene, in percent */
    gfx::Shape sheet_;       /* over the blurred scene */
    PanelArt art_;
    PanelArt categoriesArt_;
    gfx::Object page_; /* the rows, which slide in */
    gfx::Shape marks_; /* the controls on them; see widget.hpp */
    gfx::Shape categoryMarks_;
    gfx::Gradient gradient_;
    gfx::TextShadow textShadow_; /* for texts without anything behind them */
    TitleTexts title_;
    TitleTexts categoriesTitle_;
    HintObjects hints_[Hints::most];
    ExplanationText explanation_;
    gfx::ButtonIcon categoryButtons_[2]; /* L1 and R1 */
    RowObjects rows_[mostRows];
    RowObjects categories_[mostRows];
    gfx::MaskedLayer cardLayer_; /* the bars around the preview picture */
    gfx::Shape cardSheet_;       /* behind the texts, and behind a picture with holes */
    gfx::Image cardPicture_;     /* one of the player; those of the game are drawn over the menu */
    gfx::Text cardTexts_[2];     /* title and caption */
    CardBarTexts cardBars_[PictureFacts::mostBars];
    ColorPickerObjects colorPicker_;
    gfx::Text overlay_[mostOverlayLines];
    gfx::Object behindMenu_;
    gfx::Object messageLayer_; /* with the two below */
    gfx::Shape messageSheet_;
    ExplanationText message_;
    int32_t overlayUsed_ = 0; /* how many lines have had a text; the others show nothing */
    bool ready_ = false;
    uint32_t failures_ = 0; /* how often building it failed */
    uint32_t retryAt_ = 0;  /* the frame */
};

bool MenuObjects::prepare() {
    constexpr uint32_t mostTries = 20;
    constexpr uint32_t retryFrames = 60;
    if (ready_) {
        return true;
    }
    const uint32_t failures = failures_;
    const bool tooEarly = failures > 0 && static_cast<int32_t>(frameNumber() - retryAt_) < 0;
    if (failures >= mostTries || tooEarly) {
        return false;
    }
    ready_ = build();
    if (ready_) {
        log("[ol] gfx ui ready");
        return true;
    }
    forget();
    failures_ = failures + 1;
    retryAt_ = frameNumber() + retryFrames;
    return false;
}

void MenuObjects::leave() {
    if (ready_) {
        root_.removeChild(menu_);
        root_.removeChild(messageLayer_);
        root_.removeChild(behindMenu_);
        for (const gfx::Text &line : overlay_) {
            root_.removeChild(line);
        }
        release();
    }
    forget();
}

void MenuObjects::release() {
    for (gfx::Text &line : overlay_) {
        line.release();
    }
    for (int32_t i = 0; i < mostRows; i++) {
        rows_[i].release();
        categories_[i].release();
    }
    for (HintObjects &hint : hints_) {
        hint.icon.release();
        hint.text.release();
    }
    for (gfx::ButtonIcon &button : categoryButtons_) {
        button.release();
    }
    for (gfx::Text &text : cardTexts_) {
        text.release();
    }
    for (CardBarTexts &bar : cardBars_) {
        bar.name.release();
        bar.value.release();
    }
    colorPicker_.release();
    cardPicture_.release();
    cardSheet_.releaseShape();
    cardLayer_.releaseLayer();
    explanation_.release();
    message_.release();
    messageSheet_.releaseShape();
    messageLayer_.release();
    behindMenu_.release();
    title_.release();
    categoriesTitle_.release();
    textShadow_.release();
    gradient_.release();
    marks_.releaseShape();
    categoryMarks_.releaseShape();
    page_.release();
    art_.release();
    categoriesArt_.release();
    sheet_.releaseShape();
    blurTint_.release();
    blur_.release();
    blurLayer_.releaseLayer();
    backShape_.releaseShape();
    menu_.release();
    root_.release();
}

/* What is added first is behind the rest, so the overlay is below the menu. */
bool MenuObjects::build() {
    if (!root_.openRoot() || !menu_.create("flash.display.Sprite") || !textShadow_.create()) {
        log("[ol] gfx root failed");
        return false;
    }
    if (!behindMenu_.create("flash.display.Sprite") || !root_.addChild(behindMenu_)) {
        log("[ol] gfx layer behind the menu failed");
        return false;
    }
    for (gfx::Text &line : overlay_) {
        if (!line.create(root_, textShadow_)) {
            log("[ol] gfx overlay text failed");
            return false;
        }
    }
    if (!messageLayer_.create("flash.display.Sprite") || !root_.addChild(messageLayer_) ||
        !messageSheet_.create(messageLayer_) || !message_.create(messageLayer_)) {
        log("[ol] gfx message failed");
        return false;
    }
    if (!root_.addChild(menu_) || !buildBackground()) {
        log("[ol] gfx background failed");
        return false;
    }
    if (!buildFront()) {
        log("[ol] gfx rows failed");
        return false;
    }
    if (!buildCard()) {
        log("[ol] gfx preview card failed");
        return false;
    }
    if (!colorPicker_.create(menu_)) {
        log("[ol] gfx color picker failed");
        return false;
    }
    hideMenu();
    return true;
}

bool MenuObjects::buildBackground() {
    if (!backShape_.create(menu_) || !blurLayer_.create(menu_) || !blur_.create(blurLayer_) ||
        !blurTint_.create(blurLayer_) || !sheet_.create(menu_)) {
        return false;
    }
    blurTint_.set(0.0, 0.0, 0.0);
    brightness_ = 0;
    blur_.show(urls::blur);

    return categoriesArt_.create(menu_) && art_.create(menu_);
}

/* The icons are behind the marks, and those behind the texts. */
bool buildRows(RowObjects (&rows)[mostRows], gfx::Shape &marks, const gfx::Object &parent) {
    for (RowObjects &row : rows) {
        if (!row.createIcons(parent)) {
            return false;
        }
    }
    if (!marks.create(parent)) {
        return false;
    }
    for (RowObjects &row : rows) {
        if (!row.createTexts(parent)) {
            return false;
        }
    }
    return true;
}

bool MenuObjects::buildFront() {
    if (!page_.create("flash.display.Sprite") || !menu_.addChild(page_) || !buildRows(rows_, marks_, page_) ||
        !buildRows(categories_, categoryMarks_, menu_)) {
        return false;
    }
    if (!gradient_.create() || !title_.create(menu_) || !categoriesTitle_.create(menu_)) {
        return false;
    }
    for (HintObjects &hint : hints_) {
        if (!hint.text.create(menu_)) {
            return false;
        }
    }
    return explanation_.create(menu_);
}

bool MenuObjects::buildCard() {
    if (!cardLayer_.create(menu_) || !cardSheet_.create(cardLayer_) || !cardPicture_.create(cardLayer_)) {
        return false;
    }
    for (CardBarTexts &bar : cardBars_) { /* in front of the sheet */
        if (!bar.name.create(menu_) || !bar.value.create(menu_)) {
            return false;
        }
    }
    return cardTexts_[0].create(menu_) && cardTexts_[1].create(menu_);
}

bool MenuObjects::loadImages(const View &view) {
    blur_.poll();
    if (view.isWindow) {
        return blur_.isLoaded(); /* the picture of the menu stays for when it comes back */
    }
    const bool hasCategories = view.theme.style == static_cast<int32_t>(MenuStyle::Categories);
    const bool hasPicture = (hasCategories ? categoriesArt_ : art_).load(view.header);
    return hasPicture && blur_.isLoaded();
}

void MenuObjects::clearPanels() const {
    backShape_.clear();
    blurLayer_.mask().clear();
    sheet_.clear();
    blur_.place({.x = 0.0F, .y = 0.0F, .width = stageWidth, .height = stageHeight});
}

/* A tinted sheet over the blurred scene, on its border. */
void MenuObjects::drawPanel(const Panel &panel, const PanelArt &art, const MenuLook &look) const {
    if (look.border.width > 0) {
        const float thickness = panel.scale * static_cast<float>(look.border.width);
        backShape_.drawRound(panel.frame.grown(thickness), panel.radius + thickness, look.border.color);
    }
    blurLayer_.mask().drawRound(panel.frame, panel.radius, white);
    art.layer.mask().clear();
    art.layer.mask().drawRound(panel.frame, panel.radius, white);
    drawFill(sheet_, gradient_, panel.frame, panel.radius, look.background);
}

void MenuObjects::drawStrip(const gfx::Shape &shape, const Box &box, const Panel &panel, const Fill &fill) const {
    drawFill(shape, gradient_, box, clamp(panel.radius, 0.0F, box.height * 0.5F), fill);
}

/* All hints in the middle of a line. Returns how wide they are together. */
float MenuObjects::placeHints(const Box &line, const View &view, float size) {
    const float iconSize = size * 1.5F;
    const float iconGap = size * 0.35F;
    const float hintGap = size * 1.1F;
    const auto whole = static_cast<int32_t>(size);
    const uint32_t color = view.look.buttonHints.text;
    const TextFont font = view.look.buttonHints.style.font;
    float width = -hintGap;
    for (int32_t i = 0; i < view.hints.count; i++) {
        width += iconSize + iconGap + hints_[i].width + hintGap;
    }
    float x = line.x + ((line.width - width) * 0.5F);
    for (int32_t i = 0; i < view.hints.count; i++) {
        HintObjects &hint = hints_[i];
        const auto &[picture, button, action] = view.hints.list[i];
        const Box icon = {
            .x = x,
            .y = line.y + ((line.height - iconSize) * 0.5F),
            .width = iconSize,
            .height = iconSize,
        };
        const bool hasIcon = hint.icon.show(menu_, picture, icon);
        const TextSpan spans[] = {
            {.text = hasIcon ? "" : button, .size = whole, .color = color, .font = font},
            {.text = hasIcon ? "" : "  ", .size = whole, .color = color, .font = font},
            {.text = action, .size = whole, .color = color, .font = font},
        };
        char html[htmlCapacity];
        TextWriter out(html);
        writeHtmlLine(out, Align::Left, spans);
        const float start = hasIcon ? iconSize + iconGap : 0.0F;
        const Box text = {.x = x + start, .y = line.y, .width = line.width, .height = line.height};
        hint.text.place(html, textLine(text, whole));
        hint.width = hint.text.textWidth();
        x += start + hint.width + hintGap;
    }
    return width;
}

/* The last line of the menu, or a strip as wide as its text at the bottom of the screen. */
void MenuObjects::updateHints(const Panel &panel, const View &view) {
    constexpr float padding = 20.0F;
    for (int32_t i = view.hints.count; i < Hints::most; i++) {
        hints_[i].icon.hide();
        hints_[i].text.setVisible(false);
    }
    if (view.hints.count == 0) {
        return;
    }
    /* The first time finds out how wide the texts are. */
    const float room = panel.hints.width - (2.0F * panel.scale * padding);
    const float size = panel.scale * static_cast<float>(view.look.buttonHints.style.size);
    placeHints(panel.hints, view, size);
    float width = placeHints(panel.hints, view, size);
    if (width > room) {
        placeHints(panel.hints, view, size * room / width);
        width = placeHints(panel.hints, view, size * room / width);
    }
    if (view.theme.hints == static_cast<int32_t>(HintPlace::ScreenBottom)) {
        Box strip = panel.hints;
        strip.width = width + (2.0F * panel.scale * padding);
        strip.x += (panel.hints.width - strip.width) * 0.5F;
        drawStrip(sheet_, strip, panel, view.look.buttonHints.background);
    }
}

/* The title bar of the categories, with the buttons that go through them at its ends. */
void MenuObjects::updateCategoryButtons(const Panel &panel, const TextBarLook &look) {
    const float size = panel.content * 46.0F;
    const float padding = panel.scale * paddingLeft;
    const Box &bar = panel.titleBar;
    const Box left = {
        .x = bar.x + padding,
        .y = bar.y + ((bar.height - size) * 0.5F),
        .width = size,
        .height = size,
    };
    const Box right = left.moved(bar.width - size - (2.0F * padding), 0.0F);
    const bool hasLeft = categoryButtons_[0].show(menu_, gfx::ButtonPicture::L1, left);
    const bool hasRight = categoryButtons_[1].show(menu_, gfx::ButtonPicture::R1, right);
    categoriesTitle_.place(panel, look, hasLeft ? "" : "L1", shownText("Categories"), hasRight ? "" : "R1");
}

/* The bar of the selected row lights up when the row was used. */
void drawAnswer(const gfx::Shape &shape, const Box &bar, const Panel &panel, const SelectionLook &look,
                const RowAnswer &answer) {
    if (answer.flash > 0.0F) {
        const float strength = answer.flash * static_cast<float>(look.flashStrength) * 0.01F;
        shape.drawRound(bar, panel.selectionRadius, look.flash, static_cast<double>(strength));
    }
}

/* What is behind the title, the selected row and the button hints. `place` is that of the selected row, or on the way
 * there. */
void MenuObjects::drawBars(const gfx::Shape &shape, const Panel &panel, const Look &look, List<const ViewRow> rows,
                           float place) const {
    const SelectionLook &selection = look.selection;
    shape.clear();
    drawFill(shape, gradient_, panel.titleBar, 0.0F, look.title.bar.background);
    for (int32_t i = 0; i < rows.size(); i++) {
        if (!rows[i].selected) {
            continue;
        }
        const Box bar = panel.selectionAt(place);
        drawFill(shape, gradient_, bar, panel.selectionRadius, selection.background);
        if (selection.edge.width > 0) {
            Box edge = bar.moved(0.0F, panel.selectionRadius); /* between the round corners */
            edge.width = panel.scale * static_cast<float>(selection.edge.width);
            edge.height -= 2.0F * panel.selectionRadius;
            shape.drawRound(edge, 0.0F, selection.edge.color);
        }
        drawAnswer(shape, panel.selectionAt(static_cast<float>(i)), panel, selection, rows[i].answer);
    }
}

/* Thin lines under the header and above the button hints, for a theme that wants them. */
void drawInnerLines(const gfx::Shape &shape, const Panel &panel, const Line &look, bool hasHeader, bool hasHints) {
    const float thickness = panel.scale * static_cast<float>(look.width);
    if (thickness <= 0.0F) {
        return;
    }
    Box line = panel.titleBar;
    line.height = thickness;
    if (hasHeader) {
        shape.drawRound(line, 0.0F, look.color);
    }
    line.y = panel.hints.y;
    if (hasHints) {
        shape.drawRound(line, 0.0F, look.color);
    }
}

void MenuObjects::updateCardBars(const Card &card, const Panel &panel, const View &view) const {
    const CardBarsLook &look = view.look.card.bars;
    const int32_t size = fontSize(panel, look.style);
    for (int32_t i = 0; i < view.facts.barCount; i++) {
        const auto &[label, value, fill] = view.facts.bars[i];
        const TextSpan name = {.text = label, .size = size, .color = look.text, .font = look.style.font};
        const TextSpan number = {.text = value, .size = size, .color = look.value, .font = look.style.font};
        const Box line = textLine(card.barText(i), size);
        cardBars_[i].name.place(Html(Align::Left, name).text(), line);
        cardBars_[i].value.place(Html(Align::Right, number).text(), line);

        Box bar = card.bar(i);
        const float radius = clamp(panel.content * static_cast<float>(look.radius), 0.0F, bar.height * 0.5F);
        cardSheet_.drawRound(bar, radius, look.empty);
        if (fill > 0.0F) {
            bar.width = clamp(fill * bar.width, bar.height, bar.width);
            cardSheet_.drawRound(bar, radius, look.filled);
        }
    }
}

/* A square in the middle. */
void MenuObjects::updateCardPicture(const Box &place, uint64_t name) {
    if (name == 0) {
        cardPicture_.hide();
        return;
    }
    cardPicture_.show(ownPictureUrl(name).text(), static_cast<uint32_t>(name));
    cardPicture_.poll();
    cardPicture_.place({
        .x = place.x + ((place.width - place.height) * 0.5F),
        .y = place.y,
        .width = place.height,
        .height = place.height,
    });
}

void MenuObjects::updateCard(const Panel &panel, const View &view) {
    cardLayer_.setVisible(view.card);
    cardTexts_[0].setVisible(view.card);
    cardTexts_[1].setVisible(view.card);
    for (int32_t i = 0; i < PictureFacts::mostBars; i++) {
        const bool isShown = view.card && i < view.facts.barCount;
        cardBars_[i].name.setVisible(isShown);
        cardBars_[i].value.setVisible(isShown);
    }
    if (!view.card) {
        return;
    }
    const Card card(view.theme, panel, view.facts.barCount);
    cardLayer_.mask().clear();
    cardLayer_.mask().drawRound(card.frame, panel.radius, white);
    cardSheet_.clear();
    const CardLook &look = view.look.card;
    Box middle = card.picture;
    middle.height += card.bars.height;
    drawFill(cardSheet_, gradient_, middle, 0.0F, look.background);
    updateCardPicture(card.picture, view.ownPicture);
    updateCardBars(card, panel, view);

    const char *selected = "";
    for (int32_t i = 0; i < view.rowCount; i++) {
        if (view.rows[i].selected) {
            selected = view.rows[i].label;
        }
    }
    const char *const texts[] = {selected, view.facts.caption[0] != '\0' ? view.facts.caption : view.title};
    const Box boxes[] = {card.title, card.caption};
    const int32_t size = fontSize(panel, look.title.style);
    for (int32_t i = 0; i < count(texts); i++) {
        drawFill(cardSheet_, gradient_, boxes[i], 0.0F, look.title.background);
        cardTexts_[i].place(Html(Align::Center, spanOf(look.title, texts[i], size)).text(), textLine(boxes[i], size));
    }
}

/* Whether the bar of the selected row covers most of this one, which it may still be on the way to. */
bool isUnder(float bar, int32_t row) {
    const float distance = bar - static_cast<float>(row);
    return distance > -0.5F && distance <= 0.5F;
}

void updateRows(RowObjects (&objects)[mostRows], RowPainter painter, List<const ViewRow> rows, float bar) {
    int32_t noteLine = 0;
    for (int32_t i = 0; i < mostRows; i++) {
        painter.push(i < rows.size() ? rows[i].answer.shift : 0.0F);
        if (i >= rows.size()) {
            objects[i].hide();
        } else if (rows[i].section) {
            objects[i].updateHeading(painter, i, rows[i]);
        } else if (rows[i].note) {
            painter.useSelected(false);
            objects[i].updateNote(painter, i, noteLine, rows[i]);
        } else {
            painter.useSelected(isUnder(bar, i));
            objects[i].update(painter, i, rows[i]);
        }
        noteLine = i < rows.size() && rows[i].note ? noteLine + 1 : 0;
    }
}

/* The panel with the first page. Its shapes for the rows join those of the menu. */
void MenuObjects::updateCategories(const Panel &page, const View &view) {
    const List<const ViewRow> rows = {view.categories, view.colorPicker.isOpen ? 0 : view.categoryCount};
    const Panel panel = Panel::ofCategories(view.theme, page, rows.size());
    const bool isShown = rows.size() > 0;
    categoriesArt_.layer.setVisible(isShown);
    if (isShown) {
        drawPanel(panel, categoriesArt_, view.look.menu);
        showHeader(categoriesArt_.header, panel.header, view.look.header, view.theme.showsHeader);
        drawBars(categoriesArt_.bars, panel, view.look, rows, view.movement.categoryBar);
        drawInnerLines(categoriesArt_.bars, panel, view.look.menu.lines, view.theme.showsHeader, false);
        updateCategoryButtons(panel, view.look.title.bar);
    } else {
        categoriesTitle_.hide();
        categoryButtons_[0].hide();
        categoryButtons_[1].hide();
    }
    updateRows(categories_, {panel, categoryMarks_, gradient_, view.look}, rows, view.movement.categoryBar);
}

/* The texts are not cut at the edge of the panel, so the page only comes a short way and is faint at first. */
void MenuObjects::placePage(const Panel &panel, const Movement &movement) const {
    constexpr float farthest = 56.0F;
    constexpr float faintest = 0.35F;
    const float distance = movement.slide < 0.0F ? -movement.slide : movement.slide;
    page_.set("x", movement.slide * panel.scale * farthest);
    page_.set("alpha", 1.0F - (distance * (1.0F - faintest)));
}

void MenuObjects::updateBrightness(int32_t percent) {
    if (brightness_ != percent) {
        brightness_ = percent;
        const double part = static_cast<double>(percent) * 0.01;
        blurTint_.set(part, part, part);
    }
}

void MenuObjects::updateMenu(const View &view) {
    const Theme &theme = view.theme;
    const Look &look = view.look;
    const List<const ViewRow> rows = {view.rows, view.rowCount};
    const Panel panel(theme, rows.size());
    const bool hasHeader = theme.showsHeader && view.categoryCount == 0;
    const bool hasHints = theme.hints == static_cast<int32_t>(HintPlace::InMenu);
    clearPanels();
    updateBrightness(look.menu.gameBrightness);
    marks_.clear();
    categoryMarks_.clear();
    if (view.isWindow) {
        backShape_.drawRound({.width = stageWidth, .height = stageHeight}, 0.0F, 0, dimAlpha);
    }
    updateCategories(panel, view);

    drawPanel(panel, art_, look.menu);
    drawBars(art_.bars, panel, look, rows, view.movement.bar);
    showHeader(art_.header, panel.header, look.header, hasHeader);
    if (hasHints) {
        drawFill(art_.bars, gradient_, panel.hints, 0.0F, look.buttonHints.background);
    }
    drawInnerLines(art_.bars, panel, look.menu.lines, hasHeader, hasHints);
    title_.placePath(panel, view);
    updateHints(panel, view);
    updateExplanation(panel, view);
    updateCard(panel, view);
    colorPicker_.update(menu_, panel, theme, look, view.colorPicker);

    const RowPainter painter(panel, marks_, gradient_, look);
    if (theme.showsScrollbar) {
        painter.drawScrollbar(view.movement.scroll, view.total);
    }
    updateRows(rows_, painter, rows, view.movement.bar);
    placePage(panel, view.movement);
    menu_.set("alpha", view.movement.opacity);
    menu_.setVisible(true);
}

void MenuObjects::updateOverlay(const Overlay &overlay) {
    for (int32_t i = 0; i < overlay.count; i++) {
        const auto &[box, html] = overlay.lines[i];
        overlay_[i].place(html, {.x = box.x, .y = box.y, .width = box.width, .height = box.height});
    }
    for (int32_t i = overlay.count; i < overlayUsed_; i++) {
        overlay_[i].setVisible(false);
    }
    if (overlayUsed_ < overlay.count) {
        overlayUsed_ = overlay.count;
    }
}

void MenuObjects::updateExplanation(const Panel &panel, const View &view) {
    if (view.message != NoticeKind::None) {
        const TextBarLook look = messageLook(view);
        drawStrip(sheet_, explanation_.showMessage(view.explanation, panel, view.theme, look), panel, look.background);
        return;
    }
    const Box strip = explanation_.show(view.explanation, panel, view.theme, view.look.explanation);
    if (strip.height > 0.0F) {
        drawStrip(sheet_, strip, panel, view.look.explanation.background);
    }
}

void MenuObjects::updateMessage(const char *text, const View &view) {
    const Panel panel(view.theme, 1);
    const TextBarLook look = messageLook(view);
    const Box strip = message_.showAlone(text, panel, look);
    messageSheet_.clear();
    if (strip.height > 0.0F) {
        drawStrip(messageSheet_, strip, panel, look.background);
    }
}

/* Render-thread state. The view is too large for that thread's stack. */
MenuObjects objects;
View view = {};

/* Shared with the tick. */
Atomic<bool> complete; /* all images were there in the last render */
Atomic<uint32_t> lastRender;
Atomic<bool> isToLeave;
Atomic<bool> hasLeft;

void dropObjects() {
    complete.store(false);
    objects.forget();
    for (const Feature *feature : menuDefinition.features) {
        if (feature->hudGone) {
            feature->hudGone();
        }
    }
}

void renderFeatures() {
    for (const Feature *feature : menuDefinition.features) {
        if (feature->render) {
            feature->render();
        }
    }
}

void takeOutOfHud() {
    complete.store(false);
    for (const Feature *feature : menuDefinition.features) {
        if (feature->leaveHud) {
            feature->leaveHud();
        }
    }
    objects.leave();
    hasLeft.store(true);
}

} // namespace

void resetRendering() {
    gfx::init();
    resetHud();
    dropObjects();
    lastRender.store(0);
    isToLeave.store(false);
    hasLeft.store(false);
}

void leaveHud() {
    isToLeave.store(true);
}

bool hasLeftHud() {
    return hasLeft.load();
}

bool isRenderReady() {
    constexpr uint32_t staleFrames = 30; /* without a HUD render, after which the menu counts as off screen */
    return complete.load() && frameNumber() - lastRender.load() <= staleFrames;
}

void renderMenu(const void *holder) {
    void *movie = holder ? selectHud(holder, dropObjects) : nullptr;
    gfx::setMovie(movie);
    if (isToLeave.load()) {
        if (movie && !hasLeft.load()) {
            takeOutOfHud();
        }
        return;
    }
    if (!movie || !objects.prepare() || !copyView(view)) {
        return;
    }
    renderFeatures();
    /* The game clears its GFx display list every frame, so everything is set again on every render,
     * not only when it changes. Otherwise it flashes for a single frame and disappears. */
    const bool loaded = objects.loadImages(view);
    if (loaded) {
        lastRender.store(frameNumber());
        if (!complete.exchange(true)) {
            log("[ol] gfx menu ready");
        }
    }
    objects.updateOverlay(view.overlay);
    const bool hasMenu = view.movement.opacity > 0.0F;
    objects.updateMessage(hasMenu || isGamePaused() ? "" : view.explanation, view);
    if (!hasMenu || !loaded || isGamePaused()) {
        objects.hideMenu();
        return;
    }
    objects.updateMenu(view);
    if (view.hasPicture) {
        restorePreview(view.picture);
    }
}

} // namespace ol

bool ol::gfx::addBehindMenu(const Object &child) {
    return objects.behindMenu().addChild(child);
}

void ol::gfx::removeBehindMenu(const Object &child) {
    objects.behindMenu().removeChild(child);
}
