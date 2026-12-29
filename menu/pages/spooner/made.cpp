#include "spooner/made.hpp"

#include "common/entity_box.hpp"
#include "common/entity_name.hpp"
#include "common/fixed_list.hpp"
#include "common/second_press.hpp"

using namespace ol;

namespace {

/* What is attached to something is a part of it, such as the saucer around a helicopter. */
bool isOnItsOwn(const Entity &entity) {
    return !menu::natives::entityAttached.call<bool>(entity);
}

Vec3 placeOf(const Entity &entity) {
    return objectPosition(entity.object());
}

int32_t distanceTo(const Entity &entity) {
    return static_cast<int32_t>(placeOf(entity).distance(Player::current().position()));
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
        showHelp("You are in it.");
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
                write(rows_[rows_.size() - 1]);
            }
        }
        items_[0] = Action("Look again", collectAgain).needs(needs<madeNeeds>);
        items_[1] = Action("Delete all of them", removeAll).needs(needs<madeNeeds>);
        for (int32_t i = 0; i < rows_.size(); i++) {
            items_[first + i] = Choice(rows_[i].label, rows_[i].act, acts)
                                    .with(&rows_[i])
                                    .onConfirm(use)
                                    .needs(needs<madeNeeds, natives::entityMove>);
        }
        if (rows_.isEmpty()) {
            items_[first] = Info("Nothing", [](TextWriter &out) { out.append("spawned yet"); });
        }
        madePage.items = {items_, first + (rows_.isEmpty() ? 1 : rows_.size())};
    }

    /* While the cursor is on one, the player sees which it is. */
    void markSelected() const {
        constexpr uint32_t color = 0xFFC83C;
        constexpr float line = 8.0F;
        const Item *const selected = selectedItem();
        for (int32_t i = 0; i < rows_.size(); i++) {
            ScreenBox box;
            if (selected == &items_[first + i] && rows_[i].entity && findOnScreen(rows_[i].entity, box)) {
                char text[24];
                TextWriter(text).append(distanceTo(rows_[i].entity), " m");
                drawOutline(box, color, line);
                writeBelow(box, text, color);
            }
        }
    }

    static MadeRows &rows() {
        static MadeRows all;
        return all;
    }

  private:
    static constexpr int32_t most = 128;
    static constexpr int32_t first = 2; /* below the actions */

    enum Act : uint8_t { Go, Bring, Delete };

    static constexpr const char *acts[] = {"Go there", "Bring here", "Delete", nullptr};

    struct Row {
        Entity entity;
        int32_t act = Go;
        char label[48] = {};
    };

    static void write(Row &row) {
        TextWriter out(row.label);
        writeEntityName(out, row.entity);
        out.append(" (", distanceTo(row.entity), " m)");
    }

    static void collectAgain() { rows().collect(); }

    static void removeAll() {
        static SecondPress press;
        if (rows().rows_.isEmpty()) {
            showHelp("Nothing to delete.");
        } else if (press.confirms("Press again to delete all of them.")) {
            for (const Row &row : rows().rows_) {
                row.entity.remove();
            }
            rows().collect();
        }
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
            showHelp("You are in it.");
        }
    }

    FixedList<Row, most> rows_;
    Item items_[first + most];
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
    .title = "Everything I spawned",
    .opened = [](const Page & /*page*/) { MadeRows::rows().collect(); },
};
