#include "wanted/wanted.hpp"

#include "common/fight.hpp"
#include "common/fixed_list.hpp"
#include "common/map_mark.hpp"

using namespace ol;

namespace {

/* The game changes these by itself, so what the player chose is repeated. */
constexpr uint32_t repeatFrames = 30;

bool incognito;
bool unseenByPeople;
bool unseenByPolice;
bool noCrimes;
bool losesStars;
bool frozen;
bool policeOnMap;
int32_t difficulty;
int32_t limit;            /* 0 for the game's own, or one more than the stars */
int32_t stars;            /* on the page: what the player has, or has just chosen */
int32_t framesToShow;     /* until the game has taken over a choice */
int32_t frozenStars = -1; /* before the switch has seen the level */

constexpr bool *const policeSwitches[] = {&unseenByPolice, &noCrimes, &losesStars};

/* Also on in incognito mode. */
bool isIgnoredByPolice;

EntitySwitch switches[] = {
    {
        incognito,
        [](const Entity &player, bool on) {
            menu::natives::peopleIgnore.call(player, on); /* the police too */
            menu::natives::alarmsClear.call(0);
        },
    },
    {isIgnoredByPolice, [](const Entity &player, bool on) { menu::natives::policeIgnore.call(player, on); }},
};

void applyDifficulty(const Player &player) {
    constexpr float difficulties[] = {0.0F, 0.01F, 0.25F, 0.5F, 0.75F, 1.0F};
    static bool changed;
    if (difficulty != 0) {
        if (!changed || frameNumber() % repeatFrames == 0) {
            menu::natives::policeDifficulty.call(player, difficulties[difficulty]);
            changed = true;
        }
    } else if (changed) {
        menu::natives::policeResetDifficulty.call(player);
        changed = false;
    }
}

int32_t mostStarsNow() {
    return natives::wantedMax.call<int32_t>(0);
}

void setMostStars(int32_t level) {
    const bool isLast = level >= Player::mostStars;
    const auto points = natives::wantedPoints.call<int32_t>(isLast ? Player::mostStars : level + 1);
    natives::wantedSetMaxPoints.call(isLast ? points : points - 1);
}

/* The game keeps the last limit it was given, so its own goes back afterwards. */
void applyLimit() {
    static int32_t normal = -1;
    if (limit == 0) {
        if (normal >= 0) {
            setMostStars(normal);
            normal = -1;
        }
        return;
    }
    if (frameNumber() % repeatFrames != 0) {
        return;
    }
    const int32_t now = mostStarsNow();
    if (normal < 0) {
        normal = now;
    }
    if (now != limit - 1) {
        setMostStars(limit - 1);
    }
}

/* The level is 0 during some chases. */
bool isWanted(const Player &player) {
    return player.wantedLevel() > 0 || menu::natives::policeActive.call<bool>(player, 0, 1);
}

void keepLevel(const Player &player) {
    const int32_t level = player.wantedLevel();
    if (frozenStars < 0) {
        frozenStars = level;
    } else if (level != frozenStars) {
        player.setWantedLevel(frozenStars);
    }
}

/* The police near the player. */
class PoliceMarks {
  public:
    static void update() {
        constexpr uint32_t framesBetween = 4;
        constexpr float reach = 250.0F; /* metres */
        if (policeOnMap && frameNumber() % framesBetween != 0) {
            return;
        }
        shown_ = 0;
        if (policeOnMap) {
            eachNear(EntityKind::Person, reach, [](const Entity &entity) { consider(entity.asPerson()); });
        }
        for (int32_t i = shown_; i < count(marks_); i++) {
            marks_[i].hide();
        }
    }

  private:
    static void consider(const Person &person) {
        if (shown_ < count(marks_) && groupOf(person) == PersonGroup::Police && person.isAlive()) {
            marks_[shown_++].show(person.position());
        }
    }

