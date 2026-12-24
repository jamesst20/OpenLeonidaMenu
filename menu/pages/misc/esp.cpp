#include "misc/misc.hpp"

#include "common/entity_box.hpp"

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
    targets.add({.entity = entity, .distance = objectPosition(entity.object()).distance(center), .color = color});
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
    ScreenBox box;
    if (!findBox(target.entity, box)) {
        return;
    }
    if (showBoxes) {
        drawOutline(box, target.color);
    }
    if (hasLabel) {
        const Vehicle vehicle = target.entity.asVehicle();
        const VehicleInfo *const info = vehicle ? infoOf(static_cast<VehicleModel>(vehicle.model())) : nullptr;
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
