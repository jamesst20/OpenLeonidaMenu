#include "core/render.hpp"

#include "core/atomic.hpp"
#include "core/hud.hpp"
#include "core/images.hpp"
#include "core/panel.hpp"
#include "core/view.hpp"
#include "core/widget.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/gfx.hpp"
#include "ol/log.hpp"

namespace ol {

namespace {

constexpr uint32_t panelColor = 0x0A0A0A;
constexpr uint32_t white = 0xFFFFFF;
constexpr uint32_t disabledColor = 0x8C8C8C;

constexpr double barAlpha = 0.35;

/* Panel layout in stage units at a scale of 100%. */
constexpr float textSize = 34.0F;
constexpr float headingSize = 32.0F;
constexpr float paddingLeft = 13.7F;
constexpr float paddingRight = 17.1F;
constexpr float labelAfterIcon = 72.5F;

/* Text for one text field. */
class Html {
  public:
    Html(Align align, const TextSpan &span) {
        TextWriter out(text_);
        writeHtmlLine(out, align, {&span, 1});
    }

    Html(const TextSpan &name, int32_t position, int32_t count) {
        TextWriter out(text_);
        writeHtmlChoice(out, name, position, count);
    }

    [[nodiscard]] const char *text() const { return text_; }

  private:
    char text_[htmlCapacity];
};

/* A line of text goes in the middle of a box. */
Box textLine(const Box &box, int32_t size) {
    constexpr float lineHeight = 1.45F; /* of the font size */
    return box.moved(0.0F, (box.height - (static_cast<float>(size) * lineHeight)) * 0.5F);
}

int32_t fontSize(const Panel &panel, float size) {
    return static_cast<int32_t>(panel.content * size);
}

/* The objects of one row. */
struct RowObjects {
    gfx::Text label;
    gfx::Text value;
    gfx::Image iconBack;
    gfx::Image icon;
    gfx::Tint iconTint;
    uint32_t iconColor = 0;

    bool createIcons(const gfx::Object &menu) {
        return iconBack.create(menu) && icon.create(menu) && iconTint.create(icon.object());
    }

    bool createTexts(const gfx::Object &menu, const gfx::TextShadow &shadow) {
        return label.create(menu, shadow) && value.create(menu, shadow);
    }

    void hideIcon() const {
        icon.hide();
        iconBack.hide();
    }

    void hide() const {
        label.setVisible(false);
        value.setVisible(false);
        hideIcon();
    }

    void updateIcon(const Panel &panel, const Box &box, const Icon &look);
    void updateHeading(const RowPainter &painter, int32_t index, const ViewRow &row) const;
    void update(const RowPainter &painter, int32_t index, const ViewRow &row);

