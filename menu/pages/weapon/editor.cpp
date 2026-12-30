#include "common/fixed_list.hpp"
#include "common/natural_order.hpp"
#include "weapon/weapon.hpp"
#include "weapon/weapon_card.hpp"

using namespace ol;

/* The gun in somebody's hands: what is attached to it, and how it looks. */

namespace {

struct Slot {
    const char *label;
    WeaponSlot slot;
};

// NOLINTBEGIN(modernize-use-designated-initializers): tables in the order of Slot
constexpr Slot camo = {"Camo", WeaponSlot::Camo};
constexpr Slot wood = {"Wood", WeaponSlot::Wood};

/* The colours, and then the finishes of the same surfaces. */
constexpr Slot surfaces[] = {
    {"Primary metal", WeaponSlot::PrimaryMetalColour},     {"Secondary metal", WeaponSlot::SecondaryMetalColour},
    {"Tertiary metal", WeaponSlot::TertiaryMetalColour},   {"Inner metal", WeaponSlot::InnerMetalColour},
    {"Primary polymer", WeaponSlot::PrimaryPolymerColour}, {"Secondary polymer", WeaponSlot::SecondaryPolymerColour},
    {"Primary metal", WeaponSlot::PrimaryMetalFinish},     {"Secondary metal", WeaponSlot::SecondaryMetalFinish},
    {"Tertiary metal", WeaponSlot::TertiaryMetalFinish},   {"Inner metal", WeaponSlot::InnerMetalFinish},
    {"Primary polymer", WeaponSlot::PrimaryPolymerFinish}, {"Secondary polymer", WeaponSlot::SecondaryPolymerFinish},
};
// NOLINTEND(modernize-use-designated-initializers)

constexpr int32_t surfaceCount = count(surfaces) / 2;

constexpr WeaponPart goldPlating[] = {
    {.id = 0x10ada8f2, .slot = WeaponSlot::PrimaryMetalFinish},
    {.id = 0xc2198643, .slot = WeaponSlot::SecondaryMetalFinish},
    {.id = 0xafbd4838, .slot = WeaponSlot::TertiaryMetalFinish},
    {.id = 0x7cb117e3, .slot = WeaponSlot::InnerMetalFinish},
};

struct Layout {
    uint32_t id;
    const char *name;
};

/* The game has no names for these. */
constexpr Layout camoLayouts[] = {
    {.id = 0xf4e5e1e4, .name = "Standard"},
    {.id = 0xa994bb62, .name = "Partial"},
    {.id = 0x290d3a59, .name = "Full"},
};

const char *labelOf(WeaponPartKind kind) {
    switch (kind) {
    case WeaponPartKind::Optic:
        return "Optic";
    case WeaponPartKind::Sights:
        return "Iron sights";
    case WeaponPartKind::Muzzle:
        return "Muzzle";
    case WeaponPartKind::Barrel:
        return "Barrel";
    case WeaponPartKind::Magazine:
        return "Magazine";
    case WeaponPartKind::Magwell:
        return "Magwell";
    case WeaponPartKind::Stock:
        return "Stock";
    case WeaponPartKind::Handguard:
        return "Handguard";
    case WeaponPartKind::Grip:
        return "Grip";
    case WeaponPartKind::Foregrip:
        return "Foregrip";
    case WeaponPartKind::Light:
        return "Light";
    case WeaponPartKind::Trigger:
        return "Trigger";
    case WeaponPartKind::Signature:
        return "Signature";
    case WeaponPartKind::Look:
        return "Look";
    case WeaponPartKind::Other:
        break;
    }
    return "Other part";
}

bool isLook(const WeaponPart &part) {
    return part.kind == WeaponPartKind::Look || part.kind == WeaponPartKind::Signature;
}

/* --- The gun --------------------------------------------------------------------------------- */

/* The game needs some frames for each change, so what the player picks in the meantime is put together. */
class Workbench {
  public:
    /* Finds the gun in the player's hands. */
    static int32_t heldGun(List<OwnedGun> room) {
        const Player player = Player::current();
        room[0] = {.owner = player, .weapon = player.inventory().currentWeapon()};
        return 1;
    }

    void use(GunSource source) { source_ = source; }

