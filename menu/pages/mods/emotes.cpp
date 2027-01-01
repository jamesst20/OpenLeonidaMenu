#include "mods/emotes.hpp"

#include "mods/mod_control.hpp"

using namespace ol;

namespace {

/* As VI Emotes calls its pages. There are some with emotes, which have a number behind this. */
constexpr const char *settingsId = "vi_emotes";
constexpr const char *emotesId = "vi_emotes_rdr_";

/* --- Its settings ---------------------------------------------------------------------------- */

/* Each one has the id that the mod has for it. */
struct Switch {
    const char *id = "";
    bool isOn = false;
};

struct Amount {
    const char *id = "";
    int32_t value = 0;
    IntRange range = {};
};

/* A button that goes from one of two things to the other, which its text tells. */
struct Either {
    const char *id = "";
    const char *second = ""; /* what the text has in it for the second one */
    int32_t index = 0;
};

struct Buttons {
    const char *id = "";
    uint32_t buttons = 0;
};

Switch stopsWhenMoving = {.id = "cancel_on_move"};
Switch keepsDirection = {.id = "lock_rotation"};
Switch hidesHandWeapon = {.id = "hide_hand_weapon"};
Switch hidesBackWeapon = {.id = "hide_back_weapon"};
Switch hasMusic = {.id = "music"};
Switch musicFollows = {.id = "party_music_follow"};
Switch startsParty = {.id = "party_auto"};
Switch hasPartyButton = {.id = "quick_party"};
Switch linesUpAnywhere = {.id = "conga_anywhere"};
Switch reactsToTap = {.id = "quick_tap"};
Switch worksInVehicles = {.id = "wheel_in_vehicle"};
Switch hasGameDances = {.id = "extra_pages"};
Switch hasWheelSounds = {.id = "ui_sounds"};
constexpr Switch *switches[] = {
    &stopsWhenMoving, &keepsDirection, &hidesHandWeapon, &hidesBackWeapon, &hasMusic,
    &musicFollows,    &startsParty,    &hasPartyButton,  &linesUpAnywhere, &reactsToTap,
    &worksInVehicles, &hasGameDances,  &hasWheelSounds,
};

Amount volume = {.id = "volume"};
Amount partyDistance = {.id = "radius"};
Amount partySize = {.id = "max"};
constexpr Amount *amounts[] = {&volume, &partyDistance, &partySize};

Either pageButtons = {.id = "pad_page", .second = "L2"};
Either look = {.id = "wheel_style", .second = "Classic"};
constexpr Either *eithers[] = {&pageButtons, &look};

Buttons wheelButtons = {.id = "bind_pad"};
Buttons lineButtons = {.id = "conga_pad"};
constexpr Buttons *allButtons[] = {&wheelButtons, &lineButtons};

constexpr const char *stopId = "stop";
constexpr const char *partyId = "sync";

bool startsWith(const char *text, const char *start) {
    const size_t size = textLength(start);
    return textLength(text) >= size && sameBytes(text, start, size);
}

bool has(const char *text, const char *part) {
    const size_t size = textLength(part);
    for (size_t left = textLength(text); left >= size; left--, text++) {
        if (sameBytes(text, part, size)) {
            return true;
        }
    }
    return false;
}

const ModSetting *findSetting(ModSettings &settings, const char *id, ModSetting::Kind kind) {
    const ModSetting *const setting = settings.find(settingsId, id);
    return setting && setting->kind == kind ? setting : nullptr;
}

bool readSettings(ModSettings &settings) {
    using Kind = ModSetting::Kind;
    bool hasAll = findSetting(settings, stopId, Kind::Button) && findSetting(settings, partyId, Kind::Button);
    for (Switch *each : switches) {
        const ModSetting *const setting = findSetting(settings, each->id, Kind::Switch);
        hasAll = hasAll && setting;
        each->isOn = setting && setting->isOn;
    }
    for (Amount *each : amounts) {
        const ModSetting *const setting = findSetting(settings, each->id, Kind::Steps);
        hasAll = hasAll && setting;
        if (setting) {
            each->range = setting->steps.range;
            each->value = modControl.shownNumber(*setting);
        }
    }
    for (Either *each : eithers) {
        const ModSetting *const setting = findSetting(settings, each->id, Kind::Button);
        hasAll = hasAll && setting;
        each->index = setting && has(setting->label, each->second) ? 1 : 0;
    }
    for (Buttons *each : allButtons) {
        const ModSetting *const setting = findSetting(settings, each->id, Kind::Button);
        hasAll = hasAll && setting;
        each->buttons = setting ? setting->buttons : 0;
    }
    return hasAll;
}

void flip(const Item &item) {
    const auto &each = item.context<Switch>();
    modControl.switchTo(settingsId, each.id, each.isOn);
}

void change(const Item &item) {
    const auto &each = item.context<Amount>();
    modControl.setNumber(settingsId, each.id, each.value);
}

void goToOther(const Item &item) {
    modControl.press(settingsId, item.context<Either>().id);
}

void chooseButtons(const Item &item) {
    modControl.press(settingsId, item.context<Buttons>().id);
}

/* In the order in which the player holds them. */
constexpr struct {
    uint32_t button;
    MenuText name;
} buttonNames[] = {
    {.button = buttons::l1, .name = MenuText{"L1"}},
    {.button = buttons::r1, .name = MenuText{"R1"}},
    {.button = buttons::l2, .name = MenuText{"L2"}},
    {.button = buttons::r2, .name = MenuText{"R2"}},
    {.button = buttons::l3, .name = MenuText{"L3"}},
    {.button = buttons::r3, .name = MenuText{"R3"}},
    {.button = buttons::touchpad, .name = MenuText{"Touchpad"}},
    {.button = buttons::padUp, .name = MenuText{"D-pad Up"}},
    {.button = buttons::padDown, .name = MenuText{"D-pad Down"}},
    {.button = buttons::padLeft, .name = MenuText{"D-pad Left"}},
    {.button = buttons::padRight, .name = MenuText{"D-pad Right"}},
    {.button = buttons::cross, .name = MenuText{"Cross"}},
    {.button = buttons::circle, .name = MenuText{"Circle"}},
    {.button = buttons::square, .name = MenuText{"Square"}},
    {.button = buttons::triangle, .name = MenuText{"Triangle"}},
};

void writeButtons(TextWriter &out, const Item &item) {
    const uint32_t held = item.context<Buttons>().buttons;
    const char *between = "";
    for (const auto &each : buttonNames) {
        if (held & each.button) {
            out.append(between, each.name);
            between = " + ";
        }
    }
}

bool isOnQuickWheel(const Item &item) {
    return item.context<Buttons>().buttons == quickWheelButtons();
}

bool isOnMenu(const Item &item) {
    return item.context<Buttons>().buttons == openMenuButtons();
}

/* --- The emotes ------------------------------------------------------------------------------ */

struct Emote {
    char page[24] = {};
    char id[8] = {};
    char name[48] = {};
    int32_t people = 1; /* that it takes */
    bool isMoving = false;
    bool isNew = false;
};

/* The names of the choice above the list. */
enum class Show : int32_t { All, Moving, Together, New };
constexpr const char *showNames[] = {"All", "Moving", "With others", "New", nullptr};
int32_t shownIndex;

constexpr uint32_t bitOf(Show show) {
    return 1U << static_cast<uint32_t>(show);
}

/* One function for each mix of lists that an emote can be on, as the list asks without telling which row it is. */
template <uint32_t lists> bool isListed() {
    return (lists & bitOf(static_cast<Show>(shownIndex))) != 0;
}
constexpr Item::IsShown areListed[] = {
    isListed<0x1>, isListed<0x3>, isListed<0x5>, isListed<0x7>,
    isListed<0x9>, isListed<0xb>, isListed<0xd>, isListed<0xf>,
};

constexpr int32_t mostEmotes = 240;
FixedList<Emote, mostEmotes> all; /* from A to Z */
uint32_t readKey;                 /* of the texts that they were made from */

Item emoteItems[1 + mostEmotes]; /* with the choice above them */
Page emotePage = {.title = "Play an emote"};

/* Takes an ending off a name. */
bool takeEnd(char *name, const char *ending) {
    const size_t size = textLength(name);
    const size_t taken = textLength(ending);
    if (size <= taken || !sameText(name + size - taken, ending)) {
        return false;
    }
    name[size - taken] = '\0';
    return true;
}

/* "Together  [NEW]  (3P)" is for three people, and "(W)" stands for one that moves. */
Emote readEmote(const ModSetting &setting) {
    Emote emote;
    copyText(emote.page, setting.page);
    copyText(emote.id, setting.id);
    copyText(emote.name, setting.label);
    emote.isMoving = takeEnd(emote.name, "  (W)");
    for (char people = '2'; people <= '9'; people++) {
        const char ending[] = {' ', ' ', '(', people, 'P', ')', '\0'};
        if (takeEnd(emote.name, ending)) {
            emote.people = people - '0';
        }
    }
    emote.isNew = takeEnd(emote.name, "  [NEW]") || takeEnd(emote.name, "  [EXP]");
    return emote;
}

bool isBefore(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        const char left = nextPlainLetter(a);
        const char right = nextPlainLetter(b);
        if (left != right) {
            return left < right;
        }
    }
    return *a == '\0' && *b != '\0';
}

