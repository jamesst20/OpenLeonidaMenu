#pragma once

#include "ol/offsets.hpp"
#include "ol/text.hpp"
#include "ol/types.hpp"

/*
 * Pages and the items on them.
 *
 *     const Item items[] = {
 *         Section("Health"),
 *         Toggle("God mode", godMode),
 *         Number("Run speed", runSpeed, runSpeedRange, "%"),
 *         Action("Full heal", heal).needs(needs<menu::natives::setHealth>),
 *         Submenu("Vehicle", vehiclePage).icon(icons::car),
 *     };
 *     const Page playerPage = {.title = "Player", .items = items};
 *
 * All of it is worked out by the compiler, so items cost nothing when the menu starts.
 */

namespace ol {

class Item;
struct Page;

/* Something an item does. A function or a lambda without captures, which may ask for the item. */
class ItemFunction {
  public:
    using Plain = void (*)();
    using WithItem = void (*)(const Item &item);

    constexpr ItemFunction() = default;
    explicit(false) constexpr ItemFunction(decltype(nullptr) /*none*/) {}

    template <typename Function>
        requires requires(Function function) { static_cast<Plain>(function); }
    explicit(false) constexpr ItemFunction(Function function) : plain_(function) {}

    template <typename Function>
        requires requires(Function function) { static_cast<WithItem>(function); }
    explicit(false) constexpr ItemFunction(Function function) : withItem_(function) {}

    explicit constexpr operator bool() const { return plain_ || withItem_; }

    void operator()(const Item &item) const {
        if (plain_) {
            plain_();
        } else if (withItem_) {
            withItem_(item);
        }
    }

  private:
    Plain plain_ = nullptr;
    WithItem withItem_ = nullptr;
};

/* How an icon looks. */
struct Icon {
    uint32_t texture = 0; /* one of icons:: */
    uint32_t color = 0;   /* 0xRRGGBB, or 0 for its own */
    uint32_t back = 0;    /* another texture to draw behind it, such as a round badge, or 0 */
};

/* What a switch shows. Only a ToggleGroup can be partly on. */
enum class SwitchState : uint8_t { Off, Partial, On };

enum class ItemKind : uint8_t {
    Section,
    Note,
    Action,
    Toggle,
    ToggleGroup,
    Number,
    Decimal,
    Choice,
    Submenu,
    Info,
    Color,
};

/* Writes a text for an item. A function or a lambda without captures, which may ask for the item. */
class TextFunction {
  public:
    using Plain = void (*)(TextWriter &out);
    using WithItem = void (*)(TextWriter &out, const Item &item);

    constexpr TextFunction() = default;

    template <typename Function>
        requires requires(Function function) { static_cast<Plain>(function); }
    explicit(false) constexpr TextFunction(Function function) : plain_(function) {}

    template <typename Function>
        requires requires(Function function) { static_cast<WithItem>(function); }
    explicit(false) constexpr TextFunction(Function function) : withItem_(function) {}

    explicit constexpr operator bool() const { return plain_ || withItem_; }

    void operator()(TextWriter &out, const Item &item) const {
        if (plain_) {
            plain_(out);
        } else if (withItem_) {
            withItem_(out, item);
        }
    }

    friend constexpr bool operator==(const TextFunction &a, const TextFunction &b) = default;

  private:
    Plain plain_ = nullptr;
    WithItem withItem_ = nullptr;
};

/* A row on a page. Make one with Toggle, Number and the others below, then add to it what it needs. */
class Item {
  public:
    using WriteText = void (*)(TextWriter &out);
    using ReadColor = uint32_t (*)(const Item &item);
    using IsShown = bool (*)();
    using IsThere = bool (*)(const Item &item);
    using IsChecked = bool (*)(const Item &item);
    using HasDot = bool (*)(const Item &item);
    using WhyNot = const char *(*)();
    using Switches = List<bool *const>;

    struct NumberValue {
        int32_t *value;
        const IntRange *range;
        const char *unit;
    };

    struct DecimalValue {
        float *value;
        const FloatRange *range;
        const char *unit;
    };

    struct ChoiceValue {
        int32_t *index;
        Names names;
        const Icon *icons = nullptr; /* one for each name, or nullptr */
    };

    constexpr Item() = default;

