#include "vehicle/customize.hpp"

#include "common/natural_order.hpp"
#include "vehicle/looks.hpp"
#include "vehicle/part_room.hpp"

using namespace ol;

namespace {

/* Which parts a page offers. */
enum class Offer : uint8_t {
    Fitting,    /* the ones for this model */
    All,        /* every one in the game, since they fit everywhere */
    AllIfThere, /* the same, on a vehicle that has the slot at all */
};

/* How the player picks one of them. */
enum class Control : uint8_t {
    List,   /* on a page of its own */
    Choice, /* in place, for a few that have names */
    Slider, /* in place, for sizes and others that are only numbers */
};

struct Slot {
    const char *label;
    PartSlot slot;
    bool isRemovable = true;
    Offer offer = Offer::Fitting;
    Control control = Control::List;
};

struct Group {
    const char *name;
    uint32_t icon;
    List<const Slot> slots;
};

// NOLINTBEGIN(modernize-use-designated-initializers): tables in the order of Slot
constexpr Slot wheels[] = {
    {"Rims", PartSlot::Rims, false},
    {"Rear rims", PartSlot::RearRims},
    {"Rim size", PartSlot::RimSize, true, Offer::All, Control::Slider},
    {"Rim colour", PartSlot::RimColour},
    {"Rim layout", PartSlot::RimLayout},
    {"Rim finish", PartSlot::RimFinish},
    {"Tyres", PartSlot::Tyres, false},
    {"Tyre lettering", PartSlot::TyreLetters, true, Offer::All},
    {"Tyre shape", PartSlot::TyreShape, false},
    {"Rear tyre shape", PartSlot::RearTyreShape},
    {"Brake discs", PartSlot::BrakeDiscs, false},
    {"Rear brake discs", PartSlot::RearBrakeDiscs},
    {"Calipers", PartSlot::Calipers, false},
    {"Front calipers", PartSlot::FrontCalipers},
    {"Rear calipers", PartSlot::RearCalipers},
    {"Caliper colour", PartSlot::CaliperColour, true, Offer::All},
    {"Sprocket", PartSlot::Sprocket},
};

constexpr Slot body[] = {
    {"Body kit", PartSlot::BodyKit},
    {"Front bumper", PartSlot::FrontBumper},
    {"Rear bumper", PartSlot::RearBumper},
    {"Canards", PartSlot::Canards},
    {"Bullbars", PartSlot::Bullbars},
    {"Splitter", PartSlot::Splitter},
    {"Side skirts", PartSlot::SkirtSplitter},
    {"Skirts", PartSlot::Skirts},
    {"Sidesteps", PartSlot::Sidesteps},
    {"Diffuser", PartSlot::Diffuser},
    {"Skid plate", PartSlot::Skidplate},
    {"Exhaust", PartSlot::Exhaust},
    {"Exhaust finish", PartSlot::ExhaustFinish},
    {"Exhaust flame", PartSlot::ExhaustFlame, true, Offer::All, Control::Choice},
    {"Bonnet", PartSlot::Bonnet},
    {"Bonnet catches", PartSlot::BonnetCatches},
    {"Intakes", PartSlot::Intakes},
    {"Snorkel", PartSlot::Snorkel},
    {"Grill", PartSlot::Grill},
    {"Wings", PartSlot::Wings},
    {"Mirrors", PartSlot::Mirrors},
    {"Mirror finish", PartSlot::MirrorFinish},
    {"Doors", PartSlot::Doors},
    {"Front doors", PartSlot::FrontDoors},
    {"Roof", PartSlot::Roof},
    {"Roof scoops", PartSlot::RoofScoops},
    {"Roof rack", PartSlot::RoofRack},
    {"Roof accessories", PartSlot::RoofAccessories},
    {"Spoiler", PartSlot::Spoiler},
    {"Boot", PartSlot::Boot},
    {"Truck bed", PartSlot::Truckbed},
    {"Truck bed bars", PartSlot::TruckbedAccessories},
    {"Truck bed spare wheel", PartSlot::TruckbedExtras},
    {"Wheelie bar", PartSlot::WheelieBar},
    {"Handlebars", PartSlot::Handlebars, false},
    {"Handguards", PartSlot::Handguards},
    {"Forks", PartSlot::Forks},
    {"Windshield", PartSlot::Windshield},
    {"Front mudguard", PartSlot::FrontMudguard},
    {"Rear mudguard", PartSlot::RearMudguard},
    {"Front fairing", PartSlot::FrontFairing},
    {"Rear fairing", PartSlot::RearFairing},
    {"Sump guard", PartSlot::Sumpguard},
    {"Sissy bar", PartSlot::Sissybar},
    {"Saddlebags", PartSlot::Saddlebags},
    {"Fuel cap", PartSlot::FuelTank},
};

constexpr Slot lights[] = {
    {"Headlights", PartSlot::Headlights},
    {"Headlight tint", PartSlot::HeadlightTint, true, Offer::All, Control::Choice},
    {"Tail light tint", PartSlot::TailLightTint, true, Offer::All, Control::Slider},
    {"Front neon", PartSlot::FrontNeonColour, true, Offer::All, Control::Choice},
    {"Side neon", PartSlot::SideNeonColour, true, Offer::All, Control::Choice},
    {"Rear neon", PartSlot::RearNeonColour, true, Offer::All, Control::Choice},
    {"Front lights", PartSlot::FrontLights},
    {"Roof lights", PartSlot::RoofLights},
    {"Truck bed lights", PartSlot::TruckbedLights},
    {"Windows", PartSlot::Windows},
    {"Window tint", PartSlot::WindowTint, true, Offer::All, Control::Choice},
    {"Window shade", PartSlot::WindowShade, true, Offer::All, Control::Choice},
    {"Sunstrip", PartSlot::Sunstrip},
};

constexpr Slot paint[] = {
    {"Paint type", PartSlot::PaintType, true, Offer::All},
    {"Respray", PartSlot::Respray, true, Offer::All},
    {"Body trim", PartSlot::BodyTrim, true, Offer::AllIfThere},
    {"Livery", PartSlot::Livery},
    {"Wraps & stripes", PartSlot::Stripes},
};

constexpr Slot cosmetics[] = {
    {"Paint type", PartSlot::PaintType, true, Offer::All},
    {"Respray", PartSlot::Respray, true, Offer::All},
    {"Body trim", PartSlot::BodyTrim, true, Offer::AllIfThere},
    {"Livery", PartSlot::Livery},
    {"Wraps & stripes", PartSlot::Stripes},
    {"Badges", PartSlot::Badges},
    {"Windscreen sticker", PartSlot::WindscreenSticker},
    {"Rear window sticker", PartSlot::RearWindowSticker},
    {"Side window sticker", PartSlot::SideWindowSticker},
    {"Bumper sticker", PartSlot::BumperSticker},
};

constexpr Slot performance[] = {
    {"Engine", PartSlot::Engine, true, Offer::Fitting, Control::Choice},
    {"Boat engine", PartSlot::BoatEngine, false},
    {"Induction", PartSlot::Induction},
    {"Transmission", PartSlot::Transmission, true, Offer::Fitting, Control::Choice},
    {"Boost", PartSlot::Boost},
    {"Brakes", PartSlot::Brakes},
    {"Suspension", PartSlot::Suspension, true, Offer::Fitting, Control::Slider},
    {"Front suspension", PartSlot::FrontSuspension, true, Offer::Fitting, Control::Slider},
    {"Rear suspension", PartSlot::RearSuspension, true, Offer::Fitting, Control::Slider},
    {"Suspension setup", PartSlot::SuspensionSetup},
};

constexpr Slot interior[] = {
    {"Steering wheel", PartSlot::SteeringWheel},
    {"Gear knob", PartSlot::GearKnob},
    {"Seats", PartSlot::Seats},
    {"Roll cage", PartSlot::Rollcage},
};

constexpr Slot extras[] = {
    {"Aerial", PartSlot::Aerials},       {"Towing", PartSlot::Towing},
    {"Tow hook", PartSlot::Towhook},     {"Front towing", PartSlot::FrontTowing},
    {"Truck nuts", PartSlot::TruckNuts}, {"Curb feelers", PartSlot::CurbFeelers},
    {"Drag chute", PartSlot::DragChute}, {"Club plaque", PartSlot::ClubPlaque},
    {"Cargo", PartSlot::Cargo},          {"Horn", PartSlot::Horn},
};

constexpr Slot plate[] = {
    {"Plate design", PartSlot::PlateDesign, false, Offer::AllIfThere},
    {"Plate frame", PartSlot::PlateFrame, true, Offer::AllIfThere},
    {"Plate position", PartSlot::PlatePosition},
};
// NOLINTEND(modernize-use-designated-initializers)

constexpr Group paintGroup = {.name = "Garage paints", .icon = icons::brush, .slots = paint};

constexpr Group groups[] = {
    {.name = "Wheels", .icon = icons::carGear, .slots = wheels},
    {.name = "Bodywork", .icon = icons::wrenchDouble, .slots = body},
    {.name = "Lights & windows", .icon = icons::battery, .slots = lights},
    {.name = "Cosmetics", .icon = icons::brush, .slots = cosmetics},
    {.name = "Performance", .icon = icons::engine, .slots = performance},
    {.name = "Interior", .icon = icons::carKey, .slots = interior},
    {.name = "Extras", .icon = icons::plus, .slots = extras},
    {.name = "License plate", .icon = icons::cards, .slots = plate},
};

constexpr int32_t mostSlots = count(body); /* in one group */
constexpr int32_t mostShown = 512;         /* parts on one page */

bool everyVehicle; /* parts of other models too */

Offer offerOf(const Slot &slot) {
    return everyVehicle ? Offer::All : slot.offer;
}

/* --- The vehicle ----------------------------------------------------------------------------- */

/* What the game puts on the vehicle for each tyre: its shape, and three more without a name. */
constexpr PartSlot tyreSlots[] = {
    PartSlot::TyreShape,
    PartSlot{0x17937b6a},
    PartSlot{0x40665bb5},
    PartSlot{0x892f1b11},
};

/* Without a part in these slots, something of the vehicle is missing, such as its wheels. */
constexpr PartSlot neededSlots[] = {
    PartSlot::Rims,       PartSlot::RearRims,   PartSlot::BrakeDiscs,  PartSlot::Calipers,
    PartSlot::Handlebars, PartSlot::BoatEngine, PartSlot::PlateDesign, tyreSlots[0],
    tyreSlots[1],         tyreSlots[2],         tyreSlots[3],
};

/* The tyres themselves are not among the parts of the vehicle. */
constexpr PartSlot slotOnVehicle(PartSlot slot) {
    return slot == PartSlot::Tyres ? PartSlot::TyreShape : slot;
}

/* What the last vehicles had in those slots when the player came to change them. */
class StandardParts {
  public:
    void remember(const Vehicle &vehicle) {
        if (!vehicle || find(vehicle)) {
            return;
        }
        Entry &entry = entries_[next_];
        next_ = (next_ + 1) % count(entries_);
        entry.vehicle = vehicle;
        entry.model = vehicle.model();
        for (int32_t i = 0; i < count(neededSlots); i++) {
            entry.parts[i] = vehicle.partIn(neededSlots[i]);
        }
    }