void addInOrder(const Emote &emote) {
    int32_t place = all.size();
    while (place > 0 && isBefore(emote.name, all[place - 1].name)) {
        place--;
    }
    all.insert(place, emote);
}

void play(const Emote &emote) {
    if (modControl.link().state() == ModLink::State::Running) {
        modControl.press(emote.page, emote.id);
    } else {
        showProblem("VI Emotes is not in the game now.");
    }
}

void writeKind(TextWriter &out, const Item &item) {
    const auto &emote = item.context<Emote>();
    if (emote.people > 1) {
        out.write("{1} people", emote.people);
    } else if (emote.isMoving) {
        out.write("Moving");
    }
}

Item rowOf(const Emote &emote) {
    const uint32_t lists = (emote.isMoving ? bitOf(Show::Moving) : 0) | (emote.people > 1 ? bitOf(Show::Together) : 0) |
                           (emote.isNew ? bitOf(Show::New) : 0);
    return Action(Name{emote.name}, [](const Item &item) { play(item.context<Emote>()); })
        .with(&emote)
        .shows(writeKind)
        .shownWhile(areListed[lists >> 1U]);
}

/* The rows keep their places for as long as the emotes are the same ones, as the player may have added some of them to
 * quick access. */
bool readEmotes(ModSettings &settings) {
    uint32_t key = 0;
    for (const ModPage &page : settings.pages()) {
        if (!startsWith(page.id, emotesId)) {
            continue;
        }
        for (const ModSetting &setting : settings.settingsOf(page)) {
            key = (key * 31) + textKeyOf(setting.label);
        }
    }
    if (key == readKey) {
        return !all.isEmpty();
    }
    readKey = key;
    all.clear();
    for (const ModPage &page : settings.pages()) {
        if (!startsWith(page.id, emotesId)) {
            continue;
        }
        for (const ModSetting &setting : settings.settingsOf(page)) {
            addInOrder(readEmote(setting));
        }
    }
    int32_t used = 0;
    emoteItems[used++] = Choice("Show", shownIndex, showNames).about("Those that move also work for the conga line");
    for (const Emote &emote : all) {
        emoteItems[used++] = rowOf(emote);
    }
    emotePage.items = {emoteItems, used};
    return !all.isEmpty();
}

