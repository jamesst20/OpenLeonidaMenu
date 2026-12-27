#pragma once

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
    bool searched = false;       /* the user wants to search on the page */
    bool wheeled = false;        /* the user wants the row on the quick wheel, or off it */
    bool picked = false;         /* Cross on a row while rows are picked, which did nothing with it */
    const Item *typed = nullptr; /* the number that the user wants to type */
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

/* A button that counts when it is let go of soon and by itself, as it may also be one of a combination. */
class ButtonTap {
  public:
    /* Call it every frame. Returns true once for each tap. */
    bool update(const Input &input, uint32_t button);
    void cancel() { frames_ = 0; }

  private:
    int32_t frames_ = 0; /* that it may still be held */
};

/*
 * Moving through the pages.
 *
 * Up/Down move the cursor (wrapping, past headings), Left/Right change a value, Cross activates,
 * Circle goes back and closes the menu from the first page. The open combo toggles the menu; while
 * it fires, no other control is applied in the same frame. Held directions repeat after a short
 * delay, and faster after two and four seconds at 30 frames per second. Then the cursor stops at the
 * end of the page instead of wrapping.
 *
 * Cross on a number asks for a new one, when the console's keyboard can be used.
 *
 * Square gives a number or a choice its normal value, when it is a setting. Others have none that is known.
 *
 * The search button and the one for the quick wheel count when they are let go of by themselves, as they may also be
 * one of the open combo.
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
        int32_t cursor = 0;
        int32_t scroll = 0;
        int32_t openedFrom = 0; /* the row on the page before it */
    };

    constexpr Navigation() = default;
    Navigation(const Page &firstPage, int32_t visibleRows, uint32_t openCombo);

    /* Applies one frame of input. */
    NavigationEvents update(const Input &input);

    void close() { isOpen_ = false; }

    /* Opens the menu as if the user chose these rows, from the first page on. */
    void openAt(List<const int32_t> rows);

    /* Shows a page on top of the others. The one that is shown already starts again at its first row. */
    void show(const Page &page);

    /* 0 for none. */
    void setSearchButton(uint32_t button) { searchButton_ = button; }
    void setWheelButton(uint32_t button) { wheelButton_ = button; }
    void setTyping(bool possible) { canType_ = possible; }
    void setCategories(bool shown) { wantsCategories_ = shown; }

    /* While this is on, Cross only opens pages. */
    void setPicking(bool on) { isPicking_ = on; }
    [[nodiscard]] bool isPicking() const { return isPicking_; }

    void setOpenCombo(uint32_t buttons) { openCombo_ = buttons; }

    /* Of a page, and of one that is beside the categories. */
    void setVisibleRows(int32_t rows, int32_t rowsBeside) {
        visibleRows_ = rows;
        rowsBeside_ = rowsBeside;
    }

    [[nodiscard]] bool isOpen() const { return isOpen_; }
    [[nodiscard]] uint32_t openCombo() const { return openCombo_; }

    /* Of the page that is shown. */
    [[nodiscard]] int32_t visibleRows() const { return categories() ? rowsBeside_ : visibleRows_; }

    /* Of the first page. */
    [[nodiscard]] int32_t firstPageRows() const { return clamp(levels_[0].page->items.size(), 1, visibleRows_); }

    [[nodiscard]] uint32_t searchButton() const { return searchButton_; }
    [[nodiscard]] uint32_t wheelButton() const { return wheelButton_; }
    [[nodiscard]] bool hasTyping() const { return canType_; }
    [[nodiscard]] bool isOnFirstPage() const { return depth_ <= (categories() ? 2 : 1); }

    /* The first page while it is beside the menu, with the cursor on the category that is shown, or nullptr. */
    [[nodiscard]] const Level *categories() const { return wantsCategories_ && depth_ > 1 ? levels_ : nullptr; }

    /* All that the game does not see while the menu is open. */
    [[nodiscard]] uint32_t usedButtons() const;

    /* Whether Square does something with the row under the cursor. */
    [[nodiscard]] bool canReset() const;

    /* Where a search starts: from the page of a category it goes through the whole menu. */
    [[nodiscard]] const Page &searchedPage() const { return isOnFirstPage() ? *levels_[0].page : *top().page; }

    /* The page that is shown. */
    [[nodiscard]] const Level &top() const { return levels_[depth_ - 1]; }

  private:
    enum Direction : uint8_t { Up, Down, Left, Right, DirectionCount };

    static constexpr int32_t mostLevels = 10;

    [[nodiscard]] Level &current() { return levels_[depth_ - 1]; }

    bool fires(const Input &input, Direction direction);
    bool move(const Input &input, Direction direction, int32_t step);
    void cancelTaps();
    void releaseDirections();
    void refreshPage() const;
    void finishFrame();
    void handlePage(const Input &input, NavigationEvents &events);
    void activate(const Item &item, NavigationEvents &events);
    void enter(const Page &page);
    bool enterCategory(int32_t row, int32_t direction);
    bool changesCategory(const Input &input);

    bool isOpen_ = false;
    bool wantsCategories_ = false;
    bool canType_ = false;
    bool isPicking_ = false;
    uint32_t openCombo_ = 0;
    int32_t visibleRows_ = 1;
    int32_t rowsBeside_ = 1;
    int32_t depth_ = 1;
    Level levels_[mostLevels];
    uint16_t heldFrames_[DirectionCount] = {};
    uint32_t searchButton_ = 0;
    uint32_t wheelButton_ = 0;
    ButtonTap searchTap_;
    ButtonTap wheelTap_;
};

/* The place of an item among the page's items, from 1 and without the headings. With the last index
 * this is their number. */
int32_t pagePosition(const Page &page, int32_t index);

/* The text on the right of an item's row: its value, or nothing. */
void writeItemValue(const Item &item, TextWriter &out);

/*
 * The next frame of the controller. `pressed` holds every button that went down since the
 * previous frame, including taps that were released again before this frame was sampled.
 */
Input nextInput(const Input &previous, uint32_t held, uint32_t pressed, Stick leftStick, Stick rightStick);

} // namespace ol
