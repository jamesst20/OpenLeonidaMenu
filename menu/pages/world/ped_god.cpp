#include "world/world.hpp"

#include "common/fight.hpp"
#include "common/near_list.hpp"

using namespace ol;

namespace {

constexpr float radius = 100.0F; /* metres */

bool allies;
bool everyone;
FixedList<Entity, 32> picked;

void protect(const Entity &person, bool on) {
    natives::entityInvincible.call(person, on);
    natives::pedKeepSeat.call(person, on);
}

bool isChosen(const Entity &person) {
    return everyone || picked.has(person) || (allies && person.isFromMission() && isFriend(person.asPerson()));
}

void protectChosen(const Entity &person) {
    if (isChosen(person)) {
        protect(person, true);
    }
}

void releaseOthers(const Entity &person) {
    if (!isChosen(person)) {
        protect(person, false);
    }
}

void changed() {
    eachNear(EntityKind::Person, radius * 2.0F, releaseOthers);
}

void frame() {
    constexpr uint32_t framesBetween = 20;
    if ((allies || everyone || !picked.isEmpty()) && frameNumber() % framesBetween == 0) {
        eachNear(EntityKind::Person, radius, protectChosen);
    }
}

/* --- One by one ------------------------------------------------------------------------------ */

constexpr auto protectNeeds = listOf<nearbyNeeds, natives::entityInvincible, natives::pedKeepSeat>;

constexpr const OffsetId *pickNeeds = needs<protectNeeds, screenBoxNeeds>;

NearList list;

void pick(const Item &item) {
    const auto &row = item.context<NearList::Row>();
    for (int32_t i = picked.size() - 1; i >= 0; i--) {
        if (!picked[i] || picked[i] == row.entity) {
            picked.remove(i);
        }
    }
    if (row.isOn && !picked.add(row.entity)) {
        item.toggle() = false;
        showHelp("That is as many as it can protect one by one.");
    } else if (row.entity) {
        protect(row.entity, isChosen(row.entity));
    }
}

void openPicker(const Page &page);

Page pickPage = {.title = "Pick people near me", .opened = openPicker};

void openPicker(const Page & /*page*/) {
    list.open(pickPage, {
                            .kind = EntityKind::Person,
                            .radius = radius,
                            .isWanted =
                                [](uintptr_t object) {
                                    const Person person = Entity::of(object).asPerson();
                                    return person.isOut() && person.isAlive();
                                },
                            .itemFor = [](NearList::Row &row) -> Item {
                                row.isOn = picked.has(row.entity);
                                return Toggle(row.label, row.isOn).onChange(pick);
                            },
                            .needs = pickNeeds,
                        });
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Item items[] = {
    Toggle("Partner & mission allies", allies)
        .onChange(changed)
        .needs(needs<protectNeeds, friendNeeds>)
        .about("People on your side cannot be hurt during missions"),
    Toggle("Everybody near me", everyone)
        .foundBy("nearby peds")
        .onChange(changed)
        .needs(needs<protectNeeds>)
        .about("Nobody within 100 m can be hurt"),
    Submenu("Pick people near me", pickPage)
        .foundBy("nearby peds")
        .about("Choose who cannot be hurt; a box shows you who it is"),
};

} // namespace

const Feature pedGodFeature = {
    .init = [] { picked.clear(); },
    .frame =
        [] {
            frame();
            if (areKnown(pickNeeds)) {
                list.markSelected();
            }
        },
};

const Page pedGodPage = {.title = "Protect people", .items = items};
