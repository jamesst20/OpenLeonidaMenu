#pragma once

#include "common/entity_data.hpp"

#include "ol/ol.hpp"

/* What the game keeps about one of the people of its story, such as Jason. It knows whose body is theirs by three
 * links: the record names the body, and the body names the record twice. */
class StoryCharacter {
  public:
    /* Their records do not go by the hash of their names. */
    static constexpr uint32_t jason = 0x072b3ff4;
    static constexpr uint32_t lucia = 0xd058819f;

    constexpr StoryCharacter() = default;

    static constexpr bool isMain(uint32_t name) { return name == jason || name == lucia; }

    static StoryCharacter named(uint32_t name);
    static StoryCharacter of(const ol::Person &person); /* or an empty one */

    /* Whether the record is there and looks as it always does. */
    explicit operator bool() const;
    friend constexpr bool operator==(const StoryCharacter &a, const StoryCharacter &b) = default;

    [[nodiscard]] uint32_t name() const;
    [[nodiscard]] bool hasBody() const;
    [[nodiscard]] bool names(const ol::Person &person) const;  /* by the link of the record */
    [[nodiscard]] bool isBody(const ol::Person &person) const; /* by all three links */

    /* What the game makes the body from the next time. A model of its own comes before the usual set of them. */
    struct Source {
        uint64_t model = 0;
        uint32_t set = 0;

        friend constexpr bool operator==(const Source &a, const Source &b) = default;
    };
    [[nodiscard]] Source source() const;
    [[nodiscard]] bool setModel(uint64_t model) const;
    [[nodiscard]] bool setSource(const Source &source) const;

    /* The models by their places in the game's list. */
    struct Making {
        uint32_t model = 0;
        uint32_t nextModel = 0;
        uint32_t body = 0;
    };
    [[nodiscard]] Making making() const;

    /* The game keeps the model that it began with, until this. Returns false when that did not work. */
    [[nodiscard]] bool useNextModel() const;
    void askForBody() const;               /* when it is missing */
    [[nodiscard]] ol::Person body() const; /* or an empty one */

    static constexpr auto needs =
        ol::listOf<menu::addresses::storyCharacters, menu::addresses::storyCharacterPool, menu::addresses::storyLink,
                   menu::addresses::storyModelRefresh, menu::addresses::storyModelUse, menu::addresses::storyBodyAsk,
                   menu::addresses::personPool, menu::addresses::personParts, menu::natives::storyCharacterModel,
                   ol::addresses::entityHandle, ol::values::entityId>;

  private:
    explicit constexpr StoryCharacter(uintptr_t record) : record_(record) {}

    [[nodiscard]] uintptr_t definition() const;
    [[nodiscard]] uintptr_t spawner() const;
    [[nodiscard]] uint32_t bodyNumber() const;

    uintptr_t record_ = 0;
};
