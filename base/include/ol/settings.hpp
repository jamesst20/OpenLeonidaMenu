#pragma once

#include "ol/types.hpp"

/*
 * Values that are kept in settings.ini. List them in a table and give it to the feature:
 *
 *     const Setting settings[] = {
 *         {"god_mode", godMode, false},
 *         {"run_speed", runSpeed, runSpeedRange},
 *         {"weather", weather, weatherNames, 0},
 *         {"paint", paintColor},
 *         {"lamp", lampColor, 0xFFD080},
 *         {"favourites", favourites},
 *         {"name", name},
 *     };
 *
 * They get their initial value, then the saved one, before the feature's `init` runs. A saved value
 * out of range is brought back into it. What the player changes in the menu is saved about a
 * second later, and what a feature changes while the menu is closed within some seconds.
 *
 * All features share one file, so keys must be unique.
 */

namespace ol {

class TextWriter;

/* How a choice is saved whose names are not always the same ones, so that its number would not do. `read` changes
 * nothing when the text is not a value. */
struct ChoiceText {
    void (*write)(TextWriter &out, int32_t index);
    void (*read)(const char *text, size_t length, int32_t &index);
};

class Setting {
  public:
    constexpr Setting(const char *key, bool &value, bool initial)
        : key_(key), kind_(Kind::Toggle), initial_(initial ? 1 : 0), toggle_(&value) {}

    constexpr Setting(const char *key, int32_t &value, const IntRange &range)
        : key_(key), kind_(Kind::Number), number_{.value = &value, .range = &range} {}

    constexpr Setting(const char *key, float &value, const FloatRange &range)
        : key_(key), kind_(Kind::Decimal), decimal_{.value = &value, .range = &range} {}

    constexpr Setting(const char *key, int32_t &index, Names names, int32_t initial)
        : key_(key), kind_(Kind::Choice), initial_(initial), choice_{.index = &index, .names = names} {}

    /* A choice that is the first one at first. */
    constexpr Setting(const char *key, int32_t &index, const ChoiceText &text)
        : key_(key), kind_(Kind::NamedChoice), named_{.index = &index, .text = &text} {}

    /* A color. Only one that is noColor at first can be that later on. */
    constexpr Setting(const char *key, uint32_t &color, uint32_t initial = noColor)
        : key_(key), kind_(Kind::Color), initial_(static_cast<int32_t>(initial)), color_(&color) {}

    /* An array of ids or other numbers, all 0 at first. The zeros at its end are not written to the file. */
    constexpr Setting(const char *key, List<uint32_t> numbers)
        : key_(key), kind_(Kind::Numbers), numbers_{.first = numbers.begin(), .size = numbers.size()} {}

    /* A text in an array, which is empty at first. Spaces at its ends are not kept. */
    template <size_t size>
    constexpr Setting(const char *key, char (&text)[size])
        : key_(key), kind_(Kind::Text), text_{.first = text, .size = size} {}

    [[nodiscard]] constexpr const char *key() const { return key_; }

    /* What a toggle turns on and off, or nullptr for the other kinds. */
    [[nodiscard]] constexpr bool *toggle() const { return kind_ == Kind::Toggle ? toggle_ : nullptr; }

    /* Whether it is a toggle that is on until the user changes it. */
    [[nodiscard]] constexpr bool isOnAtFirst() const { return kind_ == Kind::Toggle && initial_ != 0; }

    [[nodiscard]] constexpr bool canBeNoColor() const { return kind_ == Kind::Color && initialColor() == noColor; }

    /* Whether it keeps this variable. */
    [[nodiscard]] bool isFor(const void *value) const;

    /* Whether it has the value that `reset` gives it. */
    [[nodiscard]] bool isNormal() const;

    void reset() const;

    /* As text in the file. A text that is not a value changes nothing. */
    void write(TextWriter &out) const;
    void read(const char *text, size_t length) const;

  private:
    [[nodiscard]] constexpr uint32_t initialColor() const { return static_cast<uint32_t>(initial_); }

    enum class Kind : uint8_t { Toggle, Number, Decimal, Choice, NamedChoice, Color, Numbers, Text };

    const char *key_;
    Kind kind_;
    int32_t initial_ = 0; /* of a toggle, choice or color; the others have it in their range */
    union {
        bool *toggle_ = nullptr;
        struct {
            int32_t *value;
            const IntRange *range;
        } number_;
        struct {
            float *value;
            const FloatRange *range;
        } decimal_;
        struct {
            int32_t *index;
            Names names;
        } choice_;
        struct {
            int32_t *index;
            const ChoiceText *text;
        } named_;
        uint32_t *color_;
        struct {
            uint32_t *first;
            int32_t size;
        } numbers_;
        struct {
            char *first;
            size_t size;
        } text_;
    };
};

} // namespace ol
