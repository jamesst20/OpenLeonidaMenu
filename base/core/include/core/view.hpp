#pragma once

#include "core/explanation.hpp"
#include "core/html.hpp"
#include "core/nav.hpp"
#include "core/preview.hpp"
#include "ol/gfx.hpp"
#include "ol/overlay.hpp"
#include "ol/theme.hpp"

/* What is on the screen: written by the tick, read by the render thread. */

namespace ol {

/* What a row shows at its right end, beside the text of its value. */
enum class Control : uint8_t { None, Submenu, Switch, Slider, Choice };

struct ViewRow {
    char label[64];
    char value[80];
    Icon icon;
    bool selected = false;
    bool section = false;
    bool disabled = false;
    Control control = Control::None;
    bool on = false;      /* the switch */
    bool changed = false; /* a number or a choice that is not at its normal value */
    float fill = 0.0F;    /* the slider, 0 to 1 */
    int32_t position = 0; /* the choice, from 1 */
    int32_t choices = 0;  /* how many there are, or 0 to show only the name */
};

/* What a button does right now. */
struct Hint {
    gfx::ButtonPicture picture = gfx::ButtonPicture::None;
    const char *button = nullptr; /* its name, for a game without the pictures */
    const char *action = nullptr;
};

struct Hints {
    static constexpr int32_t most = 5;

    int32_t count = 0;
    Hint list[most];
};

struct OverlayLine {
    TextBox box;
    char html[htmlCapacity];
};

struct Overlay {
    int32_t count = 0;
    OverlayLine lines[mostOverlayLines];
};

struct View {
    bool menuOpen = false;
    char title[136]; /* may be a text that was searched for */
    char version[24];
    char position[32];
    char explanation[explanationCapacity]; /* of the selected row; empty for none */
    int32_t rowCount = 0;
    int32_t scroll = 0; /* rows above the first one shown */
    int32_t total = 0;
    ViewRow rows[mostRows];
    int32_t categoryCount = 0; /* 0 without the panel for them */
    ViewRow categories[mostRows];
    Hints hints;
    bool card = false; /* the picture of the selected row; see preview.hpp */
    bool hasPicture = false;
    Drawing picture = {};
    Overlay overlay;
    Theme theme = {};
};

void resetView();

/* Tick side. */
void clearOverlay();
const Overlay &currentOverlay();
void publishView(const Navigation &navigation, const Theme &theme);

/* Render side. Returns false when the tick was writing; the next render gets it. */
bool copyView(View &out);

} // namespace ol
