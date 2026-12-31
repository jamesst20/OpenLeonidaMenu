#include "misc/nearby_pick.hpp"

#include "common/entity_data.hpp"
#include "common/fight.hpp"
#include "misc/misc.hpp"

using namespace ol;

namespace nearbyPick {

int32_t amount;
int32_t radius = radiusRange.initial;

} // namespace nearbyPick

namespace {

NearList list;
NearbyPick *listed; /* whose list is open, or nullptr */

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

IsWanted rulesFor(EntityKind kind) {
    switch (kind) {
    case EntityKind::Person:
        return [](uintptr_t object) { return canUse(EntityKind::Person, object); };
    case EntityKind::Object:
        return [](uintptr_t object) { return canUse(EntityKind::Object, object); };
    default:
        return nullptr;
    }
}

} // namespace

/* --- The pick -------------------------------------------------------------------------------- */

NearbyPick::Entities NearbyPick::find() const {
    return findNear(kind_, static_cast<float>(nearbyPick::radius), rulesFor(kind_));
}

void NearbyPick::open() {
    const bool isBack = listed == this; /* from its list, where the player may have taken one */
    listed = nullptr;
    if (isBack && one_) {
        return;
    }
    const Entity inspected = inspectedEntity();
    if (inspected && inspected.kind() == kind_) {
        one_ = inspected;
    } else {
        chooseNearest();
    }
}

void NearbyPick::chooseNearest() {
    const Entities found = find();
    one_ = found.isEmpty() ? Entity() : found[0];
}

void NearbyPick::openList(Page &page) {
    listed = this;
    list.open(page, {
                        .kind = kind_,
                        .radius = static_cast<float>(nearbyPick::radius),
                        .isWanted = rulesFor(kind_),
                        .itemFor = [](NearList::Row &row) -> Item {
                            return Action(row.label, [](const Item &item) {
                                listed->one_ = item.context<NearList::Row>().entity;
                                closePage();
                            });
                        },
                        .needs = needs<nearbyPick::needed>,
                    });
}

void NearbyPick::update(List<const Item> page) {
    constexpr uint32_t framesBetween = 15;
    if (listed == this && list.markSelected()) {
        return;
    }
    const Item *const selected = selectedItem();
    if (selected < page.begin() || selected >= page.end()) {
        return;
    }
    const bool isOther = wasAll_ != nearbyPick::isAll() || radius_ != nearbyPick::radius;
    if (isOther || frameNumber() % framesBetween == 0) {
        wasAll_ = nearbyPick::isAll();
        radius_ = nearbyPick::radius;
        around_ = find();
        if (!one_) {
            chooseNearest();
        }
    }
    mark();
}

NearbyPick::Entities NearbyPick::chosen() const {
    if (nearbyPick::isAll()) {
        return find();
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
        out.write("All {1}", around_.size());
    } else if (one_) {
        writeNear(out, one_);
    } else {
        out.append("-");
    }
}

void NearbyPick::mark() const {
    if (!nearbyPick::isAll()) {
        showArrow(one_);
        return;
    }
    for (const Entity &entity : around_) {
        showArrow(entity);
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
