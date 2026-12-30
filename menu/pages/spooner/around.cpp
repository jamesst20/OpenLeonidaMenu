#include "spooner/around.hpp"

#include "common/catalog_name.hpp"
#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"
#include "common/model_name.hpp"
#include "common/near_list.hpp"
#include "common/screen_box.hpp"
#include "ol/box.hpp"
#include "spooner/objects.hpp"
#include "spooner/spooner.hpp"

using namespace ol;

namespace {

constexpr float reach = 40.0F; /* metres */

float distanceOf(uintptr_t object) {
    return objectPosition(object).distance(Player::current().position());
}

/* --- Showing where they are ------------------------------------------------------------------ */

/* At the bottom, for one that the camera does not show. The sides may be under the menu. */
void pointTo(const Entity &object) {
    constexpr float y = 1960.0F;
    constexpr float width = 500.0F;
    constexpr float height = 80.0F;
    constexpr int32_t size = 56;
    constexpr uint32_t white = 0xFFFFFF;
    const Vec3 forward = cameraForward();
    const Vec3 right = {.x = forward.y, .y = -forward.x};
    const bool isRight = right.dot(objectPosition(object.object()) - cameraPosition()) > 0.0F;
    char text[24];
    ShownWriter out(text);
    out.append(isRight ? "" : "< ").append(static_cast<int32_t>(distanceOf(object.object())), MenuText{" m"});
    out.append(isRight ? " >" : "");
    const TextBox place = {
        .x = (stageWidth - width) * 0.5F,
        .y = y,
        .width = width,
        .height = height,
        .align = Align::Center,
    };
    const TextSpan spans[] = {{.text = text, .size = size, .color = white}};
    showOverlayText(place, spans);
}

/* All objects of a kind, with the nearest one in another color. */
void pointAtAll(uint64_t model) {
    static uint64_t wanted;
    wanted = model;
    const NearEntities found = findNear(
        EntityKind::Object, reach, [](uintptr_t object) { return modelOf(object) == wanted && !isAttached(object); });
    for (const Entity &object : found) {
        showArrow(object, object == found[0] ? Arrow::Chosen : Arrow::Other);
    }
    ScreenPoint point;
    if (!found.isEmpty() && !findPoint(objectPosition(found[0].object()), point)) {
        pointTo(found[0]);
    }
}

/* --- The list -------------------------------------------------------------------------------- */

/* The kinds of objects that were near when the page was opened, the nearest first. */
class ObjectKinds {
  public:
    void collect() {
        kinds_.clear();
        eachObjectNear(EntityKind::Object, reach, [](uintptr_t object) {
            const uint64_t model = modelOf(object);
            if (model != 0 && !isAttached(object)) {
                found().add(object, model, distanceOf(object));
            }
        });
        writeRows();
        aroundPage.items = {items_, kinds_.size() + 1};
    }

    /* While the cursor is on a kind, the player sees which objects it means. */
    void markSelected() const {
        const Item *const selected = selectedItem();
        for (int32_t i = 0; i < kinds_.size(); i++) {
            if (selected == &items_[i]) {
                pointAtAll(kinds_[i].model);
            }
        }
    }

    static ObjectKinds &found() {
        static ObjectKinds kinds;
        return kinds;
    }

  private:
    static constexpr int32_t mostKinds = 48;

    enum Act : uint8_t { Go, Copy, DeleteNearest, DeleteAll };

    static constexpr const char *acts[] = {"Go there", "Make a copy", "Remove the nearest", "Remove all", nullptr};

    struct Kind {
        uintptr_t nearest = 0; /* when the list was made */
        uint64_t model = 0;
        float distance = 0.0F; /* of the nearest one */
        int32_t count = 0;
        int32_t act = Go;
        char name[48] = {};
    };