    [[nodiscard]] VehiclePart of(const Vehicle &vehicle, PartSlot slot) const {
        const Entry *const entry = find(vehicle);
        for (int32_t i = 0; entry && i < count(neededSlots); i++) {
            if (neededSlots[i] == slotOnVehicle(slot)) {
                return entry->parts[i];
            }
        }
        return {};
    }

  private:
    struct Entry {
        Vehicle vehicle;
        uint64_t model = 0;
        VehiclePart parts[count(neededSlots)];
    };

    [[nodiscard]] const Entry *find(const Vehicle &vehicle) const {
        for (const Entry &entry : entries_) {
            if (entry.vehicle == vehicle && entry.model == vehicle.model()) { /* the game uses its numbers again */
                return &entry;
            }
        }
        return nullptr;
    }

    Entry entries_[8];
    int32_t next_ = 0;
};

/* The tyres that the player picked, as several of them have the same shape. */
class PickedTyres {
  public:
    void pick(const Vehicle &vehicle, const VehiclePart &tyres) {
        *this = {};
        vehicle_ = vehicle;
        tyres_ = tyres;
        since_ = frameNumber();
    }

    void forget() { *this = {}; }

    /* Returns them while the vehicle still has their shape. */
    [[nodiscard]] VehiclePart on(const Vehicle &vehicle, const VehiclePart &shape) {
        constexpr uint32_t mostFrames = 30; /* until the game has made the shape */
        if (!tyres_ || vehicle != vehicle_) {
            return {};
        }
        if (!shape_ || frameNumber() - since_ < mostFrames) {
            shape_ = shape;
        }
        return shape_ == shape ? tyres_ : VehiclePart{};
    }