    /* `texture` is one of icons::, and `back` another one to draw behind it. */
    [[nodiscard]] constexpr Item icon(uint32_t texture, uint32_t color = 0, uint32_t back = 0) const {
        Item item = *this;
        item.icon_ = {.texture = texture, .color = color, .back = back};
        return item;
    }

    /* For a choice whose icon depends on its value: one for each name. */
    [[nodiscard]] constexpr Item icons(const Icon *list) const {
        Item item = *this;
        if (kind_ == ItemKind::Choice) {
            item.choice_.icons = list;
        }
        return item;
    }

    /* Puts a green check mark in the place of its icon while the function says yes, such as for what the player already
     * has. It is only asked for rows in sight, but in every frame. */
    [[nodiscard]] constexpr Item checkedWhile(IsChecked function) const {
        Item item = *this;
        item.isChecked_ = function;
        return item;
    }

    /* Puts a dot at its right end, before the control, while the function says yes: for something new that the player
     * should look at, and for the rows that lead there. It is only asked for rows in sight, but in every frame. */
    [[nodiscard]] constexpr Item dotWhile(HasDot function) const {
        Item item = *this;
        item.hasDot_ = function;
        return item;
    }

    /* Shows a sample of a color on the row, 0xRRGGBB. */
    [[nodiscard]] constexpr Item color(uint32_t sample) const {
        Item item = *this;
        item.color_ = sample;
        item.readColor_ = nullptr;
        return item;
    }

    /* The same for a color that depends on the value or the context. The function returns noColor for no sample. It is
     * only asked for rows in sight, but in every frame. */
    template <typename Function>
        requires requires(Function function) { static_cast<ReadColor>(function); }
    [[nodiscard]] constexpr Item color(Function function) const {
        Item item = *this;
        item.readColor_ = function;
        return item;
    }

    /* Says what it does, in a sentence that is shown under the menu while the item is selected. It has room for two
     * lines, about 90 characters. */
    [[nodiscard]] constexpr Item about(RowText explanation) const {
        Item item = *this;
        item.explanation_ = explanation.text();
        item.explanationKind_ = explanation.kind();
        return item;
    }

    /* For a choice between numbers, which "2 / 5" after it would only confuse. */
    [[nodiscard]] constexpr Item withoutPosition() const {
        Item item = *this;
        item.showsPosition_ = false;
        return item;
    }

    /* Called after the user changes the value. */
    [[nodiscard]] constexpr Item onChange(ItemFunction function) const {
        Item item = *this;
        item.onChange_ = function;
        return item;
    }

    /* Called when the user presses Cross on a value. Cross then does not change it, so the item can both pick a value
     * and use it. */
    [[nodiscard]] constexpr Item onConfirm(ItemFunction function) const {
        Item item = *this;
        item.onConfirm_ = function;
        return item;
    }

    /* For a submenu: a short text beside its arrow, such as what is chosen on its page. For a number or a color: a text
     * in place of it and its unit, such as "Off" for 0. `write` is only called for rows in sight, but in every frame.
     */
    [[nodiscard]] constexpr Item shows(TextFunction write) const {
        Item item = *this;
        item.shown_ = write;
        return item;
    }

    /* The same item with another label. */
    [[nodiscard]] constexpr Item named(RowText label) const {
        Item item = *this;
        item.label_ = label.text();
        item.labelKind_ = label.kind();
        return item;
    }

    /* What other programs call the item, instead of a name made from its label. For a label that is in the player's
     * language, that another row of the page has too, or that was changed. */
    [[nodiscard]] constexpr Item id(const char *name) const {
        Item item = *this;
        item.id_ = name;
        return item;
    }

    /* More words that a search finds the item by, which its label does not show: .foundBy("Karin"). When the player
     * types one of them in full, the rows that have such words come first. */
    [[nodiscard]] constexpr Item foundBy(const char *words) const {
        Item item = *this;
        item.searchWords_ = words;
        return item;
    }

    /* For an item that uses what is chosen on its page, such as a slot. The player who adds it to something (see
     * shortcuts.hpp) gets another one in its place, which stays with what is chosen now. `write` writes the way there
     * from the item's page, such as "all_slots/slot_3". */
    [[nodiscard]] constexpr Item addedAs(TextFunction write) const {
        Item item = *this;
        item.addedAs_ = write;
        return item;
    }