    /* Takes the guns there are now. */
    void enter() {
        OwnedGun found[mostGuns] = {};
        const int32_t foundCount = source_(found);
        const OwnedGun &first = found[0];
        if (first.weapon != gun_.weapon() || first.owner != owner_) {
            wantedCount_ = 0;
            fitting_ = {};
        }
        owner_ = first.owner;
        gun_ = owner_.inventory().gun(first.weapon);
        others_.clear();
        for (int32_t i = 1; i < foundCount; i++) {
            if (found[i].weapon == first.weapon) {
                others_.add(found[i].owner);
            }
        }
        isReady_ = static_cast<bool>(gun_);
        if (isReady_ && fitting_.size() == 0) {
            fitting_ = gun_.fittingParts(room_);
        }
    }

    [[nodiscard]] bool isReady() const { return isReady_; }
    [[nodiscard]] Weapon weapon() const { return gun_.weapon(); }

    /* Everything that can go on the gun. */
    [[nodiscard]] List<const WeaponPart> fitting() const { return fitting_; }

    [[nodiscard]] bool has(WeaponSlot slot) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const WeaponPart &part : fitting_) {
            if (part.slot == slot) {
                return true;
            }
        }
        return false;
    }

    /* Some guns have a few attachments among the looks of a slot. */
    [[nodiscard]] bool isForLooks(WeaponSlot slot) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const WeaponPart &part : fitting_) {
            if (part.slot == slot && isLook(part)) {
                return true;
            }
        }
        return false;
    }

    /* What is in a slot, or will be soon. */
    [[nodiscard]] WeaponPart partIn(WeaponSlot slot) const {
        for (int32_t i = 0; i < wantedCount_; i++) {
            if (wanted_[i].slot == slot) {
                return wanted_[i];
            }
        }
        return gun_.partIn(slot);
    }

    [[nodiscard]] WeaponCard card() const {
        if (!isReady_) {
            return {};
        }
        WeaponCard card = WeaponCard::of(gun_.weapon());
        const int32_t fitted = roundsIn(magazine());
        card.rounds = fitted > 0 ? fitted : card.rounds;
        return card;
    }

    void fit(const WeaponPart &part) { want(part); }
    void takeOff(WeaponSlot slot) { want({.id = 0, .slot = slot}); }

    void takeOffLooks() {
        WeaponPart room[mostPartsOnGun];
        for (const WeaponPart &part : gun_.parts(room)) {
            if (isForLooks(part.slot)) {
                takeOff(part.slot);
            }
        }
    }

    /* Makes the changes once the game is done with the ones before. */
    void frame() {
        if (frameNumber() - lastChange_ < framesUntilThere) {
            gun_.useParts();
            for (const Person &other : others_) {
                gunOf(other).useParts();
            }
        }
        if (wantedCount_ == 0 || frameNumber() - lastChange_ < framesBetween) {
            return;
        }
        WeaponSlot emptied[mostWanted];
        int32_t emptiedCount = 0;
        int32_t fittedCount = 0;
        for (int32_t i = 0; i < wantedCount_; i++) {
            if (wanted_[i]) {
                wanted_[fittedCount++] = wanted_[i];
            } else {
                emptied[emptiedCount++] = wanted_[i].slot;
            }
        }
        const bool isEmptied = emptiedCount == 0 || gun_.takeOff({emptied, emptiedCount});
        const bool isFitted = fittedCount == 0 || gun_.fit({wanted_, fittedCount});
        if (!isEmptied || !isFitted) {
            showProblem("The game did not accept this change.");
        }
        for (const Person &other : others_) {
            const Gun gun = gunOf(other);
            if (gun && emptiedCount > 0) {
                gun.takeOff({emptied, emptiedCount});
            }
            if (gun && fittedCount > 0) {
                gun.fit({wanted_, fittedCount});
            }
        }
        wantedCount_ = 0;
        lastChange_ = frameNumber();
    }

  private:
    static constexpr int32_t mostGuns = 16;
    static constexpr int32_t mostWanted = 48;
    static constexpr uint32_t framesBetween = 10;
    static constexpr uint32_t framesUntilThere = 60; /* new parts */

    /* The one in the gun, or an empty one. */
    [[nodiscard]] WeaponPart magazine() const {
        for (const WeaponPart &part : fitting_) {
            if (part.kind == WeaponPartKind::Magazine) {
                return partIn(part.slot);
            }
        }
        return {};
    }

    [[nodiscard]] Gun gunOf(const Person &other) const { return other.inventory().gun(gun_.weapon()); }

    /* The last wish for a slot counts. */
    void want(const WeaponPart &part) {
        for (int32_t i = 0; i < wantedCount_; i++) {
            if (wanted_[i].slot == part.slot) {
                wanted_[i] = part;
                return;
            }
        }
        if (wantedCount_ < mostWanted) {
            wanted_[wantedCount_++] = part;
        }
    }

    GunSource source_ = heldGun;
    Person owner_;
    Gun gun_{Entity(), Weapon::None};
    FixedList<Person, mostGuns> others_; /* with the same gun */
    bool isReady_ = false;
    WeaponPart room_[mostGunParts] = {};
    List<WeaponPart> fitting_;
    WeaponPart wanted_[mostWanted] = {};
    int32_t wantedCount_ = 0;
    uint32_t lastChange_ = 0;
};

