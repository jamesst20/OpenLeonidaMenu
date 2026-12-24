#include "spooner/around.hpp"

#include "common/catalog_name.hpp"
#include "common/fixed_list.hpp"
#include "common/model_name.hpp"
#include "common/screen_box.hpp"
#include "ol/box.hpp"
#include "spooner/objects.hpp"
#include "spooner/spooner.hpp"

using namespace ol;

namespace {

constexpr float reach = 40.0F; /* metres */

float distanceOf(const Entity &object) {
    return objectPosition(object.object()).distance(Player::current().position());
}

/* What people hold or wear stays theirs. */
bool isLoose(const Entity &object) {
    return !menu::natives::entityAttached.call<bool>(object);
}

/* --- Showing where they are ------------------------------------------------------------------ */

constexpr uint32_t nearestColor = 0xFFC83C;
constexpr uint32_t otherColor = 0xF2F2F2;

/* Returns false when a part of it is outside the picture. */
bool findBox(const Entity &object, ScreenBox &box) {
    const Bounds bounds = propBounds(object);
    const Vec3 place = objectPosition(object.object());
    const Vec3 right = object.right();
    const Vec3 forward = object.forward();
    const Vec3 up = {
        .x = (right.y * forward.z) - (right.z * forward.y),
        .y = (right.z * forward.x) - (right.x * forward.z),
        .z = (right.x * forward.y) - (right.y * forward.x),
    };
    constexpr uint32_t corners = 8;
    for (uint32_t corner = 0; corner < corners; corner++) {
        const float x = (corner & 1U) != 0 ? bounds.max.x : bounds.min.x;
        const float y = (corner & 2U) != 0 ? bounds.max.y : bounds.min.y;
        const float z = (corner & 4U) != 0 ? bounds.max.z : bounds.min.z;
        if (!box.include(place + (right * x) + (forward * y) + (up * z))) {
            return false;
        }
    }
    return static_cast<bool>(bounds);
}

/* A small box in its middle, for one that is too near to see all of it. */
bool findMiddle(const Entity &object, ScreenBox &box) {
    constexpr float half = 30.0F; /* on the stage */
    if (!box.include(objectPosition(object.object()))) {
        return false;
    }
    box.left -= half / stageWidth;
    box.right += half / stageWidth;
    box.top -= half / stageHeight;
    box.bottom += half / stageHeight;
    return true;
}

bool findOnScreen(const Entity &object, ScreenBox &box) {
    if (findBox(object, box)) {
        return true;
    }
    box = {};
    return findMiddle(object, box);
}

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
    out.append(isRight ? "" : "< ").append(static_cast<int32_t>(distanceOf(object))).append(" m");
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
    TextWriter(text).append(static_cast<int32_t>(distanceOf(object)), " m");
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
    eachNear(EntityKind::Object, reach, [](const Entity &object) {
        if (object.model() == wanted && isLoose(object)) {
            found.add(object);
        }
    });
    Entity nearest;
    for (const Entity &object : found) {
        if (!nearest || distanceOf(object) < distanceOf(nearest)) {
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
        eachNear(EntityKind::Object, reach, [](const Entity &object) {
            const uint64_t model = object.model();
            if (model != 0 && isLoose(object)) {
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
        Entity nearest;
        uint64_t model = 0;
        float distance = 0.0F; /* of the nearest one */
        int32_t count = 0;
        int32_t act = Go;
        char name[36] = {};
        char go[24] = {};
        const char *acts[End + 1] = {};
    };

    void add(const Entity &object, uint64_t model, float distance) {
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
        static Entity best;
        static float distance;
        wanted = model;
        best = {};
        distance = reach;
        eachNear(EntityKind::Object, reach, [](const Entity &object) {
            if (object.model() == wanted && distanceOf(object) < distance && isLoose(object)) {
                best = object;
                distance = distanceOf(object);
            }
        });
        return best;
    }

    static void removeAll(uint64_t model) {
        static uint64_t wanted;
        wanted = model;
        eachNear(EntityKind::Object, reach, [](const Entity &object) {
            if (object.model() == wanted && isLoose(object)) {
                object.remove();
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
            showHelp("There is none of these left nearby.");
        } else if (kind.act == Go) {
            goTo(object);
        } else if (kind.act == DeleteNearest) {
            object.remove();
        } else {
            removeAll(kind.model);
        }
    }

    static constexpr const OffsetId *rowNeeds =
        needs<nearbyNeeds, menu::natives::entityAttached, Entity::removeNeeds, Player::teleportNeeds, propNeeds>;

    FixedList<Kind, mostKinds> kinds_;
    Item items_[mostKinds + 1];
};

void frame() {
    if (areKnown(needs<nearbyNeeds, screenBoxNeeds, menu::natives::entityAttached>)) {
        ObjectKinds::found().markSelected();
    }
}

} // namespace

const Feature aroundFeature = {.frame = frame};

Page aroundPage = {
    .title = "Objects around me",
    .opened = [](const Page & /*page*/) { ObjectKinds::found().collect(); },
};
