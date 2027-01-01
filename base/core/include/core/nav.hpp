#pragma once

#include "core/row_order.hpp"
#include "core/row_path.hpp"
#include "ol/input.hpp"
#include "ol/menu.hpp"

namespace ol {

/* The buttons that control the menu, together with the one for searching. The game does not see them while the menu is
 * open; it keeps all others, so that the player can walk and drive. */
inline constexpr uint32_t navigationButtons =
    buttons::padUp | buttons::padDown | buttons::padLeft | buttons::padRight | buttons::cross | buttons::circle;

/* What happened in one frame. */
struct NavigationEvents {
    bool opened = false;
    bool closed = false;
    bool moved = false;   /* the cursor, or to another page */
    bool changed = false; /* a value */
    bool acted = false;
    bool searched = false;         /* the user wants to search on the page */
    bool added = false;            /* the user wants the row somewhere else too, such as on the quick wheel */
    bool located = false;          /* the user wants to go to the own place of the row: see goToOrigin */
    const Item *typed = nullptr;   /* the number that the user wants to type */
    const Item *colored = nullptr; /* the user wants to pick a color for it */
    const Item *refused = nullptr; /* the user wants to use it, but it is disabled */
    int32_t stoppedAt = 0;         /* a value is at its end on the left (-1) or right (1) */

    /* The row that this is about, for all but `moved`, `opened` and `closed`. */
    const Page *page = nullptr;
    int32_t row = 0;
    RowPath path; /* to find it again, or empty: see usedPathOf */

    /* For `changed`: see hashOfValue. */
    bool isSwitch = false;
    uint32_t valueBefore = 0;
    uint32_t valueAfter = 0;
};

/* What came of using a row. */
enum class ItemUse : uint8_t { Nothing, Acted, Changed };

/* What Cross does with a row, apart from opening a page. */
ItemUse useItem(const Item &item);

/* What Cross does with a number while there is a keyboard. One with a function of its own keeps that. */
bool canType(const Item &item);

/* The number as the user would type it. */
void writeTyped(const Item &item, TextWriter &out);

/* Gives an item the number that the user typed, within its range. Returns false for a text that is not a number. */
bool setTyped(const Item &item, const char *text);

/* How fast a direction goes on by itself, after it was held for some time. */
struct RepeatSpeed {
    float after; /* seconds */
    float rate;  /* steps in a second */
};

/* A direction that goes on while it is held. It counts time and not frames, so it is as fast on every console. */
class HeldDirection {
  public:
    /* Call it every frame. Returns how many steps to go: one when it is pressed, and later what the last of `speeds`
     * says whose time has come. */
    int32_t update(const Input &input, uint32_t button, List<const RepeatSpeed> speeds, float seconds);
    void release() { *this = {}; }

    [[nodiscard]] float seconds() const { return held_; }

    /* How long it takes until the next step, or 0 while it does not go on by itself. */
    [[nodiscard]] float secondsToNext() const { return rate_ > 0.0F ? (1.0F - due_) / rate_ : 0.0F; }

  private:
    float held_ = 0.0F;
    float rate_ = 0.0F; /* steps in a second */
    float due_ = 0.0F;  /* part of a step */
};

/* A button that counts when it is let go of soon and by itself, as it may also be one of a combination. */
class ButtonTap {
  public:
    /* Call it every frame. Returns true once for each tap. */
    bool update(const Input &input, uint32_t button);
    void cancel() { frames_ = 0; }