Workbench bench;

/* --- The parts for one slot ------------------------------------------------------------------ */

struct Option {
    WeaponPart part;
    char name[60] = {};
};

/* Lists what a slot offers, in the order of the names, in room that the caller gave. */
class OptionList {
  public:
    explicit constexpr OptionList(List<Option> room) : room_(room) {}

    void collect(WeaponSlot slot) {
        size_ = 0;
        addNamed(slot);
        numberTheSame();
        /* Colours without a name are not meant for players. */
        named_ = size_;
        if (size_ == 0 || !isLook(room_[0].part)) {
            addUnnamed(slot);
        }
    }

    [[nodiscard]] int32_t size() const { return size_; }
    [[nodiscard]] bool hasNames() const { return named_ > 0; }
    [[nodiscard]] const Option &operator[](int32_t index) const { return room_[index]; }

  private:
    void addNamed(WeaponSlot slot) {
        for (const WeaponPart &part : bench.fitting()) {
            if (part.slot != slot || size_ == room_.size()) {
                continue;
            }
            const char *name = nameOf(part);
            for (const Layout &layout : camoLayouts) {
                name = layout.id == part.id ? layout.name : name;
            }
            if (!name) {
                continue;
            }
            Option added = {.part = part};
            TextWriter writer(added.name);
            writer.append(name);
            if (const char *finish = finishOf(part)) {
                writer.append(" (", finish, ")");
            }
            insert(added);
        }
    }

    void insert(const Option &added) {
        int32_t place = size_++;
        for (; place > 0 && comesBefore(added.name, room_[place - 1].name); place--) {
            room_[place] = room_[place - 1];
        }
        room_[place] = added;
    }

    /* The game has some names several times. */
    void numberTheSame() {
        int32_t first = 0;
        for (int32_t i = 1; i < size_; i++) {
            if (comesBefore(room_[first].name, room_[i].name)) {
                first = i;
                continue;
            }
            char name[sizeof(Option::name)];
            TextWriter(name).append(room_[i].name, " ", i - first + 1);
            __builtin_memcpy(room_[i].name, name, sizeof name);
        }
    }

    void addUnnamed(WeaponSlot slot) {
        int32_t number = 0;
        for (const WeaponPart &part : bench.fitting()) {
            if (part.slot == slot && size_ < room_.size() && !nameOf(part)) {
                Option &added = room_[size_++];
                added.part = part;
                TextWriter(added.name).write("Type {1}", ++number);
            }
        }
    }

    List<Option> room_;
    int32_t size_ = 0;
    int32_t named_ = 0;
};

/* --- Slots that are changed in place --------------------------------------------------------- */

class QuickSlot {
  public:
    /* Whether there is something to change. */
    bool show(WeaponSlot slot, const char *label) {
        slot_ = slot;
        TextWriter(label_).append(label);
        list_.collect(slot);
        const WeaponPart worn = bench.partIn(slot);
        canBeEmpty_ = !worn || !list_.hasNames();
        for (int32_t i = 0; i < list_.size(); i++) {
            canBeEmpty_ = canBeEmpty_ || list_[i].part.isOptional;
        }

        int32_t used = 0;
        if (canBeEmpty_) {
            names_[used++] = "None";
        }
        chosen_ = 0;
        for (int32_t i = 0; i < list_.size(); i++) {
            chosen_ = list_[i].part == worn ? used : chosen_;
            names_[used++] = list_[i].name;
        }
        names_[used] = nullptr;
        range_ = {.min = 0, .max = used - 1, .step = 1, .initial = 0};
        return used > 1;
    }

