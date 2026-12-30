#include "adult/adult.hpp"
#include "common/arming.hpp"
#include "common/fight.hpp"
#include "common/people.hpp"
#include "common/topple.hpp"
#include "misc/nearby_pages.hpp"
#include "misc/nearby_pick.hpp"
#include "misc/police_call.hpp"
#include "self/self.hpp"
#include "weapon/carried.hpp"

using namespace ol;

namespace {

constinit NearbyPick pick(EntityKind::Person);

/* --- Harm ------------------------------------------------------------------------------------ */

void kill(const Entity &entity) {
    entity.asPerson().kill();
}

Topple topple;

void knockOver(const Entity &entity) {
    bracePlayer();
    topple.start(entity);
}

/* Who stands on their feet does not leave the ground, so they are knocked over first and pushed for some frames. */
class Launch {
  public:
    void start(const Entity &entity) {
        bracePlayer();
        knockOverAt(entity.position());
        flying_.add(entity);
        frame_ = frameNumber();
    }

    void update() {
        constexpr uint32_t pushFrames = 6;
        constexpr Vec3 velocity = {.z = 28.0F};
        if (frameNumber() - frame_ > pushFrames) {
            flying_.clear();
        }
        for (const Entity &entity : flying_) {
            entity.setVelocity(velocity);
        }
    }

    void forget() { flying_.clear(); }

  private:
    NearbyPick::Entities flying_;
    uint32_t frame_ = 0;
};

Launch launch;

/* --- What they do ---------------------------------------------------------------------------- */

void ignoreEvents(const Person &person, bool on) {
    menu::natives::pedIgnoreEvents.call(person, on);
}

/* So that nothing else they notice ends what they do. */
void scare(const Entity &entity) {
    ignoreEvents(entity.asPerson(), true);
    menu::natives::pedFlee.call(entity, Player::current(), 0, 0);
}

void cower(const Entity &entity) {
    constexpr int32_t milliseconds = 10000;
    menu::natives::pedCower.call(entity, milliseconds, Player::current(), 0);
}

void attackPlayer(const Entity &entity) {
    const Person person = entity.asPerson();
    setGroup(person, PersonGroup::HatesPlayer);
    makeBrave(person);
    person.attack(Player::current());
}

void fight(const Person &person, const Person &other) {
    makeBrave(person);
    person.attack(other);
}

/* Two by two. The marked one fights with the one who is nearest to the player. */
void fightEachOther() {
    const NearbyPick::Entities people = pick.chosen();
    if (!nearbyPick::isAll() && !people.isEmpty()) {
        static Person other;
        other = {};
        eachNear(EntityKind::Person, static_cast<float>(nearbyPick::radius), [](const Entity &entity) {
            const Person person = entity.asPerson();
            const Vec3 place = Player::current().position();
            const bool isNearer = !other || person.distanceTo(place) < other.distanceTo(place);
            if (entity != pick.one() && person.isOut() && person.isAlive() && isNearer) {
                other = person;
            }
        });
        if (other) {
            fight(people[0].asPerson(), other);
            fight(other, people[0].asPerson());
            return;
        }
    }
    for (int32_t i = 1; i < people.size(); i += 2) {
        fight(people[i - 1].asPerson(), people[i].asPerson());
        fight(people[i].asPerson(), people[i - 1].asPerson());
    }
    if (people.size() < 2) {
        showProblem("It takes two to fight.");
    }
}

void walkAway(const Entity &entity) {
    walkAround(entity.asPerson());
}

/* --- The police ------------------------------------------------------------------------------- */

PoliceCalls policeCalls;

/* As many of them as there are officers for, the nearest first. Says why when it is none. */
void callPolice() {
    const NearbyPick::Entities people = pick.chosen();
    const char *problem = people.isEmpty() ? "There is nobody nearby to report." : PoliceCalls::whyNot();
    if (problem) {
        showProblem(problem);
        return;
    }
    int32_t reported = 0;
    for (const Entity &entity : people) {
        const Person person = entity.asPerson();
        if (const char *const reason = policeCalls.whyNot(person)) {
            problem = problem ? problem : reason;
        } else {
            policeCalls.report(person);
            reported++;
        }
    }
    if (reported == 0) {
        showProblem(problem);
    }
}

/* --- Weapons --------------------------------------------------------------------------------- */

constexpr const char *weaponNames[] = {"Pistol", "Baseball bat", "Knife", nullptr};
constexpr Weapon weapons[] = {Weapon::KloseK17, Weapon::BaseballBat, Weapon::CombatKnife};
static_assert(count(weaponNames) == count(weapons) + 1, "one name for each weapon");

int32_t weapon;

class Armed {
  public:
    void give(const Entity &entity) {
        const Person person = entity.asPerson();
        if (!person.isAnimal() && arming_.give(person, weapons[weapon])) {
            people_.add(person);
        }
    }