    void add(uintptr_t object, uint64_t model, float distance) {
        int32_t count = 1;
        for (int32_t i = 0; i < kinds_.size(); i++) {
            if (kinds_[i].model != model) {
                continue;
            }
            count += kinds_[i].count;
            if (kinds_[i].distance <= distance) {
                kinds_[i].count = count;
                return;
            }
            kinds_.remove(i);
            break;
        }
        int32_t to = 0;
        while (to < kinds_.size() && kinds_[to].distance <= distance) {
            to++;
        }
        if (kinds_.isFull()) {
            if (to == kinds_.size()) {
                return;
            }
            kinds_.remove(kinds_.size() - 1); /* the farthest */
        }
        kinds_.insert(to, {.nearest = object, .model = model, .distance = distance, .count = count});
    }

    void writeRows() {
        for (int32_t i = 0; i < kinds_.size(); i++) {
            Kind &kind = kinds_[i];
            TextWriter name(kind.name);
            if (const char *const known = nameIn(objectGroups, kind.model)) {
                name.append(known);
            } else if (!writeModelName(name, kind.nearest)) {
                name.append(Hex{kind.model});
            }
            if (kind.count > 1) {
                name.append(" x", kind.count);
            }
            name.append(" (", static_cast<int32_t>(kind.distance), " m)");
            items_[i] = Choice(kind.name, kind.act, acts).onConfirm(use).with(&kind).needs(rowNeeds);
        }
        items_[kinds_.size()] =
            Action("Look again", [] { found().collect(); }).needs(rowNeeds).about("Fills this list again");
    }

    /* Looks for them again, because the world has changed since the page was opened. */
    static Entity nearest(uint64_t model) {
        static uint64_t wanted;
        static uintptr_t best;
        static float distance;
        wanted = model;
        best = 0;
        distance = reach;
        eachObjectNear(EntityKind::Object, reach, [](uintptr_t object) {
            if (modelOf(object) == wanted && distanceOf(object) < distance && !isAttached(object)) {
                best = object;
                distance = distanceOf(object);
            }
        });
        return Entity::of(best);
    }

    static void removeAll(uint64_t model) {
        static uint64_t wanted;
        wanted = model;
        eachObjectNear(EntityKind::Object, reach, [](uintptr_t object) {
            if (modelOf(object) == wanted && !isAttached(object)) {
                removeObject(object);
            }
        });
    }

    /* Beside it, on the side where the player is now. */
    static void goTo(const Entity &object) {
        constexpr float beside = 1.5F; /* metres */
        constexpr float middle = 1.0F; /* of the player, above the ground */
        const Vec3 place = objectPosition(object.object());
        Vec3 side = Player::current().position() - place;
        side.z = 0.0F;
        const float length = side.length();
        const Vec3 step = length > 0.0F ? side * (beside / length) : Vec3{.x = beside};
        Player::teleport(place + step + Vec3{.z = middle});
    }

    static void use(const Item &item) {
        const auto &kind = item.context<Kind>();
        if (kind.act == Copy) {
            spawnObject(kind.model);
            return;
        }
        const Entity object = nearest(kind.model);
        if (!object) {
            showProblem("There are none of these left nearby.");
        } else if (kind.act == Go) {
            goTo(object);
        } else if (kind.act == DeleteNearest) {
            object.remove();
        } else {
            removeAll(kind.model);
        }
    }

    static constexpr const OffsetId *rowNeeds =
        needs<nearbyNeeds, menu::addresses::entityAttachment, Entity::removeNeeds, Player::teleportNeeds, propNeeds>;

    FixedList<Kind, mostKinds> kinds_;
    Item items_[mostKinds + 1];
};

void frame() {
    if (areKnown(needs<nearbyNeeds, arrowNeeds, menu::natives::screenPosition, menu::addresses::entityAttachment>)) {
        ObjectKinds::found().markSelected();
    }
}

} // namespace

const Feature aroundFeature = {.frame = frame};

Page aroundPage = {
    .title = "Copy or remove objects",
    .opened = [](const Page & /*page*/) { ObjectKinds::found().collect(); },
};