  private:
    int32_t frames_ = 0; /* that it may still be held */
};

/* How many rows of a page are in sight at most. */
struct VisibleRows {
    int32_t usual = 1;
    int32_t besideCategories = 1;
    int32_t inWindow = 1;
};

/*
 * Moving through the pages.
 *
 * Up/Down move the cursor (wrapping, past headings), Left/Right change a value, Cross activates,
 * Circle goes back and closes the menu from the first page. The open combo toggles the menu; while
 * it fires, no other control is applied in the same frame. Held directions repeat after a short
 * delay, and faster and faster. Then the cursor stops at the end of the page instead of wrapping.
 * A switch only changes when it is pressed.
 *
 * Cross on a number asks for a new one, when the console's keyboard can be used. On a color it opens the color picker,
 * which has the controller until it is closed: see color_picker.hpp.
 *
 * Square gives a number, a choice or a color its normal value, when it is a setting. Others have none that is known.
 *
 * The search button and the one that adds a row count when they are let go of by themselves, as they may also be
 * one of the open combo.
 *
 * L3 goes from a row that a search found, or one on quick access, to its own place in the menu.
 *
 * Going back into the submenu that was left last finds the cursor where it was, at every level.
 * Choosing another submenu forgets that.
 *
 * With categories, the first page is a list that stays beside the menu. The menu shows the page of one of its submenus,
 * and L1 and R1 go to the page before and after it. Circle closes the menu from there.
 */
class Navigation {
  public:
    /* A page on the way to the one that is shown. */
    struct Level {
        const Page *page = nullptr;
        int32_t cursor = 0;     /* a row of the page */
        int32_t scroll = 0;     /* the first place in sight: see RowOrder */
        int32_t openedFrom = 0; /* the row on the page before it */
        RowPath path;           /* also of a page that was opened from a row in another place */
        bool hasPath = false;   /* not for one that no row leads to, such as what a search found */
        bool isSteady = false;  /* it has the same rows each time, and so have those before it */
        PinnedRows pinned;

        [[nodiscard]] RowOrder order() const { return {*page, pinned}; }
    };

    constexpr Navigation() = default;
    Navigation(const Page &firstPage, int32_t visibleRows, uint32_t openCombo);

    static constexpr float usualFrame = 1.0F / 30.0F; /* seconds */

    /* Applies one frame of input. `seconds` is how long the frame took. */
    NavigationEvents update(const Input &input, float seconds = usualFrame);

    /* Opens the menu where it was, like the open combo. */
    void open();

    /* A question is over with that. */
    void close();

    /* Opens the menu as if the user chose these rows, from the first page on. */
    void openAt(List<const int32_t> rows);

    /* Goes to the row under the cursor in its own place, for one of a page with rows of others. From there, Circle
     * leads through the pages above it. Returns false when the menu no longer has it. */
    bool goToOrigin();

    /* Shows a page on top of the others. The one that is shown already starts again at its first row. */
    void show(const Page &page);

    /* The same for a window with the cursor on this row. It also opens the menu, until endWindow(). */
    void showWindow(const Page &page, int32_t row);

    /* Goes back from the window, if it is still shown. Returns whether that closed the menu. */
    bool endWindow(const Page &page);

    /* Fills the page on the screen again, after something else changed what is on it. */
    void reload();

    /* Like Circle, but does not close the menu. */
    void goBack();

    /* Goes to the page before this one, if this one or a page that was opened from it is shown. */
    void leave(const Page &page);

    /* 0 for none. */
    void setSearchButton(uint32_t button) { searchButton_ = button; }
    void setAddButton(uint32_t button) { addButton_ = button; }
    void setTyping(bool possible) { canType_ = possible; }
    void setCategories(bool shown) { wantsCategories_ = shown; }
    void setOpenCombo(uint32_t buttons) { openCombo_ = buttons; }

    /* While all of these are held, the open combo does nothing. 0 for none. */
    void setHotkeyGuard(uint32_t buttons) { hotkeyGuard_ = buttons; }

    void setVisibleRows(const VisibleRows &rows) { visibleRows_ = rows; }

    [[nodiscard]] bool isOpen() const { return isOpen_; }

    /* Whether there is only the window, and the pages before it are not in use. */
    [[nodiscard]] bool isOpenForWindow() const { return isOpenForWindow_; }

    [[nodiscard]] uint32_t openCombo() const { return openCombo_; }

    /* Of the page that is shown. */
    [[nodiscard]] int32_t visibleRows() const;

    /* For how many seconds the player has been going up or down without letting go. */
    [[nodiscard]] float secondsHeld() const {
        return held_[Up].seconds() > 0.0F ? held_[Up].seconds() : held_[Down].seconds();
    }

    /* Until a held direction goes on, or 0 without one. */
    [[nodiscard]] float secondsToNextStep() const;

    /* Of the first page. */
    [[nodiscard]] int32_t firstPageRows() const { return clamp(levels_[0].order().size(), 1, visibleRows_.usual); }

