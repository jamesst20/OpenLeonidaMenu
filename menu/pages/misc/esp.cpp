#include "misc/misc.hpp"

#include "common/screen_box.hpp"
#include "ol/box.hpp"

using namespace ol;

namespace {

bool markPeople;
bool markAnimals;
bool markVehicles;
bool showBoxes;
bool showLabels;
int32_t range; /* metres */

/* --- What to mark ---------------------------------------------------------------------------- */

struct Target {
    Entity entity;
    Vec3 position;
    float distance = 0.0F;
    uint32_t color = 0;
};

/* The nearest ones, with the nearest first. */
class TargetList {
  public:
    void clear() { size_ = 0; }

    void add(const Target &target) {
        if (size_ == most && target.distance >= targets_[most - 1].distance) {
            return;
        }
        int32_t place = size_ < most ? size_++ : most - 1;
        for (; place > 0 && targets_[place - 1].distance > target.distance; place--) {
            targets_[place] = targets_[place - 1];
        }
        targets_[place] = target;
    }

    [[nodiscard]] List<const Target> all() const { return {targets_, size_}; }

  private:
    static constexpr int32_t most = 24;

    Target targets_[most];
    int32_t size_ = 0;
};

TargetList targets;
Vec3 center;

void add(const Entity &entity, uint32_t color) {
    const Vec3 position = objectPosition(entity.object());
    targets.add({.entity = entity, .position = position, .distance = position.distance(center), .color = color});
}

/* Those in a vehicle are covered by it. */
void addPerson(const Entity &entity) {
    constexpr uint32_t peopleColor = 0xF2F2F2;
    constexpr uint32_t animalColor = 0x5CE07A;
    const Person person = entity.asPerson();
    const bool isAnimal = person.isAnimal();
    if ((isAnimal ? markAnimals : markPeople) && person.isAlive() && person.isOut() && !person.vehicle()) {
        add(entity, isAnimal ? animalColor : peopleColor);
    }
}

void addVehicle(const Entity &entity) {
    constexpr uint32_t vehicleColor = 0x58B4FF;
    add(entity, vehicleColor);
}

/* --- On the screen --------------------------------------------------------------------------- */

/* Metres from the middle to each side. */
struct HalfSize {
    float length;
    float width;
    float height;
};

/* Near enough for a box around it. */
HalfSize sizeOf(const VehicleInfo *info) {
    using enum VehicleKind;
    switch (info ? info->kind : Sedan) {
    case Motorcycle:
    case Bicycle:
        return {.length = 1.1F, .width = 0.4F, .height = 0.7F};
    case Truck:
    case Service:
    case Train:
    case Trailer:
        return {.length = 4.0F, .width = 1.3F, .height = 1.5F};
    case Boat:
        return {.length = 3.5F, .width = 1.3F, .height = 1.0F};
    case Helicopter:
    case Plane:
        return {.length = 5.0F, .width = 2.0F, .height = 1.6F};
    default:
        return {.length = 2.3F, .width = 1.0F, .height = 0.8F};
    }
}

bool findVehicle(const Target &target, const VehicleInfo *info, ScreenBox &box) {
    const HalfSize size = sizeOf(info);
    const Vec3 forward = target.entity.forward() * size.length;
    const Vec3 right = target.entity.right() * size.width;
    const Vec3 up = {.z = size.height};
    const Vec3 corners[] = {forward + right, forward - right, right - forward, Vec3{} - forward - right};
    for (const Vec3 &corner : corners) {
        if (!box.include(target.position + corner + up) || !box.include(target.position + corner - up)) {
            return false;
        }
    }
    return true;
}

bool findPerson(const Target &target, ScreenBox &box) {
    constexpr float toHead = 0.9F; /* metres from the middle */
    constexpr float toFeet = 1.0F;
    constexpr float width = 0.45F; /* of the height */
    if (!box.include(target.position + Vec3{.z = toHead}) || !box.include(target.position - Vec3{.z = toFeet})) {
        return false;
    }
    const float half = (box.bottom - box.top) * width * 0.5F * stageHeight / stageWidth;
    box.left -= half;
    box.right += half;
    return true;
}

/* --- Drawing --------------------------------------------------------------------------------- */

void drawLabel(const ScreenBox &box, const Target &target, const char *name) {
    char text[96];
    TextWriter out(text);
    if (*name != '\0') {
        out.append(name).append("  ");
    }
    out.append(static_cast<int32_t>(target.distance)).append(" m");
    writeBelow(box, text, target.color);
}

void mark(const Target &target, bool hasLabel) {
    const Vehicle vehicle = target.entity.asVehicle();
    const VehicleInfo *const info = vehicle ? infoOf(static_cast<VehicleModel>(vehicle.model())) : nullptr;
    ScreenBox box;
    if (!(vehicle ? findVehicle(target, info, box) : findPerson(target, box))) {
        return;
    }
    if (showBoxes) {
        drawOutline(box, target.color);
    }
    if (hasLabel) {
        drawLabel(box, target, info ? nameOf(*info) : "");
    }
}

void frame() {
    constexpr int32_t mostLabels = 12; /* leaves some lines of text for others */
    const Player player = Player::current();
    if (!player || (!markPeople && !markAnimals && !markVehicles)) {
        return;
    }
    const auto radius = static_cast<float>(range);
    center = player.position();
    targets.clear();
    if (markPeople || markAnimals) {
        eachNear(EntityKind::Person, radius, addPerson);
    }
    if (markVehicles) {
        eachNear(EntityKind::Vehicle, radius, addVehicle);
    }
    int32_t labels = 0;
    for (const Target &target : targets.all()) {
        mark(target, showLabels && labels++ < mostLabels);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr IntRange rangeRange = {.min = 25, .max = 300, .step = 25, .initial = 100};

constexpr Setting settings[] = {
    {"esp_people", markPeople, false}, {"esp_animals", markAnimals, false}, {"esp_vehicles", markVehicles, false},
    {"esp_boxes", showBoxes, true},    {"esp_labels", showLabels, true},    {"esp_range", range, rangeRange},
};

constexpr const OffsetId *markNeeds = needs<nearbyNeeds, menu::natives::screenPosition>;

constexpr Item items[] = {
    Toggle("People", markPeople).needs(markNeeds),
    Toggle("Animals", markAnimals).needs(markNeeds),
    Toggle("Vehicles", markVehicles).needs(markNeeds),
    Section("How"),
    Toggle("Boxes", showBoxes).needs(needs<menu::natives::drawBar>),
    Toggle("Names and distances", showLabels),
    Number("Range (m)", range, rangeRange),
};

} // namespace

const Feature espFeature = {.settings = settings, .frame = frame};

const Page espPage = {.title = "ESP Menu", .items = items};