  private:
    Vehicle vehicle_;
    VehiclePart tyres_;
    VehiclePart shape_;
    uint32_t since_ = 0;
};

/* The player's vehicle, and the parts that fit it. */
class Garage {
  public:
    void enter() {
        vehicle_ = Player::current().lastVehicle();
        fitting_ = vehicle_.fittingParts(room_);
        standard_.remember(vehicle_);
    }

    [[nodiscard]] const Vehicle &vehicle() const { return vehicle_; }
    [[nodiscard]] List<const VehiclePart> fitting() const { return fitting_; }

    void forget() {
        standard_ = {};
        tyres_ = {};
    }

    /* What the vehicle has in a slot. The tyres are the ones that the player picked, or else their shape. */
    [[nodiscard]] VehiclePart partIn(PartSlot slot) {
        const VehiclePart part = vehicle_.partIn(slotOnVehicle(slot));
        const VehiclePart tyres = slot == PartSlot::Tyres ? tyres_.on(vehicle_, part) : VehiclePart{};
        return tyres ? tyres : part;
    }

    /* What it had there at first, for a slot that may not be empty. */
    [[nodiscard]] VehiclePart standardIn(PartSlot slot) const { return standard_.of(vehicle_, slot); }

    void fit(const VehiclePart &part) {
        vehicle_.fit(part);
        if (part.slot == PartSlot::Tyres) {
            tyres_.pick(vehicle_, part);
        } else if (part.slot == PartSlot::TyreShape) {
            tyres_.forget();
        } else if (part.slot == PartSlot::Rims) {
            vehicle_.takeOff(PartSlot::RearRims); /* without them the rear wheels have the same as the front */
        }
    }

