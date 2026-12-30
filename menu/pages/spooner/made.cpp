#include "spooner/made.hpp"

#include "common/near_list.hpp"

using namespace ol;

namespace {

/* What is attached to something is a part of it, such as the saucer around a helicopter. */
bool isOnItsOwn(const Entity &entity) {
    return !menu::natives::entityAttached.call<bool>(entity);
}

Vec3 placeOf(const Entity &entity) {
    return objectPosition(entity.object());
}

/* Beside it, on the side where the player is now. */
void goTo(const Entity &entity) {
    constexpr float beside = 3.0F; /* metres, to stand outside a car */
    constexpr float middle = 1.0F; /* of the player, above the ground */
    const Vec3 place = placeOf(entity);
    const Vec3 side = (Player::current().position() - place).horizontal();
    const Vec3 step = side.length() > 0.0F ? side.normalized() * beside : Vec3{.x = beside};
    Player::teleport(place + step + Vec3{.z = middle});
}

void bring(const Entity &entity) {
    constexpr float distance = 5.0F; /* metres */
    constexpr Vec3 above = {.z = 1.0F};
    const Player player = Player::current();
    if (entity == player.vehicle()) {
        showProblem("You are in it.");
        return;
    }
    entity.setPosition(alongGround(player.position(), player.forward().horizontal() * distance) + above);
    if (const Vehicle vehicle = entity.asVehicle()) {
        vehicle.putOnGround();
    }
}

/* What the menu made, as it was when the page was opened, the newest first. */
class MadeRows {
  public:
    void collect() {
        rows_.clear();
        const List<const Entity> made = madeEntities();
        for (int32_t i = made.size() - 1; i >= 0 && !rows_.isFull(); i--) {
            if (isOnItsOwn(made[i])) {
                rows_.add({.entity = made[i]});
                TextWriter label(rows_[rows_.size() - 1].label);
                writeNear(label, made[i]);
            }
        }
        int32_t used = 0;
        for (Row &row : rows_) {
            items_[used++] =
                Choice(row.label, row.act, acts).with(&row).onConfirm(use).needs(needs<madeNeeds, natives::entityMove>);
        }
        if (rows_.isEmpty()) {
            items_[used++] = Info("Nothing", [](TextWriter &out) { out.append("added yet"); });
        }
        items_[used++] = Action("Look again", collectAgain).needs(needs<madeNeeds>).about("Fills this list again");
        items_[used++] = Action("Remove all of them", askToRemoveAll)
                             .needs(needs<madeNeeds>)
                             .about("Everything in this list, vehicles too");
        madePage.items = {items_, used};
    }

    /* While the cursor is on one, the player sees which it is. */
    void markSelected() const {
        const Item *const selected = selectedItem();
        for (int32_t i = 0; i < rows_.size(); i++) {
            if (selected == &items_[i]) {
                markNear(rows_[i].entity);
            }
        }
    }

    static MadeRows &rows() {
        static MadeRows all;
        return all;
    }

  private:
    static constexpr int32_t most = 128;

    enum Act : uint8_t { Go, Bring, Delete };

    static constexpr const char *acts[] = {"Go there", "Bring here", "Remove", nullptr};

    struct Row {
        Entity entity;
        int32_t act = Go;
        char label[48] = {};
    };

    static void collectAgain() { rows().collect(); }

    static void askToRemoveAll() {
        const int32_t size = rows().rows_.size();
        if (size == 0) {
            showProblem("There is nothing to remove.");
            return;
        }
        char text[96];
        TextWriter(text).append("Objects, people and vehicles in this list: ", size, ". This can't be undone.");
        ask("Remove all of them?", text, removeAll);
    }

    static void removeAll() {
        for (const Row &row : rows().rows_) {
            row.entity.remove();
        }
        rows().collect();
    }

    static void use(const Item &item) {
        const auto &row = item.context<Row>();
        if (!row.entity) {
            showHelp("It is gone.");
        } else if (row.act == Go) {
            goTo(row.entity);
        } else if (row.act == Bring) {
            bring(row.entity);
        } else if (!row.entity.remove()) {
            showProblem("You are in it.");
        }
    }

    FixedList<Row, most> rows_;
    Item items_[most + 2];
};

/* The next build of the menu would not know that they are ours. Vehicles stay, as somebody may need them. */
bool removeMade() {
    if (!areKnown(needs<Entity::removeNeeds>)) {
        return true;
    }
    const Player player = Player::current();
    bool areGone = true;
    for (const Entity &entity : madeEntities()) {
        if (entity.kind() != EntityKind::Vehicle && entity != player) {
            entity.remove();
            areGone = false;
        }
    }
    return areGone;
}

} // namespace

const Feature madeFeature = {
    .frame =
        [] {
            if (areKnown(needs<screenBoxNeeds>)) {
                MadeRows::rows().markSelected();
            }
        },
    .stop = removeMade,
};

Page madePage = {
    .title = "Everything I added",
    .opened = [](const Page & /*page*/) { MadeRows::rows().collect(); },
};