    void update() {
        if (arming_.isDone()) {
            for (const Entity &entity : people_) {
                entity.asPerson().inventory().equip(weapons[weapon]);
            }
            people_.clear();
        }
    }

    void forget() {
        people_.clear();
        arming_.forget();
    }

  private:
    Arming arming_;
    NearbyPick::Entities people_;
};

Armed armed;

void takeWeapons(const Entity &entity) {
    for (const CarriedWeapon &carried : carriedWeapons(entity.asPerson())) {
        if (!carried.putAway()) {
            return;
        }
    }
}

/* --- Other ----------------------------------------------------------------------------------- */

void bring(const Entity &entity) {
    constexpr float distance = 2.0F; /* metres */
    constexpr int32_t atOnce = 16;
    const Player player = Player::current();
    if (const Vehicle vehicle = entity.asPerson().vehicle()) {
        menu::natives::pedLeaveVehicle.call(entity, 0, atOnce);
    }
    entity.setPosition(player.position() + (player.forward().horizontal() * distance));
}

void revive(const Entity &entity) {
    const Person person = entity.asPerson();
    if (!person.isAlive()) {
        person.revive();
    }
}

/* --- What stays on --------------------------------------------------------------------------- */

void duck(const Entity &entity, bool on) {
    constexpr int32_t untilStopped = -1;
    if (on) {
        menu::natives::pedDuck.call(entity, untilStopped);
    } else {
        entity.asPerson().stop();
    }
}

void comeToPlayer(const Entity &entity, bool on) {
    constexpr float near = 3.0F; /* metres */
    const Person person = entity.asPerson();
    const Vec3 place = Player::current().position();
    if (!on) {
        calmDown(person);
    } else if (person.distanceTo(place) > near) {
        ignoreEvents(person, true);
        person.walkTo(place, Pace::Run);
    }
}

void follow(const Entity &entity, bool on) {
    const Person person = entity.asPerson();
    if (on) {
        person.followPlayer();
    } else {
        person.stopFollowing();
    }
}

void stripPeople() {
    adult::beginStripBatch();
    pick.each([](const Entity &entity) { adult::stripEntity(entity, true); });
    adult::finishStripBatch();
}

void dressPeople() {
    const NearbyPick::Entities chosen = pick.chosen();
    if (chosen.isEmpty()) {
        showProblem("There is nothing nearby to use this on.");
        return;
    }
    int32_t restored = 0;
    for (const Entity &entity : chosen) {
        if (adult::dressEntity(entity)) {
            restored++;
        }
    }
    if (restored == 0) {
        showProblem("There are no clothes to put back.");
    }
}

void stripSwitch(const Entity &entity, bool on) {
    if (on) {
        adult::stripEntityForLoop(entity);
    } else {
        adult::clearLoopStripHistory();
    }
}

constexpr uint32_t walkFrames = 45;
constexpr uint32_t stripFrames = 30;

constinit NearbySwitch frozen(pick, [](const Entity &entity, bool on) { entity.setFrozen(on); });
constinit NearbySwitch invincible(pick, [](const Entity &entity, bool on) { entity.setInvincible(on); });
constinit NearbySwitch invisible(pick, nearbyActs::setInvisible);
constinit NearbySwitch ducking(pick, duck, NearbySwitch::onlyOnce);
constinit NearbySwitch coming(pick, comeToPlayer, walkFrames);
constinit NearbySwitch following(pick, follow, NearbySwitch::onlyOnce);
constinit NearbySwitch stripping(pick, stripSwitch, stripFrames);

NearbySwitch *const switches[] = {&frozen, &invincible, &invisible, &ducking, &coming, &following, &stripping};

/* --- The page -------------------------------------------------------------------------------- */

using nearbyPick::action;

constexpr const OffsetId *fightItemNeeds = needs<nearbyPick::needed, fightNeeds>;

constexpr Item items[] = {
    nearbyPick::amountItem,
    nearbyPick::placeItem<pick>,
    nearbyPick::radiusItem,
    nearbyPick::who<pick>,
    Section("What they do"),
    NearbySwitch::item<coming>("Come to me", needs<nearbyPick::needed, natives::pedWalkTo>)
        .about("They keep running to you until you switch it off"),
    NearbySwitch::item<following>("Follow me", needs<nearbyPick::needed, Person::followNeeds>)
        .about("They walk with you as friends do"),
    action<pick, walkAway>("Walk away", needs<nearbyPick::needed, menu::natives::pedWander>)
        .about("They go on with their day"),
    action<pick, scare>("Run away from me", needs<nearbyPick::needed, menu::natives::pedFlee>),
    action<pick, cower>("Cower", needs<nearbyPick::needed, menu::natives::pedCower>)
        .about("They hide their head in fear for 10 seconds"),
    NearbySwitch::item<ducking>("Duck", needs<nearbyPick::needed, menu::natives::pedDuck>)
        .about("They stay down until you switch it off"),
    action<pick, attackPlayer>("Attack me", fightItemNeeds),
    Action("Fight each other", fightEachOther)
        .needs(fightItemNeeds)
        .about("The marked one fights with whoever is nearest to you"),
    Action("Call the police on them", callPolice)
        .needs(needs<nearbyPick::needed, PoliceCalls::needs>)
        .about("Officers come and arrest them; up to 6 people at a time"),
    Action("Send the police away", [] { policeCalls.callOff(); })
        .shownWhile([] { return policeCalls.isAny(); })
        .needs(needs<PoliceCalls::needs>)
        .about("Nobody that you reported is wanted any more"),
    action<pick, calmDown>("Calm down", fightItemNeeds).about("Ends a fight and what else you made them do"),
    Section("Harm"),
    action<pick, kill>("Kill", needs<nearbyPick::needed, natives::entitySetHealth>),
    action<pick, nearbyActs::explode>("Explode", needs<nearbyPick::needed, natives::pedExplosion>),
    action<pick, nearbyActs::setOnFire>("Set on fire", needs<nearbyActs::burnNeeds>),
    action<pick, nearbyActs::putOut>("Put out the fire", needs<nearbyActs::burnNeeds>),
    Action("Launch into the sky", [] { pick.each([](const Entity &entity) { launch.start(entity); }); })
        .needs(needs<nearbyPick::needed, natives::explosion, Entity::velocityNeeds>)
        .about("They fly up with a bang"),
    action<pick, knockOver>("Knock over", needs<nearbyPick::needed, Topple::needs>)
        .about("They fall over and get up again"),
    Section("Weapons"),
    Choice("Give a weapon", weapon, weaponNames)
        .onConfirm([] { pick.each([](const Entity &entity) { armed.give(entity); }); })
        .needs(needs<nearbyPick::needed, Inventory::weaponNeeds>)
        .about("Cross gives it to them; not to animals"),
    action<pick, takeWeapons>("Take their weapons",
                              needs<nearbyPick::needed, carriedNeeds, menu::natives::pedRemoveItem>)
        .about("All that they carry"),
    Section("Switches"),
    NearbySwitch::item<frozen>("Freeze", needs<nearbyPick::needed, natives::entityFreeze>).about("They cannot move"),
    NearbySwitch::item<invincible>("Invincible", needs<nearbyPick::needed, Entity::invincibleNeeds>)
        .about("Nothing hurts them"),
    NearbySwitch::item<invisible>("Invisible", needs<nearbyPick::needed, natives::entityVisible>),
    Section("Other"),
    action<pick, bring>("Teleport to me",
                        needs<nearbyPick::needed, natives::entitySetPosition, menu::natives::pedLeaveVehicle>),
    action<pick, revive>("Revive", needs<nearbyPick::needed, Person::reviveNeeds>).about("The dead stand up again"),
    Action("Strip", stripPeople)
        .foundBy("naked")
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Takes off all clothes of the marked person or of all nearby people"),
    Action("Put clothes back", dressPeople)
        .needs(needs<nearbyPick::needed, Clothes::needs>)
        .about("Puts back the clothes worn before Strip"),
    NearbySwitch::item<stripping>("Strip (loop)", needs<nearbyPick::needed, Clothes::needs>)
        .about("Strips them as they appear, so they stay undressed"),
    action<pick, nearbyActs::remove>("Remove", needs<nearbyPick::needed, Entity::removeNeeds>)
        .about("Takes them out of the world"),
};

void frame() {
    pick.update(items);
    launch.update();
    topple.update();
    armed.update();
    policeCalls.update();
    NearbySwitch::updateAll(switches);
}

void init() {
    pick.forget();
    launch.forget();
    topple.forget();
    armed.forget();
    policeCalls.forget();
    NearbySwitch::forgetAll(switches);
}

bool stop() {
    NearbySwitch::switchOffAll(switches);
    policeCalls.callOff();
    return true;
}

} // namespace

const Feature nearbyPeopleFeature = {.init = init, .frame = frame, .stop = stop};

const Page nearbyPeoplePage = {
    .title = "People near me",
    .items = items,
    .opened = [](const Page & /*page*/) { pick.open(); },
};
