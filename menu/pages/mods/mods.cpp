#include "mods/mods.hpp"

#include "mods/emotes.hpp"
#include "mods/mod_control.hpp"

using namespace ol;

namespace {

bool isEnabled;
bool isLeaving; /* another build of the menu takes the place of this one */
bool isAwaited; /* the player switched it on and waits for the mods */
ModLink &link = modControl.link();

/* --- What the rows do ------------------------------------------------------------------------ */

void nothing(TextWriter & /*out*/) {}

void switchLoader() {
    isAwaited = isEnabled;
    if (isEnabled) {
        showHelp("Your mods are on their way, which takes a moment. Next time they come with the menu.");
    } else if (link.state() == ModLink::State::Running) {
        showHelp("Your mods stay until you close the game.");
    }
}

/* The mods come a while after the player asked for them. */
void tellWhenReady() {
    if (!isAwaited || link.state() != ModLink::State::Running || link.secondsLoading() > 0) {
        return;
    }
    isAwaited = false;
    showHelp("Your mods are ready.");
}

void switchMod(const Item &item) {
    modControl.switchMod(item.context<Mod>());
}

void putSetting(const Item &item) {
    modControl.put(item.context<ModSetting>());
}

void pressButton(const Item &item) {
    const auto &setting = item.context<ModSetting>();
    if (!setting.isOfScript) {
        modControl.put(setting);
        return;
    }
    modControl.press(setting.page, setting.id);
}

void switchSetting(const Item &item) {
    const auto &setting = item.context<ModSetting>();
    if (!setting.isOfScript) {
        modControl.put(setting);
        return;
    }
    modControl.switchTo(setting.page, setting.id, setting.isOn);
}

void changeSteps(const Item &item) {
    const auto &setting = item.context<ModSetting>();
    modControl.setNumber(setting.page, setting.id, setting.steps.shown);
}

/* --- What they show -------------------------------------------------------------------------- */

/* The seconds go on while the mods are on their way, so that it does not look as if nothing happens. */
void writeState(TextWriter &out) {
    if (const int32_t seconds = link.secondsLoading(); seconds > 0) {
        out.write("Loading your mods, {1} s", seconds);
        return;
    }
    switch (link.state()) {
    case ModLink::State::Empty:
        out.write("No mod is on");
        break;
    case ModLink::State::Resting:
        out.write("Paused, as the game closed early");
        break;
    case ModLink::State::Failed:
        out.write("Did not start");
        break;
    default:
        out.write("Starting");
        break;
    }
}

bool hasSomethingToTell(const Item & /*item*/) {
    return link.state() != ModLink::State::Running || link.secondsLoading() > 0;
}

bool hasNoMods(const Item & /*item*/) {
    return link.folder()[0] != '\0' && link.mods().size() == 0;
}

void writeSwitch(TextWriter &out, const Item &item) {
    const Mod &mod = item.context<Mod>();
    out.append(MenuText{mod.isWanted ? "On" : "Off"});
}

void writeSteps(TextWriter &out, const Item &item) {
    const ModSetting::Steps &steps = item.context<ModSetting>().steps;
    out.append(steps.shown, steps.unit);
}

void writeText(TextWriter &out, const Item &item) {
    out.append(item.context<ModSetting>().about);
}

bool isWaitingForStart(const Item &item) {
    const Mod &mod = item.context<Mod>();
    return mod.isWanted != mod.isOn;
}

bool isOnQuickWheel(const Item &item) {
    return item.context<ModSetting>().buttons == quickWheelButtons();
}

bool isOnMenu(const Item &item) {
    return item.context<ModSetting>().buttons == openMenuButtons();
}

/* --- The pages ------------------------------------------------------------------------------- */

Page modPages[ModList::most];
Page settingPages[ModSettings::mostPages]; /* those that have a row of their own */
LabelRoom<48> versions[ModList::most];

/* All that the pages of mods show. While the game still draws the last one, the next one is made in another place. */
struct Shown {
    static constexpr int32_t mostItems = 480;

    char json[Companion::mostFromIt + 1] = {};
    ModSettings settings;
    Item items[mostItems];
    int32_t used = 0;
};
Shown shown[2];
int32_t shownNow;

ModSettings &settingsNow() {
    return shown[shownNow].settings;
}

/* Puts rows behind each other, for one page after the other. */
class RowMaker {
  public:
    explicit RowMaker(Shown &out) : out_(out) { out_.used = 0; }

    void add(const Item &item) {
        if (out_.used < Shown::mostItems) {
            out_.items[out_.used++] = item;
        }
    }

