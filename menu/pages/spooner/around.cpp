#include "spooner/around.hpp"

#include "common/catalog_name.hpp"
#include "common/entity_box.hpp"
#include "common/entity_data.hpp"
#include "common/fixed_list.hpp"
#include "common/model_name.hpp"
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

constexpr uint32_t nearestColor = 0xFFC83C;
constexpr uint32_t otherColor = 0xF2F2F2;

/* At the bottom, for one that the camera does not show. The sides may be under the menu. */
void pointTo(const Entity &object) {
    constexpr float y = 1960.0F;
    constexpr float width = 500.0F;
    constexpr float height = 80.0F;
    constexpr int32_t size = 56;
    const Vec3 forward = cameraForward();
    const Vec3 right = {.x = forward.y, .y = -forward.x};
    const bool isRight = right.dot(objectPosition(object.object()) - cameraPosition()) > 0.0F;
    char text[24];
    TextWriter out(text);
    out.append(isRight ? "" : "< ").append(static_cast<int32_t>(distanceOf(object.object()))).append(" m");
    out.append(isRight ? " >" : "");
    const TextBox place = {
        .x = (stageWidth - width) * 0.5F,
        .y = y,
        .width = width,
        .height = height,
        .align = Align::Center,
    };
    const TextSpan spans[] = {{.text = text, .size = size, .color = nearestColor}};
    showOverlayText(place, spans);
}

void markNearest(const Entity &object) {
    constexpr float line = 8.0F;
    ScreenBox box;
    if (!findOnScreen(object, box)) {
        pointTo(object);
        return;
    }
    char text[24];
    TextWriter(text).append(static_cast<int32_t>(distanceOf(object.object())), " m");
    drawOutline(box, nearestColor, line);
    writeBelow(box, text, nearestColor);
}

/* Around all objects of a kind, with the nearest one in another colour. */
void markAll(uint64_t model) {
    constexpr int32_t most = 24;
    static uint64_t wanted;
    static FixedList<Entity, most> found;
    wanted = model;
    found.clear();
    eachObjectNear(EntityKind::Object, reach, [](uintptr_t object) {
        if (modelOf(object) == wanted && !isAttached(object) && !found.isFull()) {
            found.add(Entity::of(object));
        }
    });
    Entity nearest;
    for (const Entity &object : found) {
        if (!nearest || distanceOf(object.object()) < distanceOf(nearest.object())) {
            nearest = object;
        }
    }
    for (const Entity &object : found) {
        ScreenBox box;
        if (object != nearest && findOnScreen(object, box)) {
            drawOutline(box, otherColor);
        }
    }
    if (nearest) {
        markNearest(nearest);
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
            if (selected == &items_[i + 1]) {
                markAll(kinds_[i].model);
            }
        }
    }

    static ObjectKinds &found() {
        static ObjectKinds kinds;
        return kinds;
    }

  private:
    static constexpr int32_t mostKinds = 48;

    enum Act : uint8_t { Go, Copy, DeleteNearest, DeleteAll, End };

    struct Kind {
        uintptr_t nearest = 0; /* when the list was made */
        uint64_t model = 0;
        float distance = 0.0F; /* of the nearest one */
        int32_t count = 0;
        int32_t act = Go;
        char name[36] = {};
        char go[24] = {};
        const char *acts[End + 1] = {};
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
        items_[0] = Action("Look again", [] { found().collect(); }).needs(rowNeeds);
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
            TextWriter(kind.go).append("Go there (", static_cast<int32_t>(kind.distance), " m)");
            kind.acts[Go] = kind.go;
            kind.acts[Copy] = "Make a copy";
            kind.acts[DeleteNearest] = "Delete the nearest";
            kind.acts[DeleteAll] = "Delete all";
            items_[i + 1] = Choice(kind.name, kind.act, kind.acts).onConfirm(use).with(&kind).needs(rowNeeds);
        }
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
            showProblem("There is none of these left nearby.");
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
    if (areKnown(needs<nearbyNeeds, screenBoxNeeds, menu::addresses::entityAttachment>)) {
        ObjectKinds::found().markSelected();
    }
}

} // namespace

const Feature aroundFeature = {.frame = frame};

Page aroundPage = {
    .title = "Copy an object from here",
    .opened = [](const Page & /*page*/) { ObjectKinds::found().collect(); },
};
