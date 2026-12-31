#include "misc/misc.hpp"

#include "common/arrow.hpp"
#include "common/entity_box.hpp"
#include "common/fight.hpp"
#include "common/glow.hpp"
#include "common/skeleton.hpp"
#include "ol/box.hpp"

using namespace ol;

namespace {

bool markPeople;
bool markAnimals;
bool markVehicles;
bool markDead;
bool showGlow;
bool onlyHidden;
bool showBoxes;
bool showSkeletons;
bool showHeads;
bool showLabels;
bool showHealth;
bool showWeapons;
int32_t linesFrom;
int32_t color;
uint32_t ownColor;
int32_t thickness; /* on the stage */
int32_t range;     /* metres */
int32_t mostMarks = 1;

constexpr const char *lineNames[] = {"Off", "From the top", "From the middle", "From the bottom", nullptr};

constexpr const char *colorNames[] = {
    "By kind", "Friend or enemy", "White", "Red", "Green", "Blue", "Yellow", "Pink", "Own colour", nullptr,
};
constexpr uint32_t colors[] = {
    0xF2F2F2, 0xFF4040, 0x40E060, 0x4090FF, 0xFFD040, 0xFF60C0,
};

namespace colorChoice {

constexpr int32_t bySide = 1;
constexpr int32_t firstColor = 2;
constexpr int32_t own = firstColor + count(colors);

} // namespace colorChoice

static_assert(count(colorNames) == colorChoice::own + 2, "one name for each colour");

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
        const int32_t room = mostMarks;
        if (size_ == room && target.distance >= targets_[room - 1].distance) {
            return;
        }
        int32_t place = size_ < room ? size_++ : room - 1;
        for (; place > 0 && targets_[place - 1].distance > target.distance; place--) {
            targets_[place] = targets_[place - 1];
        }
        targets_[place] = target;
    }

    [[nodiscard]] List<const Target> all() const { return {targets_, size_}; }

    static constexpr int32_t most = 32;

  private:
    Target targets_[most];
    int32_t size_ = 0;
};

TargetList targets;
Vec3 center;

/* Only for a choice that is the same for all. */
uint32_t chosenColor(const Item & /*item*/) {
    if (color == colorChoice::own) {
        return ownColor;
    }
    return color >= colorChoice::firstColor ? colors[color - colorChoice::firstColor] : noColor;
}

/* `usual` is the colour for its kind. */
uint32_t colorOf(const Entity &entity, uint32_t usual) {
    if (color == colorChoice::own) {
        return ownColor;
    }
    if (color >= colorChoice::firstColor) {
        return colors[color - colorChoice::firstColor];
    }
    if (const Person person = entity.asPerson(); person && color == colorChoice::bySide) {
        constexpr uint32_t enemy = 0xFF4040;
        constexpr uint32_t fellow = 0x40E060;
        if (isAgainstPlayer(person)) {
            return enemy;
        }
        return isFriend(person) ? fellow : usual;
    }
    return usual;
}

void add(const Entity &entity, uint32_t usualColor) {
    targets.add({
        .entity = entity,
        .distance = objectPosition(entity.object()).distance(center),
        .color = colorOf(entity, usualColor),
    });
}

/* Those in a vehicle are covered by it. */
void addPerson(const Entity &entity) {
    constexpr uint32_t peopleColor = 0xF2F2F2;
    constexpr uint32_t animalColor = 0x5CE07A;
    const Person person = entity.asPerson();
    const bool isAnimal = person.isAnimal();
    const bool isWanted = (isAnimal ? markAnimals : markPeople) && (markDead || person.isAlive());
    if (isWanted && person.isOut() && !person.vehicle()) {
        add(entity, isAnimal ? animalColor : peopleColor);
    }
}

void addVehicle(const Entity &entity) {
    constexpr uint32_t vehicleColor = 0x58B4FF;
    add(entity, vehicleColor);
}

Glow glow;

/* --- Drawing --------------------------------------------------------------------------------- */

void drawLabel(const ScreenBox &box, const Target &target) {
    char text[96];
    ShownWriter out(text);
    if (showLabels) {
        const Vehicle vehicle = target.entity.asVehicle();
        const VehicleInfo *const info = vehicle ? infoOf(static_cast<VehicleModel>(vehicle.model())) : nullptr;
        out.append(info ? nameOf(*info) : "", info ? "  " : "");
        out.append(static_cast<int32_t>(target.distance)).append(MenuText{" m"});
    }
    if (const Person person = target.entity.asPerson(); person && showWeapons) {
        const WeaponInfo *const weapon = infoOf(person.inventory().currentWeapon());
        if (weapon) {
            out.append(showLabels ? "  " : "", nameOf(*weapon));
        }
    }
    writeBelow(box, text, target.color);
}