    /* Returns what is there now. */
    VehiclePart fitStandard(PartSlot slot) {
        if (slotOnVehicle(slot) == PartSlot::TyreShape) {
            tyres_.forget();
            for (const PartSlot part : tyreSlots) {
                putBack(part);
            }
        } else {
            putBack(slot);
        }
        if (slot == PartSlot::Rims) {
            putBack(PartSlot::RearRims);
        }
        return standardIn(slot);
    }

    [[nodiscard]] int32_t countOf(PartSlot slot) const {
        int32_t found = 0;
        for (const VehiclePart &part : fitting_) {
            found += part.slot == slot ? 1 : 0;
        }
        return found;
    }

    /* Which one it is of the parts without a name in its slot, from 1, or 0 when it does not fit. */
    [[nodiscard]] int32_t numberOf(const VehiclePart &unnamed) const {
        int32_t number = 0;
        for (const VehiclePart &part : fitting_) {
            number += part.slot == unnamed.slot && !nameOf(part) ? 1 : 0;
            if (part == unnamed) {
                return number;
            }
        }
        return 0;
    }

    /* Moves the parts to the front that are of the same kind as those that fit, such as plates for cars. Returns how
     * many there are. */
    [[nodiscard]] int32_t keepSameKind(List<VehiclePart> parts, const Slot &slot) const {
        if (offerOf(slot) != Offer::AllIfThere) {
            return parts.size();
        }
        int32_t kept = 0;
        for (const VehiclePart &part : parts) {
            if (isKindOf(part)) {
                parts[kept++] = part;
            }
        }
        return kept;
    }