    /* Many without a name are only numbers. */
    [[nodiscard]] Item item() {
        const bool isSlider = !list_.hasNames() && list_.size() > fewest;
        const Item item = isSlider ? Item(Number(label_, chosen_, range_)) : Item(Choice(label_, chosen_, names_));
        return item.with(this).onChange(change).needs(needs<Gun::partNeeds>);
    }

    /* Puts something in an empty slot, and the largest magazine in the gun. */
    void equip() {
        const bool isMagazine = list_.size() > 0 && list_[0].part.kind == WeaponPartKind::Magazine;
        if (list_.size() > 0 && (isMagazine || !bench.partIn(slot_))) {
            bench.fit(list_[isMagazine ? list_.size() - 1 : 0].part);
        }
    }

  private:
    static constexpr int32_t mostOptions = 64;
    static constexpr int32_t fewest = 4;

    static void change(const Item &item) { item.context<QuickSlot>().fitChosen(); }

    void fitChosen() const {
        const int32_t index = canBeEmpty_ ? chosen_ - 1 : chosen_;
        if (index < 0) {
            bench.takeOff(slot_);
        } else {
            bench.fit(list_[index].part);
        }
    }

    WeaponSlot slot_ = WeaponSlot::None;
    char label_[24] = {};
    Option room_[mostOptions] = {};
    OptionList list_{room_};
    const char *names_[mostOptions + 2] = {}; /* with "None", and the end */
    IntRange range_ = {};
    int32_t chosen_ = 0;
    bool canBeEmpty_ = false;
};

constexpr int32_t mostAttachments = 20; /* slots of one gun */

QuickSlot layoutSlot;
QuickSlot reticleSlot;
QuickSlot signatureSlot;
QuickSlot attachmentSlots[mostAttachments];

constexpr Item noGun[] = {Info("Hold a gun to change it", nullptr)};

Texture pictureOfGun(const Item & /*row*/) {
    return bench.isReady() ? WeaponCard{.weapon = bench.weapon()}.picture() : Texture{};
}

void writeFacts(PictureFacts &out, const Item & /*row*/) {
    bench.card().write(out);
}

/* --- Attachments ----------------------------------------------------------------------------- */

struct AttachmentSlot {
    WeaponSlot slot;
    WeaponPartKind kind;
};

/* The slots of the gun for attachments, in the order of their kinds. */
class AttachmentSlots {
  public:
    AttachmentSlots() {
        for (const WeaponPart &part : bench.fitting()) {
            if (!bench.isForLooks(part.slot)) {
                add(part);
            }
        }
        sort();
    }

    [[nodiscard]] int32_t size() const { return size_; }
    [[nodiscard]] const AttachmentSlot &operator[](int32_t index) const { return slots_[index]; }

    /* Which one of its kind it is, from 1. */
    [[nodiscard]] int32_t numberOf(int32_t index) const {
        int32_t number = 1;
        while (index > 0 && slots_[index - 1].kind == slots_[index].kind) {
            index--;
            number++;
        }
        return number;
    }

  private:
    static constexpr int32_t most = 40;

    void add(const WeaponPart &part) {
        for (AttachmentSlot &other : List<AttachmentSlot>(slots_, size_)) {
            if (other.slot == part.slot) {
                other.kind = other.kind == WeaponPartKind::Other ? part.kind : other.kind;
                return;
            }
        }
        if (size_ < most) {
            slots_[size_++] = {.slot = part.slot, .kind = part.kind};
        }
    }

    void sort() {
        const auto rank = [](WeaponPartKind kind) {
            return kind == WeaponPartKind::Other ? 0xff : static_cast<int32_t>(kind);
        };
        for (int32_t i = 1; i < size_; i++) {
            const AttachmentSlot moved = slots_[i];
            int32_t place = i;
            for (; place > 0 && rank(slots_[place - 1].kind) > rank(moved.kind); place--) {
                slots_[place] = slots_[place - 1];
            }
            slots_[place] = moved;
        }
    }

    AttachmentSlot slots_[most] = {};
    int32_t size_ = 0;
};

int32_t attachmentCount;
Item attachmentItems[mostAttachments];