/* One that takes more people would only wait for them. */
void playRandom() {
    int32_t alone = 0;
    for (const Emote &emote : all) {
        alone += emote.people == 1 ? 1 : 0;
    }
    int32_t left = alone > 0 ? randomBelow(alone) : 0;
    for (const Emote &emote : all) {
        if (emote.people == 1 && left-- == 0) {
            play(emote);
            showHelp([&](TextWriter &out) { out.append(emote.name); });
            return;
        }
    }
}

/* --- The pages ------------------------------------------------------------------------------- */

void nothing(TextWriter & /*out*/) {}

constexpr Item partyItems[] = {
    Action("Start or stop", [] { modControl.press(settingsId, partyId); })
        .about("People near you dance the same as you; play an emote first"),
    Toggle("Start with every emote", startsParty.isOn).with(&startsParty).onChange(flip),
    Toggle("Triangle starts it too", hasPartyButton.isOn)
        .with(&hasPartyButton)
        .onChange(flip)
        .about("While an emote plays, without the wheel"),
    Number("How far", partyDistance.value, partyDistance.range, " m").with(&partyDistance).onChange(change),
    Number("Most people", partySize.value, partySize.range).with(&partySize).onChange(change),
    Toggle("Music stays with me", musicFollows.isOn)
        .with(&musicFollows)
        .onChange(flip)
        .about("When you leave the others, or else it stays where you danced"),
};
constexpr Page partyPage = {.title = "Party mode", .items = partyItems};