    /* Whether there is something to change in this slot. */
    [[nodiscard]] bool offers(const Slot &slot) {
        const int32_t parts = countOf(slot.slot);
        if (offerOf(slot) != Offer::Fitting) {
            return offerOf(slot) == Offer::All || parts > 0;
        }
        const VehiclePart worn = partIn(slot.slot);
        const bool isOnlyOne = worn.slot == slot.slot && worn == standardIn(slot.slot);
        return parts > 1 || (parts == 1 && (slot.isRemovable || !isOnlyOne));
    }

    [[nodiscard]] bool offers(const Group &group) {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const Slot &slot : group.slots) {
            if (offers(slot)) {
                return true;
            }
        }
        return false;
    }

  private:
    void putBack(PartSlot slot) const {
        if (const VehiclePart standard = standardIn(slot)) {
            vehicle_.fit(standard);
        } else {
            vehicle_.takeOff(slot);
        }
    }

    [[nodiscard]] bool isKindOf(const VehiclePart &part) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const VehiclePart &other : fitting_) {
            if (other.slot == part.slot && other.kinds == part.kinds) {
                return true;
            }
        }
        return false;
    }

    Vehicle vehicle_;
    VehiclePart room_[mostFittingParts];
    List<VehiclePart> fitting_;
    StandardParts standard_;
    PickedTyres tyres_;
};

Garage garage;

constexpr Item noVehicle[] = {Info("Get in a vehicle first", nullptr)};

/* --- The parts of one slot ------------------------------------------------------------------- */

struct ShownPart {
    VehiclePart part;
    char name[64] = {};
};

const Slot *shownSlot;
ShownPart shownParts[mostShown];
int32_t shownCount;
Item partItems[mostShown + 1]; /* with "None" or "Standard" */

void writePartItems(const VehiclePart &worn);

void takeOff() {
    garage.vehicle().takeOff(shownSlot->slot);
    writePartItems({});
}

void fitStandard() {
    writePartItems(garage.fitStandard(shownSlot->slot));
}

void fit(const Item &item) {
    const VehiclePart &part = item.context<ShownPart>().part;
    garage.fit(part);
    writePartItems(part);
}

uint32_t colorOfShown(const Item &item) {
    return colorOf(item.context<ShownPart>().part);
}

Texture pictureOfShown(const Item &item) {
    return item.hasContext() ? pictureOf(item.context<ShownPart>().part) : Texture{};
}

/* Writes what the vehicle has in a slot, by the name on the page of the slot. */
void writeWorn(TextWriter &out, const Item &item) {
    const auto &slot = item.context<Slot>();
    const VehiclePart worn = garage.partIn(slot.slot);
    if (const char *const name = worn ? nameOf(worn) : nullptr) {
        out.append(Name{name});
    } else if (!slot.isRemovable && worn == garage.standardIn(slot.slot)) {
        out.write("Standard");
    } else if (!worn) {
        out.write("None");
    } else if (const int32_t number = garage.numberOf(worn);
               number > 0 && worn.slot == slot.slot && offerOf(slot) == Offer::Fitting) {
        out.append(MenuText{slot.label}, " ", number);
    } else {
        out.write("Unnamed");
    }
}