    static inline MapMark marks_[16];
    static inline int32_t shown_ = 0;
};

/* The people, animals and officers around the player who are not to notice anything. The game's own switches leave out
 * animals and those who noticed the player before. */
class Unaware {
  public:
    static void update(const Player &player) {
        constexpr uint32_t framesBetween = 10;
        constexpr float radius = 40.0F; /* metres */
        if (frameNumber() % framesBetween != 0) {
            return;
        }
        for (int32_t i = people_.size() - 1; i >= 0; i--) {
            const Person person = people_[i];
            const bool isNear = person && person.distanceTo(player) < radius;
            if (isNear && isMeant(person)) {
                continue;
            }
            if (person) {
                menu::natives::pedIgnoreEvents.call(person, false);
            }
            people_.remove(i);
        }
        if (incognito || unseenByPeople || unseenByPolice) {
            constexpr float nearRadius = 30.0F;
            eachNear(EntityKind::Person, nearRadius, [](const Entity &entity) { consider(entity.asPerson()); });
        }
    }

  private:
    static bool isMeant(const Person &person) {
        return incognito || (groupOf(person) == PersonGroup::Police ? unseenByPolice : unseenByPeople);
    }

    static void consider(const Person &person) {
        const bool isKnown = people_.has(person);
        if ((!isKnown && people_.isFull()) || person == Player::current() || !person.isAlive() || !isMeant(person)) {
            return;
        }
        const bool isFighting = fightsPlayer(person);
        if (!isFighting && isFriend(person)) {
            return;
        }
        const bool isUpset = isFighting || isDoing(person, TaskKind::Flee);
        if (isUpset) {
            calmDown(person);
        }
        if (isUpset || !isKnown) {
            menu::natives::pedIgnoreEvents.call(person, true);
        }
        if (!isKnown) {
            people_.add(person);
        }
    }

