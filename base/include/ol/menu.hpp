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

enum class ItemKind : uint8_t { Section, Action, Toggle, Number, Decimal, Choice, Submenu, Info };

/* A row on a page. Make one with Toggle, Number and the others below, then add to it what it needs. */
class Item {
  public:
    using WriteText = void (*)(TextWriter &out);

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

    /* Says what it does, in a sentence that is shown under the menu while the item is selected. It has room for two
     * lines, about 90 characters. */
    [[nodiscard]] constexpr Item about(const char *explanation) const {
        Item item = *this;
        item.explanation_ = explanation;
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

    /* The same item with another label. */
    [[nodiscard]] constexpr Item named(const char *label) const {
        Item item = *this;
        item.label_ = label;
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

    [[nodiscard]] constexpr const char *label() const { return label_; }

    /* What about() got, or nullptr. */
    [[nodiscard]] constexpr const char *explanation() const { return explanation_; }

    [[nodiscard]] constexpr ItemKind kind() const { return kind_; }
    [[nodiscard]] constexpr bool showsPosition() const { return showsPosition_; }

    template <typename T> [[nodiscard]] const T &context() const { return *static_cast<const T *>(context_); }

    /* The icon for the current value. */
    [[nodiscard]] Icon currentIcon() const;

    /* False for one that the running game version has no offsets for. */
    [[nodiscard]] bool isAvailable() const { return areKnown(needs_); }

    /* What it holds, for the kinds that have it. */
    [[nodiscard]] constexpr const ItemFunction &action() const { return action_; }
    [[nodiscard]] constexpr bool &toggle() const { return *toggle_; }
    [[nodiscard]] constexpr const NumberValue &number() const { return number_; }
    [[nodiscard]] constexpr const DecimalValue &decimal() const { return decimal_; }
    [[nodiscard]] constexpr const ChoiceValue &choice() const { return choice_; }
    [[nodiscard]] constexpr const Page &page() const { return *page_; }
    [[nodiscard]] constexpr WriteText text() const { return text_; }
    [[nodiscard]] constexpr const ItemFunction &changeFunction() const { return onChange_; }
    [[nodiscard]] constexpr const ItemFunction &confirmFunction() const { return onConfirm_; }

  protected:
    constexpr Item(const char *label, ItemKind kind) : label_(label), kind_(kind) {}
    constexpr Item(const char *label, ItemFunction run) : label_(label), kind_(ItemKind::Action), action_(run) {}
    constexpr Item(const char *label, bool *value) : label_(label), kind_(ItemKind::Toggle), toggle_(value) {}
    constexpr Item(const char *label, NumberValue value) : label_(label), kind_(ItemKind::Number), number_(value) {}
    constexpr Item(const char *label, DecimalValue value) : label_(label), kind_(ItemKind::Decimal), decimal_(value) {}
    constexpr Item(const char *label, ChoiceValue value) : label_(label), kind_(ItemKind::Choice), choice_(value) {}
    constexpr Item(const char *label, const Page *page) : label_(label), kind_(ItemKind::Submenu), page_(page) {}
    constexpr Item(const char *label, WriteText text) : label_(label), kind_(ItemKind::Info), text_(text) {}

  private:
    const char *label_ = "";
    const char *explanation_ = nullptr;
    ItemKind kind_ = ItemKind::Section;
    bool showsPosition_ = true;
    Icon icon_;
    ItemFunction onChange_;
    ItemFunction onConfirm_;
    const void *context_ = nullptr;
    const OffsetId *needs_ = nullptr;
    union {
        ItemFunction action_ = {};
        bool *toggle_;
        NumberValue number_;
        DecimalValue decimal_;
        ChoiceValue choice_;
        const Page *page_;
        WriteText text_;
    };
};

/* A heading above the items that follow it. */
struct Section : Item {
    explicit constexpr Section(const char *label) : Item(label, ItemKind::Section) {}
};

/* Runs a function. */
struct Action : Item {
    constexpr Action(const char *label, ItemFunction run) : Item(label, run) {}
};

/* Turns a bool on and off. */
struct Toggle : Item {
    constexpr Toggle(const char *label, bool &value) : Item(label, &value) {}
};

/* Changes a number within a range. The unit is shown after it. */
struct Number : Item {
    constexpr Number(const char *label, int32_t &value, const IntRange &range, const char *unit = "")
        : Item(label, NumberValue{.value = &value, .range = &range, .unit = unit}) {}
    constexpr Number(const char *label, float &value, const FloatRange &range, const char *unit = "")
        : Item(label, DecimalValue{.value = &value, .range = &range, .unit = unit}) {}
};

/* Picks one name from a list that ends with nullptr, and stores its index. */
struct Choice : Item {
    constexpr Choice(const char *label, int32_t &index, Names names)
        : Item(label, ChoiceValue{.index = &index, .names = names}) {}
};

/* Opens another page. */
struct Submenu : Item {
    constexpr Submenu(const char *label, const Page &page) : Item(label, &page) {}
};

/* Shows a text that a function writes: Info("Version", [](TextWriter &out) { out.append(version::menu); }) */
struct Info : Item {
    constexpr Info(const char *label, WriteText write) : Item(label, write) {}
};

/* One of the game's textures. */
struct Texture {
    uint64_t name = 0;   /* 0 for none */
    bool square = false; /* or else twice as wide as high */
};

/* What Square does with the rows of a page. */
struct SquareAction {
    void (*use)(const Item &item);
    const char *(*name)(const Item &item); /* what the menu calls it for this row, or nullptr when it does nothing */
};

/* For a list that changes while the game runs, make the page and its items non-const and update them
 * in `opened`; the cursor stays within the new count. */
struct Page {
    const char *title = "";
    List<const Item> items;

    /* Called before the page is shown, or nullptr. */
    void (*opened)(const Page &page) = nullptr;

    /* The picture to show beside the menu while an item is selected. nullptr for a page without
     * pictures. */
    Texture (*picture)(const Item &item) = nullptr;

    /* What Square does with a row that is not a setting, or nullptr for nothing. It does not work on a row that a
     * search found. */
    const SquareAction *square = nullptr;

    /* For a page that `opened` fills with the same rows each time, such as those of a catalog. A search on a page above
     * it then finds them too, and calls `opened` again before one of them is used. */
    bool keepsRows = false;

    /* For a page with the same rows each time, on which `opened` only looks up their values. They can go on the quick
     * wheel, which calls `opened` first, and a search on a page above it finds them. */
    bool hasFixedRows = false;

    /* Writes a short text beside its name in the list of categories. */
    void (*note)(TextWriter &out) = nullptr;
};

bool isMenuOpen();

/* The row under the cursor, for a page that shows in the world what its rows stand for. nullptr while the menu is
 * closed. */
const Item *selectedItem();

} // namespace ol