    /* For an item that does the same as another one in its own place, such as what was used last from a list. A search
     * only finds that one, and the player adds it in place of this. `write` writes the way there, as for addedAs(). */
    [[nodiscard]] constexpr Item copyOf(TextFunction write) const {
        Item item = addedAs(write);
        item.isCopy_ = true;
        return item;
    }

    /* Something for the item's own functions, which get it back with context<T>(). */
    [[nodiscard]] constexpr Item with(const void *context) const {
        Item item = *this;
        item.context_ = context;
        return item;
    }

    /* Greys the item out in game versions without these: .needs(ol::needs<menu::natives::setHealth>) */
    [[nodiscard]] constexpr Item needs(const OffsetId *list) const {
        Item item = *this;
        item.needs_ = list;
        return item;
    }

    /* Disables the item while this switch is on, for one that would do nothing then. That is for the menu and for other
     * programs: a search and a hotkey still reach it. Who presses it is told the reason. */
    [[nodiscard]] constexpr Item disabledWhile(const bool &isOn, const char *reason = nullptr) const {
        Item item = *this;
        item.disabledWhile_ = &isOn;
        item.disabledReason_ = reason;
        return item;
    }

    /* The same with a function that returns the reason, or nullptr while the item can be used. For one that depends on
     * the game, or that has several reasons. It is asked in every frame, so it only returns what is known already. */
    template <typename Function>
        requires requires(Function function) { static_cast<WhyNot>(function); }
    [[nodiscard]] constexpr Item disabledFor(Function function) const {
        Item item = *this;
        item.whyNot_ = function;
        return item;
    }

    /* For a row that belongs to a switch above it: it is only shown while that is on, a step further to the right. A
     * search, a hotkey, a pin and other programs still reach it. */
    [[nodiscard]] constexpr Item partOf(const bool &isOn) const {
        Item item = *this;
        item.partOf_ = &isOn;
        return item;
    }

    /* The same for what is not a switch, such as one name of a choice. The function is asked in every frame. */
    template <typename Function>
        requires requires(Function function) { static_cast<IsShown>(function); }
    [[nodiscard]] constexpr Item partOf(Function function) const {
        Item item = *this;
        item.isShown_ = function;
        return item;
    }

    /* For a row that is only there some of the time, but belongs to no other row, so it stands where all others do. */
    template <typename Function>
        requires requires(Function function) { static_cast<IsShown>(function); }
    [[nodiscard]] constexpr Item shownWhile(Function function) const {
        Item item = *this;
        item.isShown_ = function;
        item.standsAlone_ = true;
        return item;
    }

    /* Leaves the row out while the function says no, such as for a slot with nothing in it. So a page can keep the same
     * rows whatever it has to show. The function is asked in every frame. A search leaves the row out too. */
    [[nodiscard]] constexpr Item thereWhile(IsThere function) const {
        Item item = *this;
        item.isThere_ = function;
        return item;
    }

    [[nodiscard]] constexpr const char *label() const { return label_; }

    /* A heading or a note, which the cursor goes past. */
    [[nodiscard]] constexpr bool isOnlyText() const { return kind_ == ItemKind::Section || kind_ == ItemKind::Note; }

    /* The same, with what is known about it. */
    [[nodiscard]] constexpr RowText labelText() const { return {label_, labelKind_}; }

    /* What about() got, or nullptr. */
    [[nodiscard]] constexpr const char *explanation() const { return explanation_; }
    [[nodiscard]] constexpr RowText explanationText() const { return {explanation_, explanationKind_}; }

    /* What id() got, or nullptr. */
    [[nodiscard]] constexpr const char *fixedId() const { return id_; }

    /* What foundBy() got, or nullptr. */
    [[nodiscard]] constexpr const char *searchWords() const { return searchWords_; }

    /* What addedAs() or copyOf() got, or nullptr. */
    [[nodiscard]] constexpr TextFunction addedItem() const { return addedAs_; }

    /* Whether copyOf() made it a copy. */
    [[nodiscard]] constexpr bool isCopy() const { return isCopy_; }

