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

/* One person currently tracked as playing an animation or thing to do. */
struct Active {
    ol::Person person;
    Doing doing;
};

inline constexpr int32_t mostActive = 100;

/* Only people on foot can. */
bool mayPlay(const ol::Person &person);

/* Remembers whom the page is about now, as a clip may need some time to load. */
void choosePeople();

/* Remembers explicit people for the next clip. */
void chooseThese(ol::List<const ol::Person> people);

/* Registers one person with an explicit animation or thing to do. */
void addPlaying(const ol::Person &person, const Doing &doing);

/* Stops explicit people. */
void stopThese(ol::List<const ol::Person> people);

/* Stops one tracked person. */
void stopOne(const ol::Person &person);

/* Those currently tracked as active, after dropping dead, gone, or finished entries. */
int32_t activeCount();
Active activeAt(int32_t index);

/* Whoever on foot is nearest to the player within reach, or empty. */
ol::Person nearestPersonOnFoot();

/* Those of them who still can, ready to do something new. Everybody else goes on with theirs. */
ol::List<const ol::Person> readyPeople(const Doing &next);

/* The player, and then whoever is nearest. Empty unless both are on foot. */
ol::List<const ol::Person> readyPair();

/* The player, and `preferred` if on foot and within reach, otherwise the nearest person. */
ol::List<const ol::Person> readyPairWith(const ol::Person &preferred);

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
