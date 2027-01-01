#pragma once

#include "common/fixed_list.hpp"
#include "mods/json_reader.hpp"

/* The pages with settings that mods publish, as JSON. Those of scripts only know switches and buttons, but the text of
 * a button tells more: whether it is a heading, or goes through some numbers. Other mods have all kinds of rows. */

struct ModSetting {
    enum class Kind : uint8_t { Heading, Button, Switch, Steps, Number, Choice, Text };

    /* A number that each press of the button makes larger, until it starts again at the least one. */
    struct Steps {
        int32_t value = 0; /* that the mod has */
        int32_t shown = 0; /* for a row, which the player may change */
        ol::IntRange range = {};
        const char *unit = "";

        /* How often to press for that value, or -1 when it does not come. */
        [[nodiscard]] int32_t pressesTo(int32_t wanted) const;
    };

    Kind kind = Kind::Button;
    const char *page = ""; /* the id of the one that it is on */
    const char *id = "";
    const char *label = "";
    const char *about = "";
    bool isOfScript = true;      /* or of another mod, which takes any value */
    bool isOn = false;           /* for a switch */
    bool waitsForButton = false; /* the mod takes the next button that the player presses */
    uint32_t buttons = 0;        /* that it tells about, such as "D-Pad Left + RS / R3", or 0 */
    Steps steps;
    float number = 0.0F;
    ol::FloatRange range = {};
    int32_t chosen = 0;                 /* for a choice, the place in its names */
    const char *const *names = nullptr; /* ends with nullptr */

    /* What the mod gets for it, when it is not of a script. */
    [[nodiscard]] float value() const;
    void setValue(float value);
};

struct ModPage {
    const char *id = "";
    const char *title = "";
    const char *module = ""; /* the program file of the mod, or empty for a script */
    int32_t first = 0;       /* of its settings */
    int32_t count = 0;
};

class ModSettings {
  public:
    static constexpr int32_t mostPages = 32;
    static constexpr int32_t mostSettings = 320;
    static constexpr int32_t mostNames = 1024; /* of all choices */

    /* All texts stay in `json`, which is changed. Returns false when that is not what mods publish: then there are no
     * pages. */
    bool read(char *json);

    [[nodiscard]] ol::List<ModPage> pages() { return {pages_.begin(), pages_.size()}; }
    [[nodiscard]] ol::List<ModSetting> settingsOf(const ModPage &page) {
        return {settings_.begin() + page.first, page.count};
    }

    /* nullptr when it is not there. */
    [[nodiscard]] ModSetting *find(const char *pageId, const char *id);

  private:
    void readPages(JsonReader &json, bool areOfScripts);
    ModSetting readSetting(JsonReader &json, bool isOfScript);
    const char *const *readNames(JsonReader &json);
    void clear();

    FixedList<ModPage, mostPages> pages_;
    FixedList<ModSetting, mostSettings> settings_;
    FixedList<const char *, mostNames> names_;
};

/* The buttons in a text such as "D-Pad Left + RS / R3", or 0 when it has anything else. */
uint32_t buttonsIn(const char *text, size_t size);
