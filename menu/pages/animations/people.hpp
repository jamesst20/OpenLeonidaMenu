#pragma once

#include "animations/clip.hpp"

#include "ol/ol.hpp"

/* On whom the animations are played: those whom the page is about, see who.hpp. */
namespace animated {

/* A clip, or the name of a thing to do. Neither for a pair, or for somebody who does nothing. */
struct Doing {
    Clip clip = {};
    const char *thing = nullptr;

    friend constexpr bool operator==(const Doing &, const Doing &) = default;
};

/* Only people on foot can. */
bool mayPlay(const ol::Person &person);

/* Remembers whom the page is about now, as a clip may need some time to load. */
void choosePeople();

/* Those of them who still can, ready to do something new. Everybody else goes on with theirs. */
ol::List<const ol::Person> readyPeople(const Doing &next);

/* The player, and then whoever is nearest. Empty unless both are on foot. */
ol::List<const ol::Person> readyPair();

/* Call it in every frame. */
void update();

/* What somebody got last. Nothing once a thing to do has ended, as when the player walks away. */
Doing doingOf(const ol::Person &person);

/* Tells why nobody played it. */
void explainNobody();

/* Stops those whom the page is about now. */
void stopPeople();

/* Stops the last pair. */
void stopPair();

void stopEverybody();
void forgetEverybody();

} // namespace animated