  private:
    void updateValue(const RowPainter &painter, int32_t index, const ViewRow &row, float labelEnd) const;
    void showChoice(const Box &box, const TextSpan &name, const ViewRow &row, float space) const;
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

void RowObjects::updateIcon(const Panel &panel, const Box &box, const Icon &look) {
    const float size = panel.content * 42.75F;
    const Box place = {
        .x = box.x + (panel.scale * 36.7F) - (size * 0.5F),
        .y = box.y + ((box.height - size) * 0.5F),
        .width = size,
        .height = size,
    };
    showIcon(iconBack, look.back, place);
    showIcon(icon, look.texture, place);
    if (iconColor != look.color) {
        iconColor = look.color;
        iconTint.set(look.color ? look.color : white);
    }
}

void RowObjects::updateHeading(const RowPainter &painter, int32_t index, const ViewRow &row) const {
    const Panel &panel = painter.panel();
    const int32_t size = fontSize(panel, headingSize);
    const Html html(Align::Center, {.text = row.label, .size = size, .color = white});
    label.place(html.text(), textLine(panel.row(index), size));
    value.setVisible(false);
    hideIcon();
    painter.drawHeadingLines(index, label.textWidth());
}

/* Shows a choice with its position, or only one of them when both would cover the label. */
void RowObjects::showChoice(const Box &box, const TextSpan &name, const ViewRow &row, float space) const {
    const float gap = static_cast<float>(name.size) * 0.4F;
    const auto fits = [&] { return value.textWidth() + gap < space; };
    value.place(Html(name, row.position, row.choices).text(), box);
    if (fits()) {
        return;
    }
    value.place(Html(Align::Right, name).text(), box, name.text[0] != '\0');
    if (fits()) {
        return;
    }
    const TextSpan none = {.text = "", .size = name.size, .color = name.color};
    value.place(Html(none, row.position, row.choices).text(), box);
    value.setVisible(fits());
}

/* The value and the control. `labelEnd` is where the label ends. */
void RowObjects::updateValue(const RowPainter &painter, int32_t index, const ViewRow &row, float labelEnd) const {
    const Panel &panel = painter.panel();
    const int32_t size = fontSize(panel, textSize);
    const TextSpan text = {.text = row.value, .size = size, .color = row.disabled ? disabledColor : white};
    Align align = Align::Right;
    Box box = textLine(panel.row(index), size);
    const float right = box.right();
    box.width -= panel.scale * paddingRight;
    switch (row.control) {
    case Control::Submenu:
        painter.drawSubmenuArrow(index);
        break;
    case Control::Switch:
        painter.drawSwitch(index, row.on);
        break;
    case Control::Slider:
        painter.drawSlider(index, labelEnd, row.fill);
        align = Align::Center;
        box.width = 2.0F * panel.scale * RowPainter::sliderTextMiddle;
        box.x = right - box.width;
        break;
    case Control::Choice:
        painter.drawChoiceArrows(index);
        box.width = right - box.x - (panel.scale * RowPainter::choiceTextEnd);
        showChoice(box, text, row, box.right() - labelEnd);
        return;
    default:
        break;
    }
    value.place(Html(align, text).text(), box, row.value[0] != '\0');
}

void RowObjects::update(const RowPainter &painter, int32_t index, const ViewRow &row) {
    const Panel &panel = painter.panel();
    const Box box = panel.row(index);
    const int32_t size = fontSize(panel, textSize);
    const float indent = panel.scale * (row.icon.texture != 0 ? labelAfterIcon : paddingLeft);
    updateIcon(panel, box, row.icon);

    Box text = textLine(box, size);
    text.x += indent;
    text.width -= indent + (panel.scale * paddingRight);
    label.place(
        Html(Align::Left, {.text = row.label, .size = size, .color = row.disabled ? disabledColor : white}).text(),
        text);
    updateValue(painter, index, row, text.x + label.textWidth());
}

/* Everything the menu has in the movie. The game destroys it together with the movie. */
class MenuObjects {
  public:
    /* Builds the objects, unless they are there. The game may still be setting up its HUD, in which case building
     * works a moment later. */
    bool prepare();

    /* The objects are gone with their movie, so they are forgotten rather than released. */
    void forget() { __builtin_memset(static_cast<void *>(this), 0, sizeof *this); }

    /* Loads what is not there yet. Returns whether the menu can be shown. */
    bool loadImages(int32_t accent);

    void updateOverlay(const Overlay &overlay);
    void updateMenu(const View &view);
    void hideMenu() const { menu_.setVisible(false); }

  private:
    bool build();
    bool buildBackground();
    bool buildFront();
    bool buildCard();

    void drawPanel(const Panel &panel) const;
    void updateTitle(const Panel &panel, const View &view) const;
    void updateSelection(const Panel &panel, const Box &row) const;
    void updateCard(const Panel &panel, const View &view) const;

