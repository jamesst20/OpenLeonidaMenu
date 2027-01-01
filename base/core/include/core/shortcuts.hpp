#pragma once

#include "core/nav.hpp"
#include "core/origin.hpp"
#include "ol/input.hpp"
#include "ol/shortcuts.hpp"

/* What the core does with the rows that the player added somewhere. Without the features, none of it does anything. */

namespace ol {

bool isInMenu(const Feature &feature);

/* Forgets what is not in the settings. */
void resetShortcuts();

/* Takes off the rows that the menu no longer has, such as after an update. Call it once the settings are loaded. */
void discardGoneRows();

/* --- Rows in another place ------------------------------------------------------------------- */

/* A copy of a row to show in another place. It has the same value, as that belongs to a feature. */
struct RowCopy {
    RowPath path;
    LabelRoom<64> label;
    Item item = Info("", nullptr);
    Texture picture;
    const Page *looksUp = nullptr; /* a page that has to be opened for the row's value */
    PageRow own = {};              /* without an item when its page has to be opened each time */
    bool isThere = false;
    const char *home = nullptr; /* the title of the page that it is from: see Page::home */

    [[nodiscard]] RowText text() const { return item.labelText(); }

    /* Finds the row, or only its value when it is the same as before. This may open other pages. */
    void update(const RowPath &from);
};

/* Whether one press is enough to use it, unlike a slider. */
bool isUsedAtOnce(const Item &item);

/* The same, or a slider. Other rows only show something. */
bool isKindToAdd(const Item &item);

enum class UsedRow : uint8_t { Gone, Unavailable, Nothing, Acted, Changed, Opens };

struct RowUse {
    UsedRow result = UsedRow::Gone;
    const Item *item = nullptr; /* as long as no other page is opened */
    FoundPage page;             /* for a row that opens one, with the steps to it */
};

/* Does what Cross does with the row. */
RowUse useRowAt(const RowPath &path);

/* --- Quick access ---------------------------------------------------------------------------- */

RowPaths &quickAccessPaths(); /* the player's own rows, which come before the two lists */
RowPaths &usedPaths();        /* the ones that the player used last, the latest first */
PageRow openQuickAccessRow(const Item &item);
RowPath quickAccessPathOf(const Item &item);

/* Every frame, after the navigation. While the player is on the page, or on one that was opened from it, the two lists
 * stay as they are. */
void followQuickAccess(const Navigation &navigation);

/* Where the row went that the cursor was on, for when the page was opened again. */
int32_t quickAccessCursor();

void resetQuickAccess();

/* --- Hotkeys --------------------------------------------------------------------------------- */

struct HotkeyButton {
    uint32_t button;
    const char *label;
    const char *name; /* for the settings and other programs */
};

extern const List<const HotkeyButton> hotkeyButtons;

RowPath hotkeyPath(int32_t index);

/* An empty path takes the row off. A row has one button at most, so it leaves the one it had. */
void setHotkey(int32_t index, const RowPath &path);
int32_t findHotkey(const RowPath &path); /* or -1 */

/* What has to be held together with a hotkey, or 0 for a menu without them. */
uint32_t hotkeyHold();

/* The one of these buttons that the game does not get after R3, or 0. */
uint32_t hiddenHoldButton();

/* While all of these are held, neither the menu nor the quick wheel opens. 0 when it is R3 alone, which opens them
 * too. */
uint32_t hotkeyGuard();

/* All that the player presses for one, such as "R3 + R1 + D-pad Up". Good until the next call. */
RowText hotkeyText(int32_t index);

/* Why the button cannot be a hotkey now, or nullptr. */
const char *whyNoHotkey(int32_t index);

/* Those that have a row and can be used now. */
uint32_t usedHotkeys();

/* Once in every frame, after the quick wheel: makes room for what the menu, the wheel and others use now, and tells the
 * player. `claimed` is what a feature uses together with R3. */
void makeRoomForOthers(uint32_t claimed);

/* Call it after the settings are loaded and the quick wheel is ready. */
void resetHotkeys();

/* The row whose hotkey went down in this frame, or empty. */
RowPath pressedHotkey(const Input &input);

/* Uses it, and tells the player what came of it. Returns the steps to a page to open the menu at, or none. */
RowUse useHotkey(const RowPath &path);

/* The window where the player picks a button for a row. */
extern Page hotkeyPickPage;
void pickHotkeyFor(const RowPath &path, RowText label);

/* --- Adding a row ---------------------------------------------------------------------------- */

/* The button for it, or 0 for a menu without any of the features. */
uint32_t addRowButton();

/* Whether the row under the cursor can be added to something. */
bool canAddRow(const Navigation &navigation);

/* Shows the window for the row under the cursor, or says why it cannot. */
void showAddTo(Navigation &navigation);

/* What a row wants the menu to do next. It takes effect after the row was used. */
void requestPage(const Page &page);
void requestBack();
void followRequests(Navigation &navigation);

} // namespace ol