    /* What shows() got, or nullptr. */
    [[nodiscard]] constexpr TextFunction shownText() const { return shown_; }

    [[nodiscard]] constexpr ItemKind kind() const { return kind_; }
    [[nodiscard]] constexpr bool showsPosition() const { return showsPosition_; }

    template <typename T> [[nodiscard]] const T &context() const { return *static_cast<const T *>(context_); }

    /* Whether with() gave it something. */
    [[nodiscard]] constexpr bool hasContext() const { return context_ != nullptr; }

    /* The icon for the current value. */
    [[nodiscard]] Icon currentIcon() const;

    /* Whether it has an icon for some value or a check mark at times, and whether that has a color of its own. */
    [[nodiscard]] constexpr bool hasIcon() const {
        return icon_.texture != 0 || isChecked_ || (kind_ == ItemKind::Choice && choice_.icons);
    }
    [[nodiscard]] constexpr bool hasColoredIcon() const {
        return isChecked_ || (icon_.texture != 0 && icon_.color != 0);
    }

    /* What the function that dotWhile() got says. */
    [[nodiscard]] bool hasDot() const { return hasDot_ && hasDot_(*this); }

    /* The color of its sample, or noColor. */
    [[nodiscard]] uint32_t currentColor() const {
        if (readColor_) {
            return readColor_(*this);
        }
        return kind_ == ItemKind::Color ? *pickedColor_ : color_;
    }

    /* False for one that the running game version has no offsets for. */
    [[nodiscard]] bool isAvailable() const { return areKnown(needs_); }

    /* Whether the switch that disabledWhile() got is on, or disabledFor() has a reason. */
    [[nodiscard]] constexpr bool isDisabled() const {
        return (disabledWhile_ && *disabledWhile_) || (whyNot_ && whyNot_());
    }

    /* Whether partOf() made it a part of another row, and whether it is hidden now, for that, by shownWhile() or by
     * thereWhile(). */
    [[nodiscard]] constexpr bool isPart() const { return partOf_ || (isShown_ && !standsAlone_); }
    [[nodiscard]] constexpr bool isHidden() const {
        return (partOf_ && !*partOf_) || (isShown_ && !isShown_()) || !isThere();
    }

    /* What the function that thereWhile() got says. */
    [[nodiscard]] constexpr bool isThere() const { return !isThere_ || isThere_(*this); }

    /* What disabledWhile() got, or what the function of disabledFor() says now, or nullptr. */
    [[nodiscard]] constexpr const char *disabledReason() const { return whyNot_ ? whyNot_() : disabledReason_; }

    /* Whether the player can use it in the menu now. */
    [[nodiscard]] bool isUsable() const { return isAvailable() && !isDisabled(); }

    /* A Toggle or a ToggleGroup. The next two are for these. */
    [[nodiscard]] constexpr bool isSwitch() const {
        return kind_ == ItemKind::Toggle || kind_ == ItemKind::ToggleGroup;
    }

    [[nodiscard]] constexpr SwitchState switchState() const {
        if (kind_ == ItemKind::Toggle) {
            return *toggle_ ? SwitchState::On : SwitchState::Off;
        }
        int32_t on = 0;
        for (const bool *each : switches_) {
            on += *each ? 1 : 0;
        }
        if (on == 0) {
            return SwitchState::Off;
        }
        return on == switches_.size() ? SwitchState::On : SwitchState::Partial;
    }

    constexpr void switchTo(bool isOn) const {
        if (kind_ == ItemKind::Toggle) {
            *toggle_ = isOn;
            return;
        }
        for (bool *each : switches_) {
            *each = isOn;
        }
    }

    /* What it holds, for the kinds that have it. */
    [[nodiscard]] constexpr const ItemFunction &action() const { return action_; }
    [[nodiscard]] constexpr bool &toggle() const { return *toggle_; }
    [[nodiscard]] constexpr const Switches &switches() const { return switches_; }
    [[nodiscard]] constexpr const NumberValue &number() const { return number_; }
    [[nodiscard]] constexpr const DecimalValue &decimal() const { return decimal_; }
    [[nodiscard]] constexpr const ChoiceValue &choice() const { return choice_; }
    [[nodiscard]] constexpr const Page &page() const { return *page_; }
    [[nodiscard]] constexpr WriteText text() const { return text_; }
    [[nodiscard]] constexpr uint32_t &pickedColor() const { return *pickedColor_; }
    [[nodiscard]] constexpr const ItemFunction &changeFunction() const { return onChange_; }
    [[nodiscard]] constexpr const ItemFunction &confirmFunction() const { return onConfirm_; }

