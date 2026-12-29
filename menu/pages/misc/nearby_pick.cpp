#include "misc/nearby_pick.hpp"

#include "common/entity_data.hpp"
#include "common/entity_name.hpp"
#include "common/fight.hpp"
#include "misc/misc.hpp"

using namespace ol;

namespace nearbyPick {

int32_t amount;
int32_t place = placeRange.initial;
int32_t radius = radiusRange.initial;

} // namespace nearbyPick

namespace {

float distanceOf(uintptr_t object) {
    return objectPosition(object).distance(Player::current().position());
}

/* Who is on the player's side is left alone when it is about all of them. */
bool canUse(EntityKind kind, uintptr_t object) {
    switch (kind) {
    case EntityKind::Person: {
        const Person person = Entity::of(object).asPerson();
        const bool isSpared = nearbyPick::isAll() && groupOf(person) == PersonGroup::Player;
        return person.isOut() && !isSpared;
    }
    case EntityKind::Object:
        return !isAttached(object); /* what people hold or wear stays theirs */
    default:
        return true;
    }
}

/* The nearest first. When there are too many, the ones that are far away are left out. */
class NearbyList {
  public:
    static NearbyPick::Entities find(EntityKind kind) {
        list().found_.clear();
        list().kind_ = kind;
        eachObjectNear(kind, static_cast<float>(nearbyPick::radius), [](uintptr_t object) {
            if (canUse(list().kind_, object)) {
                list().add({.object = object, .distance = distanceOf(object)});
            }
        });
        NearbyPick::Entities entities;
        for (const Found &each : list().found_) {
            entities.add(Entity::of(each.object));
        }
        return entities;
    }

  private:
    struct Found {
        uintptr_t object = 0;
        float distance = 0.0F;
    };

    static NearbyList &list() {
        static NearbyList list;
        return list;
    }

    void add(const Found &found) {
        int32_t place = found_.size();
        while (place > 0 && found_[place - 1].distance > found.distance) {
            place--;
        }
        if (found_.isFull()) {
            if (place == found_.size()) {
                return;
            }
            found_.remove(found_.size() - 1);
        }
        found_.insert(place, found);
    }

    FixedList<Found, NearbyPick::most> found_;
    EntityKind kind_ = EntityKind::None;
};

} // namespace

/* --- The pick -------------------------------------------------------------------------------- */

void NearbyPick::open() {
    const Entity inspected = inspectedEntity();
    if (inspected && inspected.kind() == kind_) {
        one_ = inspected;
    } else {
        nearbyPick::place = nearbyPick::placeRange.initial;
        choose();
    }
}

void NearbyPick::choose() {
    const Entities found = NearbyList::find(kind_);
    if (nearbyPick::place > found.size()) {
        nearbyPick::place = found.isEmpty() ? nearbyPick::placeRange.initial : found.size();
    }
    one_ = found.isEmpty() ? Entity() : found[nearbyPick::place - 1];
}

void NearbyPick::update(List<const Item> page) {
    constexpr uint32_t framesBetween = 15;
    const Item *const selected = selectedItem();
    if (selected < page.begin() || selected >= page.end()) {
        return;
    }
    if (frameNumber() % framesBetween == 0) {
        around_ = NearbyList::find(kind_);
        if (!one_) {
            choose();
        }
    }
    mark();
}

NearbyPick::Entities NearbyPick::chosen() const {
    if (nearbyPick::isAll()) {
        return NearbyList::find(kind_);
    }
    Entities entities;
    if (one_) {
        entities.add(one_);
    }
    return entities;
}

void NearbyPick::each(void (*act)(const Entity &entity)) const {
    const Entities entities = chosen();
    for (const Entity &entity : entities) {
        act(entity);
    }
    if (entities.isEmpty()) {
        showProblem("There is nothing nearby to use this on.");
    }
}

void NearbyPick::write(TextWriter &out) const {
    if (nearbyPick::isAll()) {
        out.append("All ", around_.size());
    } else if (one_) {
        writeEntityName(out, one_);
        out.append(" (", static_cast<int32_t>(distanceOf(one_.object())), " m)");
    } else {
        out.append("-");
    }
}