    /* The rows since the last page. */
    List<const Item> takePage() {
        const int32_t start = start_;
        start_ = out_.used;
        return {out_.items + start, out_.used - start};
    }

  private:
    Shown &out_;
    int32_t start_ = 0;
};

Item withAbout(const Item &item, const ModSetting &setting) {
    return setting.about[0] != '\0' ? item.about(Name{setting.about}) : item;
}

void addSetting(RowMaker &rows, ModSetting &setting) {
    const Name label = {setting.label};
    switch (setting.kind) {
    case ModSetting::Kind::Heading:
        rows.add(Section(label));
        break;
    case ModSetting::Kind::Switch:
        rows.add(withAbout(Toggle(label, setting.isOn).with(&setting).onChange(switchSetting), setting));
        break;
    case ModSetting::Kind::Steps:
        setting.steps.shown = modControl.shownNumber(setting);
        rows.add(withAbout(Number(label, setting.steps.shown, setting.steps.range)
                               .with(&setting)
                               .shows(writeSteps)
                               .onChange(changeSteps)
                               .onConfirm(pressButton),
                           setting));
        break;
    case ModSetting::Kind::Number:
        rows.add(withAbout(Number(label, setting.number, setting.range).with(&setting).onChange(putSetting), setting));
        break;
    case ModSetting::Kind::Choice:
        if (setting.names) {
            const Names names = Names::asTheyAre(setting.names);
            rows.add(withAbout(Choice(label, setting.chosen, names).with(&setting).onChange(putSetting), setting));
        }
        break;
    case ModSetting::Kind::Text:
        rows.add(Info(label, nothing).with(&setting).shows(writeText));
        break;
    case ModSetting::Kind::Button:
        rows.add(withAbout(Action(label, pressButton).with(&setting), setting));
        if (setting.buttons != 0) {
            rows.add(Info("The quick wheel has these buttons too", nothing).with(&setting).thereWhile(isOnQuickWheel));
            rows.add(Info("The menu has these buttons too", nothing).with(&setting).thereWhile(isOnMenu));
        }
        break;
    }
}

/* Does nothing, but a page with it counts as one whose rows change, so none can be added elsewhere. */
void openChanging(const Page & /*page*/) {}

/* The place of the mod that a page is from, or -1. */
int32_t modOf(const ModPage &page) {
    return page.module[0] != '\0' ? link.mods().withModule(page.module) : link.mods().find(page.id, page.title);
}

/* Adds what the mod publishes: its first page here, and a row for each of the others. */
void addPagesOf(RowMaker &rows, int32_t index, ModSettings &settings) {
    bool isFirst = true;
    for (int32_t i = 0; i < settings.pages().size(); i++) {
        const ModPage &page = settings.pages()[i];
        if (modOf(page) != index) {
            continue;
        }
        if (isFirst) {
            for (ModSetting &setting : settings.settingsOf(page)) {
                addSetting(rows, setting);
            }
        } else {
            rows.add(Submenu(Name{page.title}, settingPages[i]));
        }
        isFirst = false;
    }
}

/* Returns false when the menu has no page of its own for the mod, or cannot use it now. */
bool makeOwnPage(RowMaker &rows, int32_t index, ModSettings &settings) {
    const Mod &mod = link.mods()[index];
    if (link.mods().named(emotes::modName) != &mod || mod.isOnDrive || !mod.isWanted || !emotes::read(settings)) {
        return false;
    }
    addPagesOf(rows, index, settings);
    emotes::originalPage.items = rows.takePage();
    emotes::originalPage.opened = openChanging;
    modPages[index] = {.title = Name{mod.name}, .items = emotes::rows(), .opened = openChanging, .hasFixedRows = true};
    return true;
}

void makeModPage(RowMaker &rows, int32_t index, ModSettings &settings) {
    if (makeOwnPage(rows, index, settings)) {
        return;
    }
    Mod &mod = link.mods()[index];
    if (mod.isOnDrive) {
        rows.add(Info("On a USB drive", [](TextWriter &out) { out.write("Always on"); }));
    } else {
        rows.add(Toggle("Enable", mod.isWanted)
                     .with(&mod)
                     .onChange(switchMod)
                     .about("Mods start and end together with the game"));
        rows.add(Info("Changes the next time you open the game", nothing).with(&mod).thereWhile(isWaitingForStart));
    }
    if (mod.problem[0] != '\0') {
        rows.add(Info(Name{mod.problem}, nothing));
    }
    if (mod.isWanted) {
        addPagesOf(rows, index, settings);
    }
    modPages[index] = {.title = Name{mod.name}, .items = rows.takePage(), .opened = openChanging};
}

/* The pages that are not the first one of a mod. */
void makeSettingPages(RowMaker &rows, ModSettings &settings) {
    for (int32_t i = 0; i < settings.pages().size(); i++) {
        const ModPage &page = settings.pages()[i];
        for (ModSetting &setting : settings.settingsOf(page)) {
            addSetting(rows, setting);
        }
        settingPages[i] = {.title = Name{page.title}, .items = rows.takePage(), .opened = openChanging};
    }
}

/* The first page keeps the places of its rows, as the player may have added some of them to quick access. */
constexpr int32_t fixedCount = 4;
Item firstItems[fixedCount + ModList::most + ModSettings::mostPages] = {
    Section("VIModLoader (Experimental)"),
    Toggle("Enable VIModLoader", isEnabled)
        .onChange(switchLoader)
        .foundBy("pc mods vise asi luau")
        .about("Runs mods that were made for the PC version; it starts and ends together with the game"),
    Info("Now", writeState).partOf(isEnabled).thereWhile(hasSomethingToTell),
    Info("No mods yet: put them on the console, into", [](TextWriter &out) { out.append(link.folder()); })
        .partOf(isEnabled)
        .thereWhile(hasNoMods),
};

void makeFirstPage(ModSettings &settings) {
    int32_t used = fixedCount;
    ModList &mods = link.mods();
    for (int32_t i = 0; i < mods.size(); i++) {
        const Mod &mod = mods[i];
        const Item row = Submenu(Name{mod.name}, modPages[i]).with(&mods[i]).shows(writeSwitch).partOf(isEnabled);
        firstItems[used++] = mod.version[0] != '\0' ? row.about(versions[i].write("Version {1}", mod.version)) : row;
    }
    for (int32_t i = 0; i < settings.pages().size(); i++) {
        const ModPage &page = settings.pages()[i];
        if (modOf(page) < 0) {
            firstItems[used++] = Submenu(Name{page.title}, settingPages[i]).partOf(isEnabled);
        }
    }
    modsPage.items = {firstItems, used};
}

/* The quick wheel and the hotkeys then leave the buttons of the mods alone. */
void keepButtonsOfMods(ModSettings &settings) {
    FixedList<UsedButtons, 8> used;
    for (const ModPage &page : settings.pages()) {
        const int32_t mod = link.mods().find(page.id, page.title);
        const bool isOfEmotes = mod >= 0 && &link.mods()[mod] == link.mods().named(emotes::modName);
        const char *const reason = isOfEmotes ? "VI Emotes uses these buttons" : "A mod uses these buttons";
        for (const ModSetting &setting : settings.settingsOf(page)) {
            const bool isPair = (setting.buttons & (setting.buttons - 1)) != 0;
            if (setting.buttons != 0 && isPair) {
                used.add({.buttons = setting.buttons, .user = page.title, .reason = reason});
            }
        }
    }
    keepButtonsFree({used.begin(), used.size()});
}

void makePages() {
    const int32_t next = 1 - shownNow;
    Shown &out = shown[next];
    copyText(out.json, link.settings());
    out.settings.read(out.json);
    modControl.keepChoices(out.settings);
    RowMaker rows(out);
    makeSettingPages(rows, out.settings);
    for (int32_t i = 0; i < link.mods().size(); i++) {
        makeModPage(rows, i, out.settings);
    }
    makeFirstPage(out.settings);
    keepButtonsOfMods(out.settings);
    shownNow = next;
}

/* --- The feature ----------------------------------------------------------------------------- */

void follow() {
    if (isLeaving || !Companion::isThere()) {
        return;
    }
    Companion::setWanted(isEnabled);
    const bool isOther = modControl.update(settingsNow());
    if (link.takeNews() || isOther) {
        makePages();
    }
    tellWhenReady();
}

void begin() {
    isLeaving = false;
    isAwaited = false;
    modControl.reset();
    makePages();
}

/* VIModLoader and its mods stay as they are for the next build of the menu. */
bool leave() {
    isLeaving = true;
    return true;
}

constexpr Setting settings[] = {
    {"vimodloader", isEnabled, false},
};

} // namespace

/* Most rows only come with the mods, a while after the menu. So it counts as a page that has to be opened, and what the
 * player added from it is not taken off for being missing until then. */
Page modsPage = {
    .title = "Mods",
    .opened = [](const Page & /*page*/) {},
    .hasFixedRows = true,
};

const Feature modsFeature = {
    .settings = settings,
    .init = begin,
    .background = follow,
    .stop = leave,
};