/* Gets a row for each slot in which there is a choice. */
void collectAttachments() {
    const AttachmentSlots slots;
    attachmentCount = 0;
    WeaponPartKind lastKind = WeaponPartKind::Look;
    int32_t number = 0;
    for (int32_t i = 0; i < slots.size() && attachmentCount < mostAttachments; i++) {
        number = slots[i].kind == lastKind ? number : 0;
        lastKind = slots[i].kind;
        char label[24];
        TextWriter writer(label);
        writer.append(labelOf(slots[i].kind));
        if (number > 0) {
            writer.append(" ", number + 1);
        }
        if (attachmentSlots[attachmentCount].show(slots[i].slot, label)) {
            attachmentItems[attachmentCount] = attachmentSlots[attachmentCount].item();
            attachmentCount++;
            number++;
        }
    }
}

Page attachmentsPage = {
    .title = "Attachments",
    .items = noGun,
    .opened =
        [](const Page & /*page*/) {
            bench.enter();
            collectAttachments();
            attachmentsPage.items =
                bench.isReady() ? List<const Item>(attachmentItems, attachmentCount) : List<const Item>(noGun);
        },
    .picture = pictureOfGun,
    .facts = writeFacts,
};

/* --- Slots with a page of their own ---------------------------------------------------------- */

constexpr int32_t mostListed = 160;

Option listedRoom[mostListed];
OptionList listed(listedRoom);
const Slot *listedSlot = &camo;
Item listedItems[mostListed + 1]; /* with the one that takes the part off */

void writeListed();

void fitListed(const Item &item) {
    bench.fit(item.context<Option>().part);
    writeListed();
}

void takeOffListed() {
    bench.takeOff(listedSlot->slot);
    writeListed();
}

uint32_t colorOfListed(const Item &item) {
    return colorOf(item.context<Option>().part);
}

void writeListed() {
    const WeaponPart worn = bench.partIn(listedSlot->slot);
    const auto marked = [](const Item &item, bool isWorn) {
        return isWorn ? item.icon(icons::check, colors::green) : item;
    };
    listedItems[0] = marked(Action("None", takeOffListed).needs(needs<Gun::partNeeds>), !worn);
    for (int32_t i = 0; i < listed.size(); i++) {
        const Option &option = listed[i];
        listedItems[i + 1] =
            marked(Action(option.name, fitListed).with(&option).color(colorOfListed).needs(needs<Gun::partNeeds>),
                   option.part == worn);
    }
}

void openListed(Page &page, const Slot &slot) {
    bench.enter();
    listedSlot = &slot;
    listed.collect(slot.slot);
    writeListed();
    page.items = bench.isReady() ? List<const Item>(listedItems, listed.size() + 1) : List<const Item>(noGun);
}

Page camoPage = {
    .title = "Camo",
    .items = noGun,
    .opened = [](const Page & /*page*/) { openListed(camoPage, camo); },
};

Page woodPage = {
    .title = "Wood",
    .items = noGun,
    .opened = [](const Page & /*page*/) { openListed(woodPage, wood); },
};

/* What is in a slot with a page, by the name that the page shows. */
class WornName {
  public:
    /* Returns the item with it. */
    Item showOn(const Item &item, const Slot &slot) {
        slot_ = &slot;
        part_ = {};
        return item.with(this).shows(write);
    }

  private:
    static void write(TextWriter &out, const Item &item);

    /* The names take a while to find, so only for another part. */
    void update() {
        const WeaponPart worn = bench.partIn(slot_->slot);
        if (worn == part_) {
            return;
        }
        static Option room[mostListed];
        static OptionList options(room);
        part_ = worn;
        name_[0] = '\0';
        options.collect(slot_->slot);
        for (int32_t i = 0; i < options.size(); i++) {
            if (options[i].part == worn) {
                TextWriter(name_).append(options[i].name);
            }
        }
    }

    const Slot *slot_ = nullptr;
    WeaponPart part_;
    char name_[sizeof(Option::name)] = {};
};

WornName wornNames[count(surfaces) + 2]; /* with camo and wood */

void WornName::write(TextWriter &out, const Item &item) {
    WornName &worn = wornNames[&item.context<WornName>() - wornNames];
    worn.update();
    out.append(RowText(worn.part_ ? worn.name_ : "None"));
}

/* A page for each colour and finish. */
Page surfacePages[count(surfaces)];
Item surfaceItems[surfaceCount];

void openSurface(const Page &page) {
    const auto index = static_cast<int32_t>(&page - surfacePages);
    openListed(surfacePages[index], surfaces[index]);
}