uint32_t healthColor(float part) {
    constexpr uint32_t healthy = 0x40E060;
    constexpr uint32_t hurt = 0xFFD040;
    constexpr uint32_t dying = 0xFF4040;
    if (part > 0.6F) {
        return healthy;
    }
    return part > 0.3F ? hurt : dying;
}

/* From 0 to 1. */
float healthOf(const Person &person) {
    return clamp(static_cast<float>(person.health()) / static_cast<float>(person.maxHealth()), 0.0F, 1.0F);
}

void drawLineTo(const ScreenPoint &end, uint32_t lineColor) {
    constexpr ScreenPoint starts[] = {{.x = 0.5F, .y = 0.0F}, {.x = 0.5F, .y = 0.5F}, {.x = 0.5F, .y = 1.0F}};
    static_assert(count(starts) + 2 == count(lineNames), "a start for each name");
    drawLine(starts[linesFrom - 1], end, lineColor, static_cast<float>(thickness));
}

/* What is drawn at a head. From there up: the circle, the health, the arrow. */
class HeadMarks {
  public:
    HeadMarks() = default;

    /* Without a box around the person, `box` is nullptr. */
    HeadMarks(const Person &person, bool isNear, const ScreenBox *box) : person_(person) {
        const bool wantsCircle = showHeads && isNear;
        const bool wantsMeter = showHealth && person.maxHealth() > 0;
        if ((!wantsCircle && !wantsMeter) || !findHead(person, head_)) {
            return;
        }
        hasCircle_ = wantsCircle && head_.hasBone;
        hasMeter_ = wantsMeter;
        end_ = {.x = head_.circle.middle.x, .y = head_.top()};
        if (hasCircle_) {
            end_.y -= static_cast<float>(thickness) * 0.5F / stageHeight;
        }
        if (hasMeter_) {
            placeMeter(box);
        }
    }

    explicit operator bool() const { return hasCircle_ || hasMeter_; }

    /* The middle of the top of all of it. */
    [[nodiscard]] const ScreenPoint &end() const { return end_; }

    void raiseArrow() const {
        constexpr float gap = 8.0F / stageHeight;
        ::raiseArrow(person_, head_.heightAt(end_.y - gap));
    }

    void draw(uint32_t circleColor) const {
        if (hasCircle_) {
            drawCircle(head_.circle, circleColor, static_cast<float>(thickness));
        }
        if (hasMeter_) {
            const float health = healthOf(person_);
            drawMeter(meter_, health, healthColor(health));
        }
    }

  private:
    /* Not across the upper side of the box, which is about as high as the head of a person who stands. */
    void placeMeter(const ScreenBox *box) {
        meter_ = meterAbove(end_, head_.metre);
        if (box && meter_.bottom > box->top - (end_.y - meter_.bottom) &&
            meter_.top < box->top + (static_cast<float>(thickness) / stageHeight)) {
            meter_ = meterAbove({.x = end_.x, .y = box->top}, head_.metre);
        }
        end_.y = meter_.top;
    }

    Person person_;
    HeadView head_;
    ScreenBox meter_;
    ScreenPoint end_;
    bool hasCircle_ = false;
    bool hasMeter_ = false;
};

/* `isNear` is for what takes many lines or texts, of which the game has only so many in each frame. */
void mark(const Target &target, bool isNear) {
    const auto line = static_cast<float>(thickness);
    const Person person = target.entity.asPerson();
    ScreenBox box;
    const bool hasBox = findBox(target.entity, box);
    const HeadMarks head = person ? HeadMarks(person, isNear, showBoxes && hasBox ? &box : nullptr) : HeadMarks();
    if (head) {
        head.raiseArrow();
    }
    if (hasBox) {
        if (showBoxes) {
            drawOutline(box, target.color, line);
        }
        if (linesFrom == 1 && head) {
            drawLineTo(head.end(), target.color);
        } else if (linesFrom != 0) {
            drawLineTo({.x = (box.left + box.right) * 0.5F, .y = linesFrom == 1 ? box.top : box.bottom}, target.color);
        }
        if (person && showSkeletons && isNear) {
            drawSkeleton(person, target.color, line);
        }
    }
    head.draw(target.color);
    if (hasBox && isNear && (showLabels || showWeapons)) {
        drawLabel(box, target);
    }
}