/* Returns how many items there are. */
int32_t itemCount() {
    return shownCount + 1;
}

void writePartItems(const VehiclePart &worn) {
    const auto marked = [](const Item &item, bool isWorn) {
        return isWorn ? item.icon(icons::check, colors::green) : item;
    };
    int32_t used = 0;
    if (shownSlot->isRemovable) {
        partItems[used++] = marked(Action("None", takeOff).needs(needs<Vehicle::partNeeds>), !worn);
    } else {
        partItems[used++] = marked(Action("Standard", fitStandard).needs(needs<Vehicle::partNeeds>),
                                   worn == garage.standardIn(shownSlot->slot));
    }
    for (int32_t i = 0; i < shownCount; i++) {
        const ShownPart &shown = shownParts[i];
        partItems[used++] =
            marked(Action(shown.name, fit).with(&shown).color(colorOfShown).needs(needs<Vehicle::partNeeds>),
                   shown.part == worn);
    }
}

/* In the order of the names. The game has some parts several times, so from all of its parts only the first one of a
 * name is shown. */
void show(const VehiclePart &part, const char *name) {
    int32_t place = shownCount;
    while (place > 0 && comesBefore(name, shownParts[place - 1].name)) {
        place--;
    }
    const bool isThere = place > 0 && !comesBefore(shownParts[place - 1].name, name);
    if ((isThere && offerOf(*shownSlot) != Offer::Fitting) || shownCount == mostShown) {
        return;
    }
    for (int32_t i = shownCount++; i > place; i--) {
        shownParts[i] = shownParts[i - 1];
    }
    shownParts[place].part = part;
    TextWriter(shownParts[place].name).append(name);
}

void showNamed(List<const VehiclePart> parts) {
    for (const VehiclePart &part : parts) {
        if (part.slot == shownSlot->slot) {
            if (const char *name = nameOf(part)) {
                show(part, name);
            }
        }
    }
}

/* The ones without a name in the game get a number, and come after the others. */
void showUnnamed(List<const VehiclePart> parts) {
    int32_t number = 0;
    for (const VehiclePart &part : parts) {
        if (part.slot == shownSlot->slot && !nameOf(part) && shownCount < mostShown) {
            ShownPart &shown = shownParts[shownCount++];
            shown.part = part;
            TextWriter(shown.name).append(shownSlot->label, " ", ++number);
        }
    }
}

/* Lists what the shown slot offers. `all` has every part in the game for it, and maybe for others. */
void collectParts(List<VehiclePart> all) {
    shownCount = 0;
    if (offerOf(*shownSlot) == Offer::Fitting) {
        showNamed(garage.fitting());
        showUnnamed(garage.fitting());
        return;
    }
    showNamed(garage.fitting());
    showNamed({all.begin(), garage.keepSameKind(all, *shownSlot)});
    if (shownCount == 0) {
        showUnnamed(all);
    }
}

/* Every part in the game for these slots, until the next call. */
List<VehiclePart> allPartsIn(List<const PartSlot> slots) {
    return partsIn(slots, partRoom);
}

void openSlot(const Page &page);

/* --- Slots without a page of their own ------------------------------------------------------- */

/* A slot whose parts are picked on the page of its group. The vehicle changes with every step. */
class QuickSlot {
  public:
    /* Returns the item for it. */
    Item show(const Slot &slot, List<VehiclePart> all) {
        shownSlot = &slot;
        collectParts(all);
        slot_ = &slot;
        size_ = clamp(shownCount, 0, mostParts);
        names_[0] = "None";
        for (int32_t i = 0; i < size_; i++) {
            parts_[i] = shownParts[i];
            names_[i + 1] = parts_[i].name;
        }
        names_[size_ + 1] = nullptr;
        range_ = {.min = 0, .max = size_, .step = 1, .initial = 0};
        chooseWorn();
        const Item item = slot.control == Control::Slider ? Item(Number(slot.label, chosen_, range_))
                                                          : Item(Choice(slot.label, chosen_, names_));
        return item.with(this).color(colorOfChosen).onChange(change).needs(needs<Vehicle::partNeeds>);
    }