constexpr Item lineItems[] = {
    Action("Buttons", chooseButtons)
        .with(&lineButtons)
        .shows(writeButtons)
        .about("They start and end the line while an emote that moves plays"),
    Info("The quick wheel has these buttons too", nothing).with(&lineButtons).thereWhile(isOnQuickWheel),
    Info("The menu has these buttons too", nothing).with(&lineButtons).thereWhile(isOnMenu),
    Toggle("Works without the wheel", linesUpAnywhere.isOn)
        .with(&linesUpAnywhere)
        .onChange(flip)
        .about("Or else the buttons only work while the emote wheel is open"),
};
constexpr Page linePage = {.title = "Conga line", .items = lineItems};

constexpr const char *pageButtonNames[] = {"L1 / R1", "L2 / R2", nullptr};
constexpr const char *lookNames[] = {"Fortnite", "Classic", nullptr};

constexpr Item wheelItems[] = {
    Action("Opens with", chooseButtons)
        .with(&wheelButtons)
        .shows(writeButtons)
        .about("Closes the menu, then takes the next buttons that you press together"),
    Info("The quick wheel has these buttons too", nothing).with(&wheelButtons).thereWhile(isOnQuickWheel),
    Info("The menu has these buttons too", nothing).with(&wheelButtons).thereWhile(isOnMenu),
    Choice("Change page with", pageButtons.index, pageButtonNames).with(&pageButtons).onChange(goToOther),
    Choice("Look", look.index, lookNames).with(&look).onChange(goToOther),
    Toggle("Tap to stop or repeat", reactsToTap.isOn)
        .with(&reactsToTap)
        .onChange(flip)
        .about("A short press of its buttons stops the emote, or plays the last one again"),
    Toggle("Use in vehicles", worksInVehicles.isOn).with(&worksInVehicles).onChange(flip),
    Toggle("Add the game's own dances", hasGameDances.isOn)
        .with(&hasGameDances)
        .onChange(flip)
        .about("More pages at the end of the wheel"),
    Toggle("Sounds", hasWheelSounds.isOn).with(&hasWheelSounds).onChange(flip),
};
constexpr Page wheelPage = {.title = "Emote wheel", .items = wheelItems};

bool isWanted = true;

void switchMod() {
    if (Mod *const mod = modControl.link().mods().named(emotes::modName)) {
        mod->isWanted = isWanted;
        modControl.switchMod(*mod);
    }
}

constexpr Item items[] = {
    Toggle("Enable", isWanted).onChange(switchMod).about("Mods start and end together with the game"),
    Submenu("Play an emote", emotePage).about("Triangle on one of them adds it to Quick access or the quick wheel"),
    Action("Random emote", playRandom),
    Action("Stop everything", [] { modControl.press(settingsId, stopId); })
        .about("The emote, its music and the party; also helps when you are stuck"),
    Submenu("Party mode", partyPage).about("Everybody near you dances along"),
    Submenu("Conga line", linePage).about("People near you line up behind you and do the same"),
    Submenu("Emote wheel", wheelPage).about("Its buttons and its look"),
    Toggle("Music", hasMusic.isOn).with(&hasMusic).onChange(flip),
    Number("Volume", volume.value, volume.range, "%").partOf(hasMusic.isOn).with(&volume).onChange(change),
    Toggle("Stop when I move", stopsWhenMoving.isOn).with(&stopsWhenMoving).onChange(flip),
    Toggle("Keep facing the same way", keepsDirection.isOn)
        .with(&keepsDirection)
        .onChange(flip)
        .about("While you turn the camera; emotes that move still turn"),
    Toggle("Put away the weapon in my hand", hidesHandWeapon.isOn)
        .with(&hidesHandWeapon)
        .onChange(flip)
        .about("Until the emote ends; from the next emote on"),
    Toggle("Hide the weapon on my back", hidesBackWeapon.isOn)
        .with(&hidesBackWeapon)
        .onChange(flip)
        .about("Until the emote ends; from the next emote on"),
    Submenu("Original menu", emotes::originalPage).about("Every setting, as VI Emotes shows it"),
};

} // namespace

Page emotes::originalPage = {.title = "Original menu"};

List<const Item> emotes::rows() {
    return items;
}

bool emotes::read(ModSettings &settings) {
    isWanted = true;
    const bool hasSettings = readSettings(settings);
    return readEmotes(settings) && hasSettings;
}
