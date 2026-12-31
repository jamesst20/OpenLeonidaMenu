#pragma once

#include "common/near_list.hpp"

/*
 * What the rows of a page about the people, vehicles or objects nearby act on: one of them, which is marked in the
 * world while the page is open, or all of them.
 */
class NearbyPick {
  public:
    using Entities = NearEntities;

    explicit constexpr NearbyPick(ol::EntityKind kind) : kind_(kind) {}

    /* Takes the one that the Inspector Menu shows if it can, or else the nearest. */
    void open();

    /* The page to take another one from. */
    void openList(ol::Page &page);

    /* Call every frame, with the rows of its page. */
    void update(ol::List<const ol::Item> page);

    /* The nearest first. */
    [[nodiscard]] Entities chosen() const;

    /* Says so when there is nothing. */
    void each(void (*act)(const ol::Entity &entity)) const;

    [[nodiscard]] ol::Entity one() const { return one_; }

    /* Another one took its place in the world. */
    void follow(const ol::Entity &before, const ol::Entity &after) {
        if (one_ == before) {
            one_ = after;
        }
    }

    void write(ol::TextWriter &out) const;
    void forget() {
        one_ = {};
        around_.clear();
    }

  private:
    [[nodiscard]] Entities find() const;
    void chooseNearest();
    void mark() const;

    ol::EntityKind kind_;
    ol::Entity one_;
    Entities around_;     /* while the page is open */
    bool wasAll_ = false; /* when they were found, like the next one */
    int32_t radius_ = 0;
};

// NOLINTBEGIN(readability-redundant-parentheses): a false alarm about items in templates

/* The rows at the top, which are the same on all of these pages. */
namespace nearbyPick {

inline constexpr const char *amountNames[] = {"The marked one", "All nearby", nullptr};
inline constexpr ol::IntRange radiusRange = {.min = 10, .max = 100, .step = 10, .initial = 40};

extern int32_t amount;
extern int32_t radius;

inline bool isAll() {
    return amount != 0;
}

inline constexpr auto needed = ol::listOf<ol::nearbyNeeds, arrowNeeds, menu::addresses::entityAttachment>;

/* Only for all of them, as the row "Which one" shows who the marked one is. */
template <NearbyPick &pick>
inline constexpr ol::Item who = ol::Info("Marked", [](ol::TextWriter &out) { pick.write(out); })
                                    .shownWhile(isAll)
                                    .about("The arrows show you who or what; people on your side are left out");

inline constexpr ol::Item amountItem =
    ol::Choice("Use on", amount, amountNames)
        .needs(ol::needs<needed>)
        .about("The marked one or all; people on your side, such as bodyguards, are left out of all");

template <NearbyPick &pick> void openList(const ol::Page &page);

template <NearbyPick &pick> inline ol::Page listPage = {.title = "Which one", .opened = openList<pick>};

template <NearbyPick &pick> void openList(const ol::Page & /*page*/) {
    pick.openList(listPage<pick>);
}

template <NearbyPick &pick>
inline constexpr ol::Item placeItem = ol::Submenu("Which one", listPage<pick>)
                                          .shows([](ol::TextWriter &out) { pick.write(out); })
                                          .shownWhile([] { return !isAll(); })
                                          .needs(ol::needs<needed>)
                                          .about("The arrow in the world shows you who or what it is");

inline constexpr ol::Item radiusItem = ol::Number("How far", radius, radiusRange, " m")
                                           .needs(ol::needs<needed>)
                                           .about("Who or what is further away does not count");

/* An action for each of them. */
template <NearbyPick &pick, void (*act)(const ol::Entity &entity)>
constexpr ol::Item action(const char *label, const ol::OffsetId *needs) {
    return ol::Action(label, [] { pick.each(act); }).needs(needs);
}

} // namespace nearbyPick

/* What works on anything. */
namespace nearbyActs {

void explode(const ol::Entity &entity);
void setOnFire(const ol::Entity &entity);
void putOut(const ol::Entity &entity);
void remove(const ol::Entity &entity);

/* Call every frame while it is on. */
void floatInPlace(const ol::Entity &entity, bool on);
void spin(const ol::Entity &entity, bool on);
void pullToPlayer(const ol::Entity &entity, bool on);

void setInvisible(const ol::Entity &entity, bool on);
void setSeeThrough(const ol::Entity &entity, bool on);

/* Keeps it in place, also in the air. */
void hold(const ol::Entity &entity, bool on);

inline constexpr auto burnNeeds =
    ol::listOf<nearbyPick::needed, menu::natives::entityBurn, menu::natives::entityStopBurning>;
inline constexpr auto moveNeeds = ol::listOf<nearbyPick::needed, ol::Entity::velocityNeeds, ol::natives::entitySpin>;
inline constexpr auto seeThroughNeeds =
    ol::listOf<nearbyPick::needed, menu::natives::entitySetAlpha, menu::natives::entityResetAlpha>;

} // namespace nearbyActs

/* Something that stays on for the ones it was turned on for. In the menu it shows how it is for the marked one. */
class NearbySwitch {
  public:
    using Apply = void (*)(const ol::Entity &entity, bool on);

    static constexpr uint32_t everyFrame = 1;
    static constexpr uint32_t onlyOnce = 0;

    constexpr NearbySwitch(NearbyPick &pick, Apply apply, uint32_t framesBetween = 60)
        : pick_(pick), apply_(apply), framesBetween_(framesBetween) {}

    /* Call every frame. */
    static void updateAll(ol::List<NearbySwitch *const> switches);
    static void forgetAll(ol::List<NearbySwitch *const> switches);
    static void switchOffAll(ol::List<NearbySwitch *const> switches);

    template <NearbySwitch &self> static constexpr ol::Item item(const char *label, const ol::OffsetId *needs) {
        return ol::Toggle(label, self.isOn_).onChange([] { self.change(); }).needs(needs);
    }

  private:
    void change();
    void update();
    void forget();
    void switchOff();

    NearbyPick &pick_;
    Apply apply_;
    uint32_t framesBetween_;
    bool isOn_ = false;
    NearbyPick::Entities entities_;
};

// NOLINTEND(readability-redundant-parentheses)
