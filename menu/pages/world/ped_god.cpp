#include "world/world.hpp"

#include "common/entity_box.hpp"
#include "common/entity_name.hpp"
#include "common/fight.hpp"
#include "common/fixed_list.hpp"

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

/* The people who were near when the page was opened, the nearest first. */
class Picker {
  public:
    void collect();

    /* While the cursor is on somebody, the player sees who it is. */
    void markSelected() const {
        constexpr uint32_t color = 0xFFC83C;
        constexpr float line = 6.0F;
        const Item *const selected = selectedItem();
        for (int32_t i = 0; i < near_.size(); i++) {
            ScreenBox box;
            if (selected == &items_[i + 1] && near_[i].person && findOnScreen(near_[i].person, box)) {
                drawOutline(box, color, line);
            }
        }
    }

  private:
    static constexpr int32_t most = 24;

    struct Near {
        Entity person;
        float distance = 0.0F;
        bool isPicked = false;
        char name[48] = {};
    };

    void add(const Person &person) {
        const float distance = objectPosition(person.object()).distance(Player::current().position());
        int32_t place = near_.size();
        while (place > 0 && near_[place - 1].distance > distance) {
            place--;
        }
        if (near_.isFull() && place < most) {
            near_.remove(most - 1);
        }
        near_.insert(place, {.person = person, .distance = distance, .isPicked = picked.has(person)});
    }

    static void pick(const Item &item);

    FixedList<Near, most> near_;
    Item items_[most + 1];
};

Picker picker;

constexpr auto protectNeeds = listOf<nearbyNeeds, natives::entityInvincible, natives::pedKeepSeat>;

constexpr const OffsetId *pickNeeds = needs<protectNeeds, screenBoxNeeds>;

Page pickPage = {
    .title = "Pick nearby peds",
    .opened = [](const Page & /*page*/) { picker.collect(); },
};

void Picker::collect() {
    near_.clear();
    eachNear(EntityKind::Person, radius, [](const Entity &entity) {
        const Person person = entity.asPerson();
        if (person.isOut() && person.isAlive()) {
            picker.add(person);
        }
    });
    items_[0] = Action("Look again", [] { picker.collect(); }).needs(pickNeeds);
    for (int32_t i = 0; i < near_.size(); i++) {
        Near &near = near_[i];
        TextWriter name(near.name);
        writeEntityName(name, near.person);
        name.append(" (", static_cast<int32_t>(near.distance), " m)");
        items_[i + 1] = Toggle(near.name, near.isPicked).onChange(pick).with(&near).needs(pickNeeds);
    }
    pickPage.items = {items_, near_.size() + 1};
}

void Picker::pick(const Item &item) {
    const auto &near = item.context<Near>();
    for (int32_t i = picked.size() - 1; i >= 0; i--) {
        if (!picked[i] || picked[i] == near.person) {
            picked.remove(i);
        }
    }
    if (near.isPicked && !picked.add(near.person)) {
        item.toggle() = false;
        showHelp("That is as many as it can protect one by one.");
    } else if (near.person) {
        protect(near.person, isChosen(near.person));
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr Item items[] = {
    Toggle("Partner & mission allies", allies)
        .onChange(changed)
        .needs(needs<protectNeeds, friendNeeds>)
        .about("People on your side cannot be hurt during missions"),
    Toggle("All nearby peds", everyone)
        .onChange(changed)
        .needs(needs<protectNeeds>)
        .about("Nobody within 100 m can be hurt"),
    Submenu("Pick nearby peds", pickPage).about("Choose who cannot be hurt; a box shows you who it is"),
};

} // namespace

const Feature pedGodFeature = {
    .init = [] { picked.clear(); },
    .frame =
        [] {
            frame();
            if (areKnown(pickNeeds)) {
                picker.markSelected();
            }
        },
};

const Page pedGodPage = {.title = "Protect people", .items = items};
