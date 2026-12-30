#pragma once

#include "common/arranged.hpp"
#include "common/locked_choice.hpp"
#include "common/screen_box.hpp"

#include "ol/ol.hpp"

/*
 * Whom the rows of a page are about. The page starts with whoRows, and says so when it opens:
 *
 *     Page looksPage = {.title = "Looks", .opened = [](const Page &page) { who::open(page, mayBeDressed); }};
 *
 * It is about the player at first and again once the menu leaves the page. In between, on the page and those below it,
 * the chosen ones stay the same and have a mark in the world.
 */
extern const Rows whoRows;
extern const ol::Feature whoFeature;

namespace who {

using People = FixedList<ol::Person, LockedChoice::most>;

/* `mayBeChosen` tells whom the page works on. */
void open(const ol::Page &page, bool (*mayBeChosen)(const ol::Person &person));

/* Whether it is about the player. Always while the menu is closed or on another page, so that a hotkey is not about
 * somebody who was chosen long ago. */
bool isPlayer();
bool isOthers();

/* Those who are chosen, the nearest first. Empty when it is about the player. */
People others();

/* The one whom a list shows, which may be the player or nobody. */
ol::Person first();

/* Whether it is about others, but none of them are here. */
extern bool isNobody;

/* A row that is only there for the player, or only for others. */
constexpr ol::Item forPlayer(const ol::Item &item) {
    return item.shownWhile(isPlayer);
}
constexpr ol::Item forOthers(const ol::Item &item) {
    return item.shownWhile(isOthers).disabledWhile(isNobody, "Nobody is chosen");
}
constexpr ol::Item forEverybody(const ol::Item &item) {
    return item.disabledWhile(isNobody, "Nobody is chosen");
}

inline constexpr auto needed = ol::listOf<ol::nearbyNeeds, screenBoxNeeds, menu::natives::pedGroup>;

} // namespace who