/* Lists the surfaces that the gun has, from the first colour or the first finish on. */
void openSurfaces(Page &page, int32_t first) {
    bench.enter();
    int32_t used = 0;
    for (int32_t i = first; i < first + surfaceCount; i++) {
        if (bench.has(surfaces[i].slot)) {
            surfacePages[i] = {.title = surfaces[i].label, .items = {listedItems, 1}, .opened = openSurface};
            surfaceItems[used++] = wornNames[i].showOn(Submenu(surfaces[i].label, surfacePages[i]), surfaces[i]);
        }
    }
    page.items = bench.isReady() ? List<const Item>(surfaceItems, used) : List<const Item>(noGun);
}

Page coloursPage = {
    .title = "Colours",
    .items = noGun,
    .opened = [](const Page & /*page*/) { openSurfaces(coloursPage, 0); },
};

Page finishesPage = {
    .title = "Finishes",
    .items = noGun,
    .opened = [](const Page & /*page*/) { openSurfaces(finishesPage, surfaceCount); },
};

/* --- The editor ------------------------------------------------------------------------------ */

Page *shownEditor = &editorPage;

void openEditor();

void equipFully() {
    collectAttachments();
    for (QuickSlot &slot : List<QuickSlot>(attachmentSlots, attachmentCount)) {
        slot.equip();
    }
}

void plateWithGold() {
    for (const WeaponPart &part : goldPlating) {
        if (bench.has(part.slot)) {
            bench.fit(part);
        }
    }
}

void resetLook() {
    bench.takeOffLooks();
    openEditor();
}

void writeGunName(TextWriter &out) {
    const WeaponInfo *info = infoOf(bench.weapon());
    out.append(info ? nameOf(*info) : "?");
}

/* The slot for the looks that only this model has. */
WeaponSlot findSignatureSlot() {
    for (const WeaponPart &part : bench.fitting()) {
        if (part.kind == WeaponPartKind::Signature) {
            return part.slot;
        }
    }
    return WeaponSlot::None;
}

Item editorItems[12];

List<const Item> writeEditor() {
    int32_t used = 0;
    const auto add = [&used](const Item &item) { editorItems[used++] = item; };
    add(Info("Weapon", writeGunName).about("The bars beside the menu are for the gun without its parts"));
    add(Submenu("Attachments", attachmentsPage).icon(icons::gun));
    if (bench.has(camo.slot)) {
        add(wornNames[count(surfaces)].showOn(Submenu("Camo", camoPage).icon(icons::brush), camo));
    }
    if (layoutSlot.show(WeaponSlot::CamoLayout, "Camo layout")) {
        add(layoutSlot.item().about("How much of the gun the camo covers"));
    }
    add(Submenu("Colours", coloursPage).icon(icons::brush));
    add(Submenu("Finishes", finishesPage).icon(icons::brush));
    if (bench.has(wood.slot)) {
        add(wornNames[count(surfaces) + 1].showOn(Submenu("Wood", woodPage).icon(icons::brush), wood));
    }
    if (reticleSlot.show(WeaponSlot::Reticle, "Reticle")) {
        add(reticleSlot.item().about("The mark in the middle of the sight"));
    }
    if (signatureSlot.show(findSignatureSlot(), "Signature")) {
        add(signatureSlot.item());
    }
    add(Action("Reset look", resetLook).needs(needs<Gun::partNeeds>).about("Takes off camo, colours and finishes"));
    add(Action("Fully equip", equipFully)
            .needs(needs<Gun::partNeeds>)
            .about("Puts an attachment in every empty place, and changes the magazine"));
    add(Action("Gold plating", plateWithGold)
            .needs(needs<Gun::partNeeds>)
            .about("Gold on every part of the gun that can have it"));
    return {editorItems, used};
}

void openEditor() {
    bench.enter();
    shownEditor->items = bench.isReady() ? writeEditor() : List<const Item>(noGun);
}

} // namespace

Page editorPage = {
    .title = "Customize a gun",
    .items = noGun,
    .opened = [](const Page & /*page*/) { editGuns(editorPage, Workbench::heldGun); },
};

void editGuns(Page &page, GunSource source) {
    shownEditor = &page;
    page.picture = pictureOfGun;
    page.facts = writeFacts;
    bench.use(source);
    openEditor();
}

const Feature editorFeature = {.frame = [] { bench.frame(); }};
