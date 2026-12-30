#include "common/near_list.hpp"

#include "common/entity_name.hpp"

using namespace ol;

namespace {

NearList *opened; /* the last one, which is the one that the player sees */

class Finder {
  public:
    static NearEntities find(EntityKind kind, float radius, IsWanted isWanted) {
        static Finder finder;
        static Finder *current;
        current = &finder;
        finder.found_.clear();
        finder.isWanted_ = isWanted;
        eachObjectNear(kind, radius, [](uintptr_t object) {
            if (!current->isWanted_ || current->isWanted_(object)) {
                current->add({.object = object, .distance = distanceOf(object)});
            }
        });
        NearEntities entities;
        for (const Found &each : finder.found_) {
            entities.add(Entity::of(each.object));
        }
        return entities;
    }

  private:
    struct Found {
        uintptr_t object = 0;
        float distance = 0.0F;
    };

    static float distanceOf(uintptr_t object) { return objectPosition(object).distance(Player::current().position()); }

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

    FixedList<Found, mostNear> found_;
    IsWanted isWanted_ = nullptr;
};

} // namespace

NearEntities findNear(EntityKind kind, float radius, IsWanted isWanted) {
    return Finder::find(kind, radius, isWanted);
}

int32_t metresTo(const Entity &entity) {
    return static_cast<int32_t>(objectPosition(entity.object()).distance(Player::current().position()));
}

void writeNear(TextWriter &out, const Entity &entity) {
    writeEntityName(out, entity);
    out.append(" (", metresTo(entity), " m)");
}

void markNear(const Entity &entity) {
    constexpr float line = 8.0F;
    ScreenBox box;
    if (entity && findOnScreen(entity, box)) {
        char text[24];
        TextWriter(text).append(metresTo(entity), " m");
        drawOutline(box, nearColor, line);
        writeBelow(box, text, nearColor);
    }
}

void NearList::open(Page &page, const Rules &rules) {
    opened = this;
    page_ = &page;
    rules_ = rules;
    collect();
}

void NearList::collect() {
    rows_.clear();
    int32_t used = 0;
    for (const Entity &entity : findNear(rules_.kind, rules_.radius, rules_.isWanted)) {
        rows_.add({.entity = entity});
        Row &row = rows_[rows_.size() - 1];
        TextWriter label(row.label);
        writeNear(label, entity);
        items_[used++] = rules_.itemFor(row).with(&row).needs(rules_.needs);
    }
    if (rows_.isEmpty()) {
        items_[used++] = Info("Nothing", [](TextWriter &out) { out.append("near you"); });
    }
    items_[used++] = Action("Look again", [] { opened->collect(); }).needs(rules_.needs).about("Fills this list again");
    page_->items = {items_, used};
}

bool NearList::markSelected() const {
    const Item *const selected = selectedItem();
    if (!page_ || selected < page_->items.begin() || selected >= page_->items.end()) {
        return false;
    }
    const auto place = static_cast<int32_t>(selected - page_->items.begin());
    if (place < rows_.size()) {
        markNear(rows_[place].entity);
    }
    return true;
}