void frame() {
    constexpr int32_t mostNear = 8;
    lowerArrows();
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
    int32_t marked = 0;
    const bool isGlowing = showGlow && areKnown(needs<glowNeeds>);
    for (const Target &target : targets.all()) {
        if (isGlowing) {
            glow.show(target.entity, target.color, onlyHidden);
        }
        mark(target, marked++ < mostNear);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr IntRange rangeRange = {.min = 25, .max = 300, .step = 25, .initial = 100};
constexpr IntRange thicknessRange = {.min = 2, .max = 16, .step = 2, .initial = 4};
constexpr IntRange mostRange = {.min = 4, .max = TargetList::most, .step = 4, .initial = 24};

constexpr Setting settings[] = {
    {"esp_people", markPeople, false},      {"esp_animals", markAnimals, false},
    {"esp_vehicles", markVehicles, false},  {"esp_boxes", showBoxes, true},
    {"esp_labels", showLabels, true},       {"esp_range", range, rangeRange},
    {"esp_dead", markDead, false},          {"esp_skeletons", showSkeletons, false},
    {"esp_heads", showHeads, false},        {"esp_health", showHealth, false},
    {"esp_weapons", showWeapons, false},    {"esp_lines", linesFrom, lineNames, 0},
    {"esp_color", color, colorNames, 0},    {"esp_thickness", thickness, thicknessRange},
    {"esp_most", mostMarks, mostRange},     {"esp_glow", showGlow, false},
    {"esp_glow_hidden", onlyHidden, false}, {"esp_own_color", ownColor, 0x00E5FF},
};

constexpr const OffsetId *barNeeds = needs<screenBoxNeeds>;
constexpr const OffsetId *markNeeds = needs<nearbyNeeds, menu::natives::screenPosition>;

bool marksSomething() {
    return markPeople || markAnimals || markVehicles;
}

bool isGlowOn() {
    return marksSomething() && showGlow;
}

bool hasOwnColor() {
    return marksSomething() && color == colorChoice::own;
}

constexpr Item items[] = {
    Toggle("People", markPeople).needs(markNeeds).about("You see where they are, also behind walls"),
    Toggle("Animals", markAnimals).needs(markNeeds).about("You see where they are, also behind walls"),
    Toggle("Vehicles", markVehicles)
        .foundBy("cars")
        .needs(markNeeds)
        .about("You see where they are, also behind walls"),
    Toggle("The dead too", markDead)
        .partOf(marksSomething)
        .needs(markNeeds)
        .about("Also marks people and animals that are dead"),
    Number("How far", range, rangeRange, " m").partOf(marksSomething).about("Nobody further away is marked"),
    Number("How many at once", mostMarks, mostRange)
        .partOf(marksSomething)
        .about("Only the nearest ones are marked; fewer is better for the frame rate"),
    Section("What to draw"),
    Toggle("Glow through walls", showGlow)
        .foundBy("x-ray outlines silhouettes")
        .partOf(marksSomething)
        .needs(needs<glowNeeds>)
        .about("They shine in their colour; it rests while you use Focus"),
    Toggle("Only behind walls", onlyHidden)
        .partOf(isGlowOn)
        .needs(needs<glowNeeds>)
        .about("Whoever you can see does not glow"),
    Toggle("Boxes", showBoxes).partOf(marksSomething).needs(barNeeds).about("A box around each one"),
    Toggle("Skeletons", showSkeletons)
        .partOf(marksSomething)
        .needs(needs<skeletonNeeds>)
        .about("Only for the 8 nearest ones"),
    Toggle("Circle around the head", showHeads)
        .partOf(marksSomething)
        .needs(needs<skeletonNeeds>)
        .about("Only for the 8 nearest ones"),
    Choice("Lines to them", linesFrom, lineNames)
        .partOf(marksSomething)
        .needs(barNeeds)
        .about("Where on the screen the lines start"),
    Toggle("Health", showHealth)
        .partOf(marksSomething)
        .needs(needs<screenBoxNeeds, natives::entityHealth, natives::pedMaxHealth>)
        .about("A bar above the head shows how much they have left"),
    Toggle("Names and distances", showLabels)
        .partOf(marksSomething)
        .about("Only for the 8 nearest ones; names only for vehicles"),
    Toggle("Weapon in their hands", showWeapons)
        .partOf(marksSomething)
        .needs(needs<Inventory::weaponNeeds>)
        .about("Only for the 8 nearest ones"),
    Section("Look"),
    Choice("Colour", color, colorNames)
        .partOf(marksSomething)
        .color(chosenColor)
        .about("By kind: another colour for people, animals and vehicles"),
    ColorPicker("Own colour", ownColor).partOf(hasOwnColor).about("For everything that is marked"),
    Number("Thickness", thickness, thicknessRange)
        .partOf(marksSomething)
        .needs(barNeeds)
        .about("Of the boxes and lines"),
};

} // namespace

const Feature espFeature = {
    .settings = settings,
    .init = [] { glow = {}; },
    .background = [] { glow.update(); },
    .frame = frame,
    .stop =
        [] {
            showGlow = false;
            return glow.isGone();
        },
};

const Page espPage = {.title = "ESP", .items = items};