  protected:
    constexpr Item(RowText label, ItemKind kind) : label_(label.text()), labelKind_(label.kind()), kind_(kind) {}
    constexpr Item(RowText label, ItemFunction run)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Action), action_(run) {}
    constexpr Item(RowText label, bool *value)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Toggle), toggle_(value) {}
    constexpr Item(RowText label, Switches switches)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::ToggleGroup), switches_(switches) {}
    constexpr Item(RowText label, NumberValue value)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Number), number_(value) {}
    constexpr Item(RowText label, DecimalValue value)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Decimal), decimal_(value) {}
    constexpr Item(RowText label, ChoiceValue value)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Choice), choice_(value) {}
    constexpr Item(RowText label, const Page *page)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Submenu), page_(page) {}
    constexpr Item(RowText label, WriteText text)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Info), text_(text) {}
    constexpr Item(RowText label, uint32_t *color)
        : label_(label.text()), labelKind_(label.kind()), kind_(ItemKind::Color), pickedColor_(color) {}

  private:
    const char *label_ = "";
    const char *explanation_ = nullptr;
    const char *id_ = nullptr;
    const char *searchWords_ = nullptr;
    TextFunction addedAs_;
    TextFunction shown_;
    RowText::Kind labelKind_ = RowText::Kind::Menu;
    RowText::Kind explanationKind_ = RowText::Kind::Menu;
    ItemKind kind_ = ItemKind::Section;
    bool showsPosition_ = true;
    bool standsAlone_ = false;
    bool isCopy_ = false;
    uint32_t color_ = noColor;
    Icon icon_;
    ReadColor readColor_ = nullptr;
    ItemFunction onChange_;
    ItemFunction onConfirm_;
    const void *context_ = nullptr;
    const OffsetId *needs_ = nullptr;
    const bool *disabledWhile_ = nullptr;
    const char *disabledReason_ = nullptr;
    WhyNot whyNot_ = nullptr;
    const bool *partOf_ = nullptr;
    IsShown isShown_ = nullptr;
    IsThere isThere_ = nullptr;
    IsChecked isChecked_ = nullptr;
    HasDot hasDot_ = nullptr;
    union {
        ItemFunction action_ = {};
        bool *toggle_;
        Switches switches_;
        NumberValue number_;
        DecimalValue decimal_;
        ChoiceValue choice_;
        const Page *page_;
        WriteText text_;
        uint32_t *pickedColor_;
    };
};

/* A heading above the items that follow it. */
struct Section : Item {
    explicit constexpr Section(RowText label) : Item(label, ItemKind::Section) {}
};

/* A line of text about the row above it, which is always in sight. Several of them make a longer text. A line gets
 * smaller when it is too long, so about 60 characters are best. */
struct Note : Item {
    explicit constexpr Note(RowText text) : Item(text, ItemKind::Note) {}
};

/* Runs a function. */
struct Action : Item {
    constexpr Action(RowText label, ItemFunction run) : Item(label, run) {}
};

/* Turns a bool on and off. */
struct Toggle : Item {
    constexpr Toggle(RowText label, bool &value) : Item(label, &value) {}
};

/* One switch for several others, which have rows of their own. It is on when all of them are, off when none is, and
 * "Partial" in between. The player turns all of them on with it, or all of them off when all are on. Only its own
 * onChange() is called then, not theirs.
 *
 *     constexpr bool *const lamps[] = {&frontLamp, &rearLamp};
 *     ToggleGroup("All lamps", lamps),
 */
struct ToggleGroup : Item {
    constexpr ToggleGroup(RowText label, Switches switches) : Item(label, switches) {}
};

/* Changes a number within a range. The unit is shown after it. */
struct Number : Item {
    constexpr Number(RowText label, int32_t &value, const IntRange &range, const char *unit = "")
        : Item(label, NumberValue{.value = &value, .range = &range, .unit = unit}) {}
    constexpr Number(RowText label, float &value, const FloatRange &range, const char *unit = "")
        : Item(label, DecimalValue{.value = &value, .range = &range, .unit = unit}) {}
};