void NearbyPick::mark() const {
    constexpr uint32_t color = 0xFFC83C;
    constexpr float line = 6.0F;
    const auto drawAround = [](const Entity &entity) {
        ScreenBox box;
        if (entity && findOnScreen(entity, box)) {
            drawOutline(box, color, line);
        }
    };
    if (!nearbyPick::isAll()) {
        drawAround(one_);
        return;
    }
    for (const Entity &entity : around_) {
        drawAround(entity);
    }
}

/* --- What works on anything ------------------------------------------------------------------ */

namespace nearbyActs {

void explode(const Entity &entity) {
    explodeAt(entity.position(), ExplosionKind::Grenade, 1.0F);
}

void setOnFire(const Entity &entity) {
    menu::natives::entityBurn.call(entity, 1.0F, 0, 0);
}

void putOut(const Entity &entity) {
    menu::natives::entityStopBurning.call(entity, 0.0F, 0, 0);
}

void remove(const Entity &entity) {
    entity.remove();
}

void floatInPlace(const Entity &entity, bool on) {
    constexpr float slowDown = 0.98F;
    if (on) {
        Vec3 velocity = entity.velocity() * slowDown;
        velocity.z = gravity * frameSeconds(); /* what it loses until the next frame */
        entity.setVelocity(velocity);
    }
}

void spin(const Entity &entity, bool on) {
    constexpr float speed = 4.0F; /* radians per second */
    entity.setSpin(0.0F, 0.0F, on ? speed : 0.0F);
}

void pullToPlayer(const Entity &entity, bool on) {
    constexpr float speed = 12.0F;  /* metres per second */
    constexpr float nearest = 5.0F; /* metres */
    const Vec3 way = Player::current().position() - entity.position();
    if (on && way.length() > nearest) {
        entity.setVelocity(way.normalized() * speed);
    }
}

void setInvisible(const Entity &entity, bool on) {
    entity.setVisible(!on);
}

void setSeeThrough(const Entity &entity, bool on) {
    constexpr int32_t opacity = 90; /* vehicles stay solid above 100 */
    if (on) {
        menu::natives::entitySetAlpha.call(entity, opacity, 0);
    } else {
        menu::natives::entityResetAlpha.call(entity);
    }
}

void hold(const Entity &entity, bool on) {
    menu::natives::entityHold.call(entity, on);
}

} // namespace nearbyActs

/* --- What stays on --------------------------------------------------------------------------- */

void NearbySwitch::change() {
    const NearbyPick::Entities before = entities_;
    if (isOn_) {
        for (const Entity &entity : pick_.chosen()) {
            if (!entities_.has(entity) && entities_.add(entity)) {
                apply_(entity, true);
            }
        }
        if (entities_.isEmpty()) {
            showProblem("There is nothing nearby to use this on.");
        }
        return;
    }
    entities_.clear();
    for (const Entity &entity : before) {
        if (!nearbyPick::isAll() && entity != pick_.one()) {
            entities_.add(entity);
        } else if (entity) {
            apply_(entity, false);
        }
    }
}

void NearbySwitch::update() {
    const bool isTime = framesBetween_ != onlyOnce && frameNumber() % framesBetween_ == 0;
    for (int32_t i = entities_.size() - 1; i >= 0; i--) {
        if (!entities_[i]) {
            entities_.remove(i);
        } else if (isTime) {
            apply_(entities_[i], true);
        }
    }
    isOn_ = nearbyPick::isAll() ? !entities_.isEmpty() : entities_.has(pick_.one());
}

void NearbySwitch::forget() {
    entities_.clear();
    isOn_ = false;
}

void NearbySwitch::switchOff() {
    for (const Entity &entity : entities_) {
        if (entity) {
            apply_(entity, false);
        }
    }
    forget();
}

void NearbySwitch::updateAll(List<NearbySwitch *const> switches) {
    for (NearbySwitch *const each : switches) {
        each->update();
    }
}

void NearbySwitch::forgetAll(List<NearbySwitch *const> switches) {
    for (NearbySwitch *const each : switches) {
        each->forget();
    }
}

void NearbySwitch::switchOffAll(List<NearbySwitch *const> switches) {
    for (NearbySwitch *const each : switches) {
        each->switchOff();
    }
}