    static inline FixedList<Person, 64> people_;
};

void showStars(const Player &player) {
    if (framesToShow > 0) {
        framesToShow--;
    } else {
        stars = player.wantedLevel();
    }
}

/* Incognito mode does all that these do, and only it is listed as on. */
void replaceOthers() {
    unseenByPeople = false;
    for (bool *each : policeSwitches) {
        *each = false;
    }
}

void frame() {
    const Player player = Player::current();
    showStars(player);
    if (incognito) {
        replaceOthers();
    }
    isIgnoredByPolice = unseenByPolice || incognito;
    for (EntitySwitch &each : switches) {
        each.update(player);
    }
    if (noCrimes || incognito) {
        menu::natives::crimesIgnore.call(player, true); /* the game forgets it after each frame */
    }
    if (incognito) {
        menu::natives::alarmsOff.call();
    }
    if (incognito || unseenByPeople) {
        menu::natives::angerOff.call();
    }
    Unaware::update(player);
    PoliceMarks::update();
    applyLimit();
    applyDifficulty(player);
    if (losesStars || incognito) {
        if (isWanted(player)) {
            player.setWantedLevel(0);
        }
    } else if (frozen) {
        keepLevel(player);
    } else {
        frozenStars = -1;
    }
}

void setStars() {
    framesToShow = 60;
    frozenStars = stars;
    Player::current().setWantedLevel(stars);
}

void clear() {
    stars = 0;
    setStars();
}

constexpr Setting settings[] = {
    {"incognito", incognito, false},
    {"unseen_by_people", unseenByPeople, false},
    {"unseen_by_police", unseenByPolice, false},
    {"crimes_add_no_stars", noCrimes, false},
    {"lose_stars", losesStars, false},
    {"police_on_map", policeOnMap, false},
};

constexpr const char *difficultyNames[] = {"Game's own", "Very easy", "Easy", "Normal", "Hard", "Very hard", nullptr};
constexpr const char *limitNames[] = {"Game's own", "0/6", "1/6", "2/6", "3/6", "4/6", "5/6", "6/6", nullptr};
constexpr IntRange starRange = {.min = 0, .max = Player::mostStars, .step = 1, .initial = 0};

constexpr const OffsetId *levelNeeds = needs<Player::wantedNeeds>;

/* For `Unaware`. */
constexpr auto unawareNeeds = listOf<nearbyNeeds, friendNeeds, calmNeeds>;
constexpr auto peopleNeeds = listOf<unawareNeeds, menu::natives::angerOff>;
constexpr auto policeNeeds = listOf<unawareNeeds, menu::natives::policeIgnore>;
constexpr auto loseStarsNeeds = listOf<Player::wantedNeeds, menu::natives::policeActive>;
constexpr auto troubleNeeds = listOf<policeNeeds, loseStarsNeeds, menu::natives::crimesIgnore>;
constexpr auto incognitoNeeds = listOf<peopleNeeds, troubleNeeds, menu::natives::peopleIgnore,
                                       menu::natives::alarmsClear, menu::natives::alarmsOff>;

bool isNotIncognito() {
    return !incognito;
}

/* For other programs, which reach hidden rows as well. */
constexpr const char *endIncognitoFirst = "Turn off \"Incognito mode\" first";

constexpr Item wantedItems[] = {
    Number("Wanted level", stars, starRange, "/6")
        .icon(icons::star)
        .onChange(setStars)
        .needs(levelNeeds)
        .about("Your stars now; Left and Right change them"),
    Action("Clear wanted level", clear).icon(icons::starOutline).needs(levelNeeds).about("Takes away all your stars"),
    Toggle("Incognito mode", incognito)
        .icon(icons::mask)
        .needs(needs<incognitoNeeds>)
        .about("Nobody notices you and you never get stars; turns off the switches that it replaces"),
    Toggle("NPCs don't see me", unseenByPeople)
        .foundBy("people ignore me")
        .icon(icons::person)
        .shownWhile(isNotIncognito)
        .disabledWhile(incognito, endIncognitoFirst)
        .needs(needs<peopleNeeds>)
        .about("People near you stay calm whatever you do; the police still react"),
    ToggleGroup("No police trouble", policeSwitches)
        .icon(icons::policeStation)
        .shownWhile(isNotIncognito)
        .disabledWhile(incognito, endIncognitoFirst)
        .needs(needs<troubleNeeds>)
        .about("Turns the three switches below on or off together"),
    Toggle("The police don't see me", unseenByPolice)
        .foundBy("police ignore me")
        .partOf(isNotIncognito)
        .disabledWhile(incognito, endIncognitoFirst)
        .needs(needs<policeNeeds>)
        .about("They stop shooting and arresting you; your stars stay while they have you in sight"),
    Toggle("Crimes add no stars", noCrimes)
        .partOf(isNotIncognito)
        .disabledWhile(incognito, endIncognitoFirst)
        .needs(needs<menu::natives::crimesIgnore>)
        .about("New crimes give you no stars; turning it on also ends a chase"),
    Toggle("Lose my stars at once", losesStars)
        .foundBy("never wanted")
        .partOf(isNotIncognito)
        .disabledWhile(incognito, endIncognitoFirst)
        .needs(needs<loseStarsNeeds>)
        .about("You lose your stars at once whenever you get any"),
};

constexpr Item policeItems[] = {
    Toggle("Lock wanted level", frozen)
        .foundBy("freeze")
        .icon(icons::cctv)
        .needs(levelNeeds)
        .about("You keep the number of stars that you have now"),
    Choice("Max wanted level", limit, limitNames)
        .withoutPosition()
        .needs(needs<natives::wantedMax, natives::wantedPoints, natives::wantedSetMaxPoints>)
        .about("You never get more stars than this"),
    Toggle("Police on the map", policeOnMap)
        .needs(needs<mapMarkNeeds, nearbyNeeds, menu::natives::pedGroup, natives::entityHealth>)
        .about("Marks up to 16 police officers within 250 m"),
    Choice("Police difficulty", difficulty, difficultyNames)
        .icon(icons::policeStation)
        .needs(needs<menu::natives::policeDifficulty, menu::natives::policeResetDifficulty>)
        .about("How dangerous the police are"),
};

} // namespace

const Feature wantedFeature = {.settings = settings, .frame = frame};

const Rows wantedRows = wantedItems;
const Rows policeRows = policeItems;
