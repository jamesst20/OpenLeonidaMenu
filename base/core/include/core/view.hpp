#pragma once

#include "core/color_picker.hpp"
#include "core/explanation.hpp"
#include "core/feedback.hpp"
#include "core/html.hpp"
#include "core/movement.hpp"
#include "core/nav.hpp"
#include "core/notice.hpp"
#include "core/preview.hpp"
#include "core/themes.hpp"
#include "ol/gfx.hpp"
#include "ol/overlay.hpp"
#include "ol/theme.hpp"

/* What is on the screen: written by the tick, read by the render thread. */

namespace ol {

/* What a row shows at its right end, beside the text of its value. */
enum class Control : uint8_t { None, Submenu, Switch, Slider, Choice };

struct ViewRow {
    char label[96];
    char value[112];
    Icon icon;
    uint32_t sample = noColor; /* the color that it stands for */
    bool selected = false;
    bool section = false;
    bool note = false;
    bool disabled = false;
    Control control = Control::None;
    bool on = false;         /* the switch */
    bool changed = false;    /* a number or a choice that is not at its normal value */
    bool hasDot = false;     /* something new to look at */
    float fill = 0.0F;       /* the slider, 0 to 1, or where the knob of the switch is */
    int32_t position = 0;    /* the choice, from 1 */
    int32_t choices = 0;     /* how many there are, or 0 to show only the name */
    bool isPart = false;     /* of the row above it */
    bool isIndented = false; /* as far as with an icon */
    RowAnswer answer;        /* to the player who used it */
};

/* What a button does right now. */
struct Hint {
    gfx::ButtonPicture picture = gfx::ButtonPicture::None;
    const char *button = nullptr; /* its name, for a game without the pictures */
    const char *action = nullptr;
};

struct Hints {
    static constexpr int32_t most = 7;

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

/* Of the black over the game while the player has to choose something in the middle of the screen. */
inline constexpr double dimAlpha = 0.27;

struct View {
    bool menuOpen = false; /* one that fades out is closed already */
    bool isWindow = false; /* the page stands alone: see Page */
    Movement movement;
    char title[176]; /* may be a text that was searched for */
    char before[96]; /* the title of the page that this one was opened from, or empty */
    char position[32];
    char explanation[explanationCapacity]; /* of the selected row, or a message; empty for none */
    NoticeKind message = NoticeKind::None; /* what the explanation is, when it is a message */
    float flash = 0.0F;                    /* of the message: see noticeFlash */
    int32_t rowCount = 0;
    int32_t total = 0;
    ViewRow rows[mostRows];
    int32_t categoryCount = 0; /* 0 without the panel for them */
    ViewRow categories[mostRows];
    Hints hints;
    bool card = false; /* the picture of the selected row; see preview.hpp */
    PictureFacts facts;
    uint64_t ownPicture = 0; /* one of the player on the card, or 0 */
    bool hasPicture = false; /* one of the game */
    Drawing picture = {};
    ColorPickerView colorPicker;
    Overlay overlay;
    Theme theme = {};
    Look look = {};      /* of the theme, with what the player chose */
    uint32_t header = 0; /* the number of its picture */
};

/* What the buttons do right now, for an open menu. */
void fillHints(Hints &hints, const Navigation &navigation);

void resetView();

/* Whether the menu is on the screen and not on its way out. While rows of the quick wheel are arranged, that takes its
 * place. */
bool isMenuShown(const Navigation &navigation);

/* How far the slider or the knob of a switch is to the right, 0 to 1. */
float controlPosition(const Item &item);

/* Tick side. */
void clearOverlay();
const Overlay &currentOverlay();
void publishView(const Navigation &navigation, const Theme &theme, const Movement &movement);

/* Render side. Returns false when the tick was writing; the next render gets it. */
bool copyView(View &out);

} // namespace ol