    gfx::Object root_;
    gfx::Object menu_;
    gfx::Shape shadowShape_;
    gfx::MaskedLayer blurLayer_; /* the blurred scene, cut to the panel */
    gfx::Image blur_;
    gfx::Tint blurTint_;
    gfx::Shape sheet_; /* over the blurred scene */
    gfx::Image titleBar_;
    gfx::Image selection_;
    gfx::Image selectionEdges_[2]; /* above and below */
    gfx::MaskedLayer artLayer_;    /* the header and footer, cut to the panel */
    gfx::Image header_;
    gfx::Image footer_;
    gfx::Shape marks_; /* the controls on the rows; see widget.hpp */
    gfx::Gradient gradient_;
    gfx::TextShadow textShadow_;
    gfx::Text version_;
    gfx::Text title_;
    gfx::Text position_;
    RowObjects rows_[mostRows];
    gfx::MaskedLayer cardLayer_; /* the bars around the preview picture */
    gfx::Shape cardSheet_;       /* behind a picture with holes */
    gfx::Image cardBars_[2];     /* title and caption */
    gfx::Text cardTexts_[2];     /* on top of them */
    gfx::Text overlay_[mostOverlayLines];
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

/* What is added first is behind the rest, so the overlay is below the menu. */
bool MenuObjects::build() {
    if (!root_.openRoot() || !menu_.create("flash.display.Sprite") || !textShadow_.create()) {
        log("[ol] gfx root failed");
        return false;
    }
    for (gfx::Text &line : overlay_) {
        if (!line.create(root_, textShadow_)) {
            log("[ol] gfx overlay text failed");
            return false;
        }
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
    hideMenu();
    return true;
}

bool MenuObjects::buildBackground() {
    constexpr double blurBrightness = 0.45;
    if (!shadowShape_.create(menu_) || !blurLayer_.create(menu_) || !blur_.create(blurLayer_) ||
        !blurTint_.create(blurLayer_) || !sheet_.create(menu_)) {
        return false;
    }
    blurTint_.set(blurBrightness, blurBrightness, blurBrightness);
    blur_.show(urls::blur);

    if (!titleBar_.create(menu_) || !selection_.create(menu_) || !selectionEdges_[0].create(menu_) ||
        !selectionEdges_[1].create(menu_) || !artLayer_.create(menu_) || !header_.create(artLayer_) ||
        !footer_.create(artLayer_)) {
        return false;
    }
    titleBar_.object().set("alpha", barAlpha);
    selection_.object().set("alpha", barAlpha);
    for (const gfx::Image &edge : selectionEdges_) {
        edge.object().set("alpha", 0.6);
    }
    header_.show(urls::header);
    footer_.show(urls::footer);
    return true;
}

bool MenuObjects::buildFront() {
    for (RowObjects &row : rows_) {
        if (!row.createIcons(menu_)) {
            return false;
        }
    }
    if (!marks_.create(menu_) || !gradient_.create() || !version_.create(menu_, textShadow_) ||
        !title_.create(menu_, textShadow_) || !position_.create(menu_, textShadow_)) {
        return false;
    }
    for (RowObjects &row : rows_) {
        if (!row.createTexts(menu_, textShadow_)) {
            return false;
        }
    }
    return true;
}

bool MenuObjects::buildCard() {
    return cardLayer_.create(menu_) && cardSheet_.create(cardLayer_) && cardBars_[0].create(cardLayer_) &&
           cardBars_[1].create(cardLayer_) && cardTexts_[0].create(menu_, textShadow_) &&
           cardTexts_[1].create(menu_, textShadow_);
}

bool MenuObjects::loadImages(int32_t accent) {
    header_.poll();
    footer_.poll();
    blur_.poll();
    gradient_.setColors(accents[accent]);
    gfx::Image *const bars[] = {
        &titleBar_, &selection_, &selectionEdges_[0], &selectionEdges_[1], &cardBars_[0], &cardBars_[1],
    };
    for (gfx::Image *bar : bars) {
        bar->show(accentUrl(accent).text(), static_cast<uint32_t>(accent));
        bar->poll();
    }
    return header_.isLoaded() && footer_.isLoaded() && titleBar_.isLoaded() && blur_.isLoaded();
}

/* A tinted sheet over the blurred scene, on a soft black shadow that falls slightly downwards. */
void MenuObjects::drawPanel(const Panel &panel) const {
    constexpr double alphas[] = {0.07, 0.08, 0.09, 0.10, 0.11, 0.12, 0.13, 0.15};
    const float size = panel.scale * 31.5F;
    const float drop = panel.scale * 3.5F;
    shadowShape_.clear();
    for (int32_t i = 0; i < count(alphas); i++) {
        const float grow = size * (1.0F - (static_cast<float>(i) / static_cast<float>(count(alphas))));
        shadowShape_.drawRound(panel.frame.grown(grow).moved(0.0F, drop), panel.radius + grow, 0, alphas[i]);
    }

    blur_.place({.x = 0.0F, .y = 0.0F, .width = stageWidth, .height = stageHeight});
    const gfx::MaskedLayer *const layers[] = {&blurLayer_, &artLayer_};
    for (const gfx::MaskedLayer *layer : layers) {
        layer->mask().clear();
        layer->mask().drawRound(panel.frame, panel.radius, white);
    }
    sheet_.clear();
    sheet_.drawRound(panel.frame, panel.radius, panelColor, 0.40);
}

void MenuObjects::updateTitle(const Panel &panel, const View &view) const {
    const int32_t size = fontSize(panel, textSize);
    const Box line = textLine(panel.titleBar, size);
    Box left = line;
    left.x += panel.scale * paddingLeft;
    left.width *= 0.4F;
    Box right = line;
    right.x += line.width * 0.6F;
    right.width = (line.width * 0.4F) - (panel.scale * paddingRight);
    version_.place(Html(Align::Left, {.text = view.version, .size = size, .color = white}).text(), left);
    title_.place(Html(Align::Center, {.text = view.title, .size = size, .color = white}).text(), line);
    position_.place(Html(Align::Right, {.text = view.position, .size = size, .color = white}).text(), right);
}

void MenuObjects::updateSelection(const Panel &panel, const Box &row) const {
    Box edge = row;
    edge.height = panel.scale * 2.45F;
    selection_.place(row);
    selectionEdges_[0].place(edge);
    selectionEdges_[1].place(edge.moved(0.0F, row.height - edge.height));
}

void MenuObjects::updateCard(const Panel &panel, const View &view) const {
    cardLayer_.setVisible(view.card);
    cardTexts_[0].setVisible(view.card);
    cardTexts_[1].setVisible(view.card);
    if (!view.card) {
        return;
    }
    const Card card(view.theme, panel);
    cardLayer_.mask().clear();
    cardLayer_.mask().drawRound(card.frame, panel.radius, white);
    cardSheet_.clear();
    cardSheet_.drawRound(card.picture, 0.0F, panelColor, 0.60);

    const char *selected = "";
    for (int32_t i = 0; i < view.rowCount; i++) {
        if (view.rows[i].selected) {
            selected = view.rows[i].label;
        }
    }
    const char *const texts[] = {selected, view.title};
    const Box boxes[] = {card.title, card.caption};
    const int32_t size = fontSize(panel, textSize);
    for (int32_t i = 0; i < count(texts); i++) {
        cardBars_[i].place(boxes[i]);
        cardTexts_[i].place(Html(Align::Center, {.text = texts[i], .size = size, .color = white}).text(),
                            textLine(boxes[i], size));
    }
}

void MenuObjects::updateMenu(const View &view) {
    const Panel panel(view.theme, view.rowCount);
    drawPanel(panel);
    header_.place(panel.header);
    titleBar_.place(panel.titleBar);
    footer_.place(panel.footer);
    updateTitle(panel, view);

    const RowPainter painter(panel, marks_, gradient_, accents[view.theme.accent].left);
    marks_.clear();
    painter.drawScrollbar(view.scroll, view.total);
    for (int32_t i = 0; i < mostRows; i++) {
        const ViewRow &row = view.rows[i];
        if (i >= view.rowCount) {
            rows_[i].hide();
        } else if (row.section) {
            rows_[i].updateHeading(painter, i, row);
        } else {
            if (row.selected) {
                updateSelection(panel, panel.row(i));
            }
            rows_[i].update(painter, i, row);
        }
    }
    updateCard(panel, view);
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

/* Render-thread state. The view is too large for that thread's stack. */
MenuObjects objects;
View view = {};

/* Shared with the tick. */
Atomic<bool> complete; /* all images were there in the last render */
Atomic<uint32_t> lastRender;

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

} // namespace

void resetRendering() {
    gfx::init();
    resetHud();
    dropObjects();
    lastRender.store(0);
}

bool isRenderReady() {
    constexpr uint32_t staleFrames = 30; /* without a HUD render, after which the menu counts as off screen */
    return complete.load() && frameNumber() - lastRender.load() <= staleFrames;
}

void renderMenu(const void *holder) {
    void *movie = holder ? selectHud(holder, dropObjects) : nullptr;
    gfx::setMovie(movie);
    if (!movie || !objects.prepare() || !copyView(view)) {
        return;
    }
    renderFeatures();
    /* The game clears its GFx display list every frame, so everything is set again on every render,
     * not only when it changes. Otherwise it flashes for a single frame and disappears. */
    const bool loaded = objects.loadImages(view.theme.accent);
    if (loaded) {
        lastRender.store(frameNumber());
        if (!complete.exchange(true)) {
            log("[ol] gfx menu ready");
        }
    }
    objects.updateOverlay(view.overlay);
    if (!view.menuOpen || !loaded) {
        objects.hideMenu();
        return;
    }
    objects.updateMenu(view);
    if (view.hasPicture) {
        restorePreview(view.picture);
    }
}

} // namespace ol