    [[nodiscard]] uint32_t searchButton() const { return searchButton_; }
    [[nodiscard]] uint32_t addButton() const { return addButton_; }
    [[nodiscard]] bool hasTyping() const { return canType_; }
    [[nodiscard]] bool isOnFirstPage() const { return depth_ <= (categories() ? 2 : 1); }

    /* The first page while it is beside the menu, with the cursor on the category that is shown, or nullptr. */
    [[nodiscard]] const Level *categories() const {
        return wantsCategories_ && depth_ > 1 && !top().page->isWindow ? levels_ : nullptr;
    }

    /* All that the game does not see while the menu is open. */
    [[nodiscard]] uint32_t usedButtons() const;

    /* Whether Square does something with the row under the cursor. */
    [[nodiscard]] bool canReset() const;

    /* Whether L3 goes to the own place of the row under the cursor. */
    [[nodiscard]] bool canGoToOrigin() const;

    /* The row under the cursor in its own place, or empty when it cannot be found again later. This may open other
     * pages: see ShownRows. */
    [[nodiscard]] RowPath selectedPath() const;

    /* Where a search starts: from the page of a category, and from quick access, it goes through the whole menu. */
    [[nodiscard]] const Page &searchedPage() const;

    /* The page that is shown. */
    [[nodiscard]] const Level &top() const { return levels_[depth_ - 1]; }

    /* From the first page to the one that is shown. */
    [[nodiscard]] List<const Level> levels() const { return {levels_, depth_}; }

  private:
    enum Direction : uint8_t { Up, Down, Left, Right, DirectionCount };

    static constexpr int32_t mostLevels = 10;

    [[nodiscard]] Level &current() { return levels_[depth_ - 1]; }

    bool move(const Input &input, Direction direction, float seconds);
    int32_t stepsAside(const Input &input, const Item &item, float seconds);
    void change(const Input &input, const Item &item, int32_t steps, NavigationEvents &events);
    void cancelTaps();
    void releaseDirections();
    void refreshPage();
    void comeBack();
    void finishFrame();
    void handlePage(const Input &input, NavigationEvents &events, float seconds);
    void activate(const Item &item, NavigationEvents &events);
    void enter(const Page &page);
    bool enterCategory(int32_t row, int32_t direction);
    bool changesCategory(const Input &input);

    bool isOpen_ = false;
    bool wasOpened_ = false;
    bool isOpenForWindow_ = false; /* and closes with it */
    bool wantsCategories_ = false;
    bool canType_ = false;
    uint32_t openCombo_ = 0;
    VisibleRows visibleRows_;
    int32_t depth_ = 1;
    Level levels_[mostLevels];
    HeldDirection held_[DirectionCount];
    bool isAtEnd_ = false; /* the value that was changed last */
    uint32_t searchButton_ = 0;
    uint32_t addButton_ = 0;
    uint32_t hotkeyGuard_ = 0;
    ButtonTap searchTap_;
    ButtonTap addTap_;
    ButtonTap originTap_;
};

/* Brings back the rows of the page on the screen, if they changed while this existed. */
class ShownRows {
  public:
    explicit ShownRows(const Navigation &navigation);
    ~ShownRows();
    ShownRows(const ShownRows &) = delete;
    ShownRows &operator=(const ShownRows &) = delete;

  private:
    const Navigation &navigation_;
    uint32_t before_;
};

/* Changes with the value of a row. Always 0 for one without. */
uint32_t hashOfValue(const Item &item);

/* Changes when a page has other rows, whatever their values are. */
uint32_t hashOfRows(const Page &page);

/* "On", "Off" or "Partial". */
const char *nameOf(SwitchState state);

/* The text on the right of an item's row: its value, or nothing. */
void writeItemValue(const Item &item, TextWriter &out);

/* Such as "God mode: On". */
void writeLabelAndValue(const Item &item, TextWriter &out);

/*
 * The next frame of the controller. `pressed` holds every button that went down since the
 * previous frame, including taps that were released again before this frame was sampled.
 */
Input nextInput(const Input &previous, uint32_t held, uint32_t pressed, Stick leftStick, Stick rightStick);

} // namespace ol