    /* Follows what the vehicle wears now. */
    void chooseWorn() {
        const VehiclePart worn = garage.vehicle().partIn(slot_->slot);
        chosen_ = 0;
        for (int32_t i = 0; i < size_; i++) {
            if (parts_[i].part == worn) {
                chosen_ = i + 1;
            }
        }
    }

    void fitChosen() const {
        if (chosen_ == 0) {
            garage.vehicle().takeOff(slot_->slot);
        } else {
            garage.vehicle().fit(parts_[chosen_ - 1].part);
        }
    }

  private:
    static constexpr int32_t mostParts = 64;

    static void change(const Item &item);

    static uint32_t colorOfChosen(const Item &item) {
        const auto &slot = item.context<QuickSlot>();
        return slot.chosen_ == 0 ? noColor : colorOf(slot.parts_[slot.chosen_ - 1].part);
    }

    const Slot *slot_ = nullptr;
    int32_t size_ = 0;
    int32_t chosen_ = 0; /* 0 for none, or else the place of the part from 1 */
    IntRange range_;
    ShownPart parts_[mostParts];
    const char *names_[mostParts + 2] = {}; /* with "None", and the end */
};

constexpr int32_t mostQuickSlots = 8; /* in one group */
QuickSlot quickSlots[mostQuickSlots];
int32_t quickCount = 0;

void QuickSlot::change(const Item &item) {
    const auto &changed = item.context<QuickSlot>();
    changed.fitChosen();
    /* The game takes off what does not go with the new part, like the window tint for a shade. */
    for (QuickSlot &other : List<QuickSlot>(quickSlots, quickCount)) {
        if (&other != &changed) {
            other.chooseWorn();
        }
    }
}

/* --- The slots of one group ------------------------------------------------------------------ */

const Slot *offeredSlots[mostSlots];
char slotLabels[mostSlots][48];
Page slotPages[mostSlots];
Item slotItems[mostSlots];

/* The parts of all vehicles for the slots of a group that have no page. */
List<VehiclePart> allQuickParts(const Group &group) {
    PartSlot slots[mostQuickSlots];
    int32_t used = 0;
    for (const Slot &slot : group.slots) {
        if (slot.control != Control::List && offerOf(slot) != Offer::Fitting) {
            slots[used++] = slot.slot;
        }
    }
    return used > 0 ? allPartsIn({slots, used}) : List<VehiclePart>();
}

List<const Item> writeSlots(const Group &group) {
    const List<VehiclePart> all = allQuickParts(group);
    int32_t used = 0;
    quickCount = 0;
    for (const Slot &slot : group.slots) {
        if (!garage.offers(slot)) {
            continue;
        }
        if (slot.control != Control::List) {
            slotItems[used++] = quickSlots[quickCount++].show(slot, all).icon(group.icon);
            continue;
        }
        offeredSlots[used] = &slot;
        TextWriter label(slotLabels[used]);
        label.append(slot.label);
        if (offerOf(slot) == Offer::Fitting) {
            label.append(" (", garage.countOf(slot.slot), ")");
        }
        slotPages[used] = {.title = slot.label, .items = {partItems, 1}, .opened = openSlot, .picture = pictureOfShown};
        slotItems[used] = Submenu(slotLabels[used], slotPages[used]).icon(group.icon).with(&slot).shows(writeWorn);
        used++;
    }
    return {slotItems, used};
}