/* Picks one name from a list that ends with nullptr, and stores its index. For names that are not texts of the menu,
 * give it Names::asTheyAre(list). */
struct Choice : Item {
    constexpr Choice(RowText label, int32_t &index, Names names)
        : Item(label, ChoiceValue{.index = &index, .names = names}) {}
};

/* Opens another page. */
struct Submenu : Item {
    constexpr Submenu(RowText label, const Page &page) : Item(label, &page) {}
};

/* Shows a text that a function writes: Info("Version", [](TextWriter &out) { out.append(version::menu); }) */
struct Info : Item {
    constexpr Info(RowText label, WriteText write) : Item(label, write) {}
};

/* Any color, 0xRRGGBB, which the player picks in a panel beside the menu. The variable has each color on the way there
 * at once, and `onChange` is called for each. When the player cancels, or the game closes the menu, it gets the old one
 * back in the same way. */
struct ColorPicker : Item {
    constexpr ColorPicker(RowText label, uint32_t &color) : Item(label, &color) {}
};

/* One of the game's textures. */
struct Texture {
    uint64_t name = 0;     /* 0 for none */
    bool square = false;   /* or else twice as wide as high */
    bool ownShape = false; /* the one that the game's texture has, instead of these two */
};

/* What stands under the picture of an item. */
struct PictureFacts {
    static constexpr int32_t mostBars = 4;

    struct Bar {
        char label[48];
        char value[16];
        float fill; /* 0 to 1 */
    };

    int32_t barCount = 0;
    Bar bars[mostBars] = {};
    char caption[96] = {}; /* the last line, or empty for the title of the page. Write it with ShownWriter */

    /* Leaves it out when there is no more room. */
    void addBar(const char *label, const char *value, float fill);
};

/* For a list that changes while the game runs, make the page and its items non-const and update them
 * in `opened`; the cursor stays within the new count. */
struct Page {
    RowText title = "";
    List<const Item> items;

    /* Called before the page is shown, or nullptr. */
    void (*opened)(const Page &page) = nullptr;

    /* The picture to show beside the menu while an item is selected. nullptr for a page without
     * pictures. */
    Texture (*picture)(const Item &item) = nullptr;

    /* Writes what stands under that picture, in every frame, or nullptr. */
    void (*facts)(PictureFacts &out, const Item &item) = nullptr;

    /* For a page that `opened` fills with the same rows each time, such as those of a catalog. A search on a page above
     * it then finds them too, and calls `opened` again before one of them is used. */
    bool keepsRows = false;

    /* For a page with the same rows each time, on which `opened` only looks up their values. A search on a page above
     * it finds them. The player can only add rows to quick access and the like (see shortcuts.hpp) from pages with one
     * of these two, or without `opened`. */
    bool hasFixedRows = false;

    /* For a page that asks what to do with something. It is shown alone in the middle of the screen, and the game
     * nearly stands still meanwhile. */
    bool isWindow = false;

    /* Writes a short text beside its name, wherever a row leads to it. */
    void (*note)(TextWriter &out) = nullptr;

    /* For a title that is put together: writes it, in place of `title`. */
    void (*writeTitle)(TextWriter &out) = nullptr;

    /* For a page with rows of others, such as what a search found: the title of the page that a row is from. It tells
     * which section of a language file its texts are in. */
    const char *(*home)(const Item &item) = nullptr;
};

bool isMenuOpen();

/* Goes back to the page before this one, like Circle, for a page on which the player only picks something. */
void closePage();

/* The same for a page or any that was opened from it, such as the group of a catalog where the player picked an entry.
 * Does nothing while the menu is on other pages. */
void closePage(const Page &page);

/* Closes the menu, for a row after which the player needs the whole controller. */
void closeMenu();

/* The buttons that open the menu when all of them are held. */
uint32_t openMenuButtons();

/* The row under the cursor, for a page that shows in the world what its rows stand for. nullptr while the menu is
 * closed. */
const Item *selectedItem();

/* Whether the menu is open on this page, or on one that was opened from it. */
bool isPageOpen(const Page &page);

} // namespace ol