void openSlot(const Page &page) {
    Page &own = slotPages[&page - slotPages];
    garage.enter();
    shownSlot = offeredSlots[&page - slotPages];
    collectParts(offerOf(*shownSlot) == Offer::Fitting ? List<VehiclePart>() : allPartsIn({&shownSlot->slot, 1}));
    writePartItems(garage.partIn(shownSlot->slot));
    own.items = garage.vehicle() ? List<const Item>(partItems, itemCount()) : List<const Item>(noVehicle);
}

void openGroup(Page &page, const Group &group) {
    garage.enter();
    page.items = garage.vehicle() ? writeSlots(group) : List<const Item>(noVehicle);
}

/* --- Styles ---------------------------------------------------------------------------------- */

constexpr int32_t mostStyles = 160;

Page stylesPage;
Item styleItems[mostStyles];

/* Makes the whole vehicle look like one of the game's own. What that look does not have comes off. */
void wear(const Item &item) {
    const Vehicle &vehicle = garage.vehicle();
    const List<VehiclePart> parts = partsOf(item.context<VehicleLook>().variant, partRoom);
    const auto has = [&parts](PartSlot slot) {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const VehiclePart &part : parts) {
            if (part.slot == slot) {
                return true;
            }
        }
        return false;
    };
    if (parts.size() == 0) {
        return;
    }
    for (const Group &group : groups) {
        for (const Slot &slot : group.slots) {
            if (slot.isRemovable && !has(slot.slot)) {
                vehicle.takeOff(slot.slot);
            }
        }
    }
    for (const VehiclePart &part : parts) {
        vehicle.fit(part);
    }
}

List<const Item> writeStyles() {
    int32_t used = 0;
    for (const VehicleLook &look : looksOf(garage.vehicle().model())) {
        if (look.variant.detail == VehicleVariant::whole && used < mostStyles) {
            styleItems[used++] = Action(Name{look.name}, wear).with(&look).needs(needs<Vehicle::partNeeds>);
        }
    }
    return {styleItems, used};
}

void openStyles(const Page & /*page*/) {
    garage.enter();
    stylesPage.items = garage.vehicle() ? writeStyles() : List<const Item>(noVehicle);
}

/* --- Customize ------------------------------------------------------------------------------- */

Page groupPages[count(groups)];
Item groupItems[count(groups) + 2]; /* with the styles and the switch */

List<const Item> writeGroups() {
    int32_t used = 0;
    if (writeStyles().size() > 0) {
        stylesPage = {.title = "Styles", .items = {styleItems, 1}, .opened = openStyles};
        groupItems[used++] = Submenu("Styles", stylesPage)
                                 .icon(icons::carSport)
                                 .about("Complete looks of the game for the whole vehicle; other parts come off");
    }
    for (int32_t i = 0; i < count(groups); i++) {
        if (garage.offers(groups[i])) {
            groupPages[i] = {
                .title = groups[i].name,
                .items = {slotItems, 1},
                .opened =
                    [](const Page &page) {
                        const auto index = static_cast<int32_t>(&page - groupPages);
                        openGroup(groupPages[index], groups[index]);
                    },
            };
            groupItems[used++] = Submenu(groups[i].name, groupPages[i]).icon(groups[i].icon);
        }
    }
    groupItems[used++] = Toggle("Parts of all vehicles", everyVehicle)
                             .onChange([] { customizePage.opened(customizePage); })
                             .about("Also shows parts of other vehicles; many do not look right");
    return {groupItems, used};
}

} // namespace

VehiclePart partRoom[mostInSlot];

const Feature customizeFeature = {.init = [] { garage.forget(); }};

Page customizePage = {
    .title = "Parts",
    .items = noVehicle,
    .opened =
        [](const Page & /*page*/) {
            garage.enter();
            customizePage.items = garage.vehicle() ? writeGroups() : List<const Item>(noVehicle);
        },
};

Page garagePaintPage = {
    .title = paintGroup.name,
    .items = noVehicle,
    .opened = [](const Page & /*page*/) { openGroup(garagePaintPage, paintGroup); },
};
