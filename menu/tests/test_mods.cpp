#include "check.hpp"
#include "rows.hpp"

#include "core/shared.hpp"
#include "mods/emote_buttons.hpp"
#include "mods/json_reader.hpp"
#include "mods/mod_list.hpp"
#include "mods/mod_settings.hpp"
#include "mods/mods.hpp"
#include "ol/ol.hpp"

#include <cstring>
#include <string>
#include <vector>

using namespace ol;

namespace {

/* clang-format off */
/* As VI Emotes publishes them. */
constexpr const char *emotePages = R"~({"menus": [
{"description": "Emote wheel", "id": "vi_emotes", "items": [
  {"description": "Unstuck player.", "id": "stop", "label": "Reset / Unstuck (stop all)", "type": "action"},
  {"description": "", "id": "hdr_audio", "label": "--- AUDIO ---", "type": "action"},
  {"description": "Pad", "id": "bind_pad",
   "label": "Pad wheel button: RS / R3  (active: D-Pad Down + RS / R3)", "type": "action"},
  {"description": "Play music.", "id": "music", "label": "Emote music", "type": "toggle", "value": true},
  {"description": "Cycle emote music volume from 25% to 200%.", "id": "volume",
   "label": "Music volume: 100%  (press for +25%)", "type": "action"},
  {"description": "NPC sync recruitment radius from 50 to 500 metres.", "id": "radius",
   "label": "NPC sync radius: 500 m  (press for +50)", "type": "action"}
], "title": "VI Emotes"},
{"description": "", "id": "vi_emotes_rdr_1", "items": [
  {"description": "", "id": "e1", "label": "Wave \"hello\" \u00e9", "type": "action"}
], "title": "VI Emotes: 1-1"},
{"id": "trainer", "title": "Some trainer", "items": [{"id": "go", "label": "Go", "type": "action"}]}
]})~";
/* clang-format on */

/* As VIModLoader writes the pages of a mod that is no script, in front of those of scripts. */
const std::string arrowPages =
    std::string(R"~({"rows":[{"id":"arrows","title":"Some arrows","module":"GpsArrows.asi","items":[
{"id":"2","label":"On the road","description":"","type":"header"},
{"id":"3","label":"Show","description":"The arrows","type":"toggle","value":1},
{"id":"4","label":"Size","description":"","type":"float","value":1.5,"min":0.5,"max":5.0,"step":0.1},
{"id":"5","label":"Most","description":"","type":"int","value":10,"min":1,"max":30,"step":1},
{"id":"6","label":"Colour","description":"","type":"list","value":1,"options":["Blue","Pink","Red"]},
{"id":"7","label":"State","description":"63 m left","type":"info"},
{"id":"8","label":"Reset","description":"","type":"action"}]}],)~") +
    (emotePages + 1);

std::string replaced(std::string text, const std::string &part, const std::string &with) {
    const size_t at = text.find(part);
    CHECK(at != std::string::npos);
    return text.replace(at, part.size(), with);
}

/* VIModLoader, and the loader that passes the messages on. */
struct ModLoader {
    std::vector<std::string> heard; /* the kind and the text */

    explicit ModLoader(const char *settings = nullptr) {
        test::start(settings);
        box().isThere = 1;
        test::frame();
    }

    static CompanionBox &box() { return test::game.host.shared->companion; }

    /* Frames with everything that the menu sends in them. */
    void frames(int32_t count) {
        for (int32_t i = 0; i < count; i++) {
            test::game.clock += 1'000'000 / 60;
            test::frame();
            hear();
        }
    }

    void hear() {
        auto &message = box().toIt;
        if (box().passedOn != message.number) {
            heard.push_back(std::string(1, static_cast<char>(message.kind)) + std::string(message.text, message.size));
            box().passedOn = message.number;
        }
    }

    void tell(char kind, const std::string &text) {
        auto &message = box().fromIt;
        message.kind = static_cast<uint32_t>(kind);
        message.size = static_cast<uint32_t>(text.size());
        std::memcpy(message.text, text.c_str(), text.size() + 1);
        message.number++;
        frames(2);
    }

    void connect(const char *state, const std::string &list) {
        box().state = CompanionBox::State::Connected;
        tell('S', std::string(state) + "\n/data/mods");
        tell('L', list);
    }

    /* With VI Emotes in the game, and the first page open. */
    void run(const std::string &pages = emotePages) {
        connect("running", "on\tVI-Emotes\tVI-Emotes\t1.2.2\t\t3\noff\tcar\tFast car\t\tNeeds another mod\t1\n");
        tell('F', "scripts/.data/vi_emotes.json\n{\"settings\":{\"pad_button\":\"RS\",\"pad_mod\":\"DPAD_DOWN\"}}");
        tell('R', pages);
        test::openMenu();
        CHECK(rows::choose("Mods"));
        frames(1);
        heard.clear();
    }

    /* How many of the messages have this in them. */
    [[nodiscard]] int32_t count(const std::string &part) const {
        int32_t found = 0;
        for (const std::string &each : heard) {
            found += each.find(part) != std::string::npos ? 1 : 0;
        }
        return found;
    }
};

const Item *rowOf(const Page &page, const std::string &label) {
    for (const Item &item : page.items) {
        if (label == item.label() && !item.isHidden()) {
            return &item;
        }
    }
    return nullptr;
}

std::string shownBy(const Item &item) {
    char text[64];
    TextWriter out(text);
    item.shownText()(out, item);
    return text;
}

const char *const switchedOn = "vimodloader=1\n";

/* All that the menu's own page for VI Emotes needs. */
std::string fullPages() {
    const auto toggle = [](const char *id) {
        return std::string(R"({"id": ")") + id + R"(", "label": ")" + id + R"(", "type": "toggle", "value": true},)";
    };
    std::string items;
    for (const char *id :
         {"cancel_on_move", "lock_rotation", "hide_hand_weapon", "hide_back_weapon", "party_music_follow", "party_auto",
          "quick_party", "conga_anywhere", "quick_tap", "wheel_in_vehicle", "extra_pages", "ui_sounds"}) {
        items += toggle(id);
    }
    /* clang-format off */
    items += R"~(
  {"id": "sync", "label": "Toggle NPC Party Sync (Y)", "type": "action"},
  {"id": "max", "label": "Max NPCs: 200  (press for +50)", "description": "Dancers from 50 to 500.", "type": "action"},
  {"id": "pad_page", "label": "Pad page buttons: LB / RB (L1 / R1)", "type": "action"},
  {"id": "wheel_style", "label": "Wheel style: Classic RDR2", "type": "action"},
  {"id": "conga_pad", "label": "Conga Line button (pad): RS / R3 + D-Pad Right", "type": "action"},
)~";
    const std::string emotes = R"~("items": [
  {"id": "e1", "label": "Wave", "type": "action"},
  {"id": "e2", "label": "bow  [NEW]", "type": "action"},
  {"id": "e3", "label": "Doot Doot (6 7)  (W)", "type": "action"},
  {"id": "e4", "label": "Together  [NEW]  (3P)", "type": "action"},
  {"id": "e5", "label": "6 Steps  [EXP]  (W)", "type": "action"}
], "title": "VI Emotes: 1-1"})~";
    /* clang-format on */
    const std::string whole = replaced(emotePages, R"("items": [
  {"description": "Unstuck)",
                                       R"("items": [)" + items + R"({"description": "Unstuck)");
    return replaced(whole, R"("items": [
  {"description": "", "id": "e1", "label": "Wave \"hello\" \u00e9", "type": "action"}
], "title": "VI Emotes: 1-1"})",
                    emotes);
}

/* The names of the rows that the player sees. */
std::vector<std::string> namesOn(const Page &page) {
    std::vector<std::string> names;
    for (const Item &item : page.items) {
        if (!item.isHidden()) {
            names.emplace_back(item.label());
        }
    }
    return names;
}

const Page &pageOf(const Page &page, const std::string &label) {
    const Item *const row = rowOf(page, label);
    CHECK(row);
    return row->page();
}

} // namespace

TEST(jsonIsReadInItsPlace) {
    char json[] =
        R"( { "a" : [1, {"x":[true]}, "t\u0041\ud83d\ude00\n\"q\""], "skipped" : {"b":[",}"]}, "on" : true, "c" : "last" } )";
    JsonReader reader(json);
    std::vector<std::string> found;
    reader.object([&](const char *name) {
        found.emplace_back(name);
        if (sameText(name, "a")) {
            reader.list([&] { found.emplace_back(reader.text()); });
        } else if (sameText(name, "on")) {
            found.emplace_back(reader.isTrue() ? "true" : "false");
        } else if (sameText(name, "c")) {
            found.emplace_back(reader.text());
        }
    });
    CHECK(reader.isFine());
    const std::vector<std::string> expected = {"a",    "",  "",    "tA\xF0\x9F\x98\x80 \"q\"", "skipped", "on",
                                               "true", "c", "last"};
    CHECK(found == expected);
}

TEST(brokenJsonIsNoSettings) {
    const std::string whole = emotePages;
    ModSettings settings;
    for (size_t size = 0; size < whole.size(); size += 7) {
        std::string part = whole.substr(0, size);
        settings.read(part.data());
        CHECK_EQUAL(settings.pages().size(), 0);
    }
    std::string other = "[1,2]";
    settings.read(other.data());
    CHECK_EQUAL(settings.pages().size(), 0);
}

TEST(theTextOfAButtonTellsWhatItIs) {
    std::string json = emotePages;
    ModSettings settings;
    CHECK(settings.read(json.data()));
    CHECK_EQUAL(settings.pages().size(), 3);
    const ModSetting *const heading = settings.find("vi_emotes", "hdr_audio");
    CHECK(heading->kind == ModSetting::Kind::Heading);
    CHECK_EQUAL(heading->label, "AUDIO");
    const ModSetting *const volume = settings.find("vi_emotes", "volume");
    CHECK(volume->kind == ModSetting::Kind::Steps);
    CHECK_EQUAL(volume->label, "Music volume");
    CHECK_EQUAL(volume->steps.value, 100);
    CHECK_EQUAL(volume->steps.unit, "%");
    CHECK_EQUAL(volume->steps.range.min, 25);
    CHECK_EQUAL(volume->steps.range.max, 200);
    CHECK_EQUAL(volume->steps.range.step, 25);
    CHECK_EQUAL(volume->steps.pressesTo(125), 1);
    CHECK_EQUAL(volume->steps.pressesTo(75), 7); /* over the end */
    CHECK_EQUAL(volume->steps.pressesTo(80), -1);
    const ModSetting *const radius = settings.find("vi_emotes", "radius");
    CHECK_EQUAL(radius->steps.unit, " m");
    CHECK_EQUAL(radius->steps.range.max, 500);
    CHECK_EQUAL(settings.find("vi_emotes", "bind_pad")->buttons, buttons::r3 | buttons::padDown);
    const ModSetting *const button = settings.find("vi_emotes", "stop");
    CHECK(button->kind == ModSetting::Kind::Button);
    CHECK_EQUAL(button->buttons, 0U);
    CHECK_EQUAL(settings.find("vi_emotes_rdr_1", "e1")->label, "Wave \"hello\" \u00e9");
}

TEST(buttonsAreReadFromTheirNames) {
    const auto read = [](const char *text) { return buttonsIn(text, std::strlen(text)); };
    CHECK_EQUAL(read("RS / R3 + D-Pad Up"), buttons::r3 | buttons::padUp);
    CHECK_EQUAL(read("LB / L1"), buttons::l1);
    CHECK_EQUAL(read("None"), 0U);
    CHECK_EQUAL(read("RS / R3 + "), 0U);
    CHECK_EQUAL(read("RS / R3 + B"), 0U);
    CHECK_EQUAL(read(""), 0U);
}

TEST(theListKeepsWhatThePlayerWants) {
    ModList mods;
    CHECK(mods.read("on\ta\tAlpha\t1.0\t\t1\noff\tb\t\t\tNeeds C\t0\nusb\tc\tGamma\t\t\t1\n"));
    CHECK_EQUAL(mods.size(), 3);
    CHECK(mods[0].isOn && mods[0].isWanted && !mods[1].isOn && mods[2].isOnDrive && mods[2].isOn);
    CHECK_EQUAL(mods[1].name, "b"); /* it has none */
    CHECK_EQUAL(mods[1].problem, "Needs C");
    mods[0].isWanted = false;
    CHECK(!mods.read("on\ta\tAlpha\t1.0\t\t1\noff\tb\t\t\tNeeds C\t0\nusb\tc\tGamma\t\t\t1\n"));
    CHECK(!mods[0].isWanted);
    char text[64];
    TextWriter wishes(text);
    mods.writeWishes(wishes);
    CHECK_EQUAL(text, "off\ta\n");
    CHECK(mods.readWishes("on\tb\n"));
    CHECK(mods[0].isWanted && mods[1].isWanted);
    CHECK(mods.read("off\ta\tAlpha\t1.0\t\t1\n"));
    CHECK_EQUAL(mods.size(), 1);
    CHECK(!mods[0].isWanted);
}

TEST(aPageBelongsToTheModWithItsName) {
    ModList mods;
    mods.read("on\tx\tVI-Emotes\t\t\t1\non\ty\tVI-Emotes Extra\t\t\t1\non\tz\tSuperhero\t\t\t1\n");
    CHECK_EQUAL(mods.find("vi_emotes", "VI Emotes"), 0);
    CHECK_EQUAL(mods.find("vi_emotes_extra", "More"), 1);
    CHECK_EQUAL(mods.find("superman", "Superhero 1.4"), 2);
    CHECK_EQUAL(mods.find("trainer", "Some trainer"), -1);
    CHECK(mods.named("viemotes") == &mods[0]);
}

TEST(theEmotesGetFreeButtons) {
    char text[512];
    emoteButtons::IsUsed isHotkey = [](uint32_t /*buttons*/) { return false; };
    const uint32_t ours[] = {buttons::r3 | buttons::padLeft, buttons::r3 | buttons::padRight};
    const auto choose = [&](const char *saved, List<const uint32_t> taken) {
        TextWriter out(text);
        const char *const name = emoteButtons::choose(saved, taken, isHotkey, out).name;
        return std::string(name ? name : "(stays)");
    };
    CHECK_EQUAL(choose("", ours), "R3 + D-pad Down");
    CHECK_EQUAL(text, R"({"settings":{"pad_button":"RS","pad_mod":"DPAD_DOWN","version":15}})");
    const std::string first =
        R"({"settings":{"conga_pad":"DPAD_UP","conga_pad_mod":"RS","pad_button":"RS","pad_mod":"DPAD_LEFT","version":15}})";
    CHECK_EQUAL(choose(first.c_str(), ours), "R3 + D-pad Down");
    CHECK_EQUAL(text, replaced(first, "DPAD_LEFT", "DPAD_DOWN"));
    const uint32_t others[] = {buttons::r3 | buttons::padDown, buttons::r3 | buttons::padRight};
    CHECK_EQUAL(choose(first.c_str(), others), "(stays)"); /* its first ones are free */
    const uint32_t more[] = {buttons::r3 | buttons::padLeft, buttons::r3 | buttons::padDown};
    CHECK_EQUAL(choose(first.c_str(), more), "R3 + D-pad Right"); /* up is for the conga line */
    CHECK_EQUAL(choose(replaced(first, "DPAD_LEFT", "LB").c_str(), ours), "(stays)");
    CHECK_EQUAL(choose("{broken", ours), "(stays)");

    /* Hotkeys that are held with R3 alone keep their buttons too, as long as others are left. */
    isHotkey = [](uint32_t buttons) { return buttons == (buttons::r3 | buttons::padDown); };
    const uint32_t wheel[] = {buttons::r3 | buttons::padLeft};
    CHECK_EQUAL(choose(first.c_str(), wheel), "R3 + D-pad Right");
    CHECK_EQUAL(choose(first.c_str(), ours), "R3 + D-pad Down");
    isHotkey = [](uint32_t buttons) { return buttons == (buttons::r3 | buttons::padLeft); };
    CHECK_EQUAL(choose(first.c_str(), {}), "R3 + D-pad Down");
    isHotkey = [](uint32_t /*buttons*/) { return true; };
    CHECK_EQUAL(choose(first.c_str(), ours), "R3 + D-pad Down");
}

TEST(aMenuWithoutVIModLoaderHasNoRowForIt) {
    test::start();
    test::openMenu();
    CHECK(!rows::select("Mods"));
}

TEST(modsAreHiddenUntilThePlayerWantsThem) {
    ModLoader loader;
    CHECK(loader.box().wish == CompanionBox::Wish::No);
    test::openMenu();
    CHECK(rows::choose("Mods"));
    CHECK(test::shows(">VIModLoader (Experimental)<"));
    CHECK(test::shows(">Enable VIModLoader<"));
    CHECK(!test::shows(">Now<"));
    CHECK(test::choose("Enable VIModLoader"));
    loader.frames(1);
    CHECK(loader.box().wish == CompanionBox::Wish::Yes);
    loader.box().state = CompanionBox::State::Starting;
    loader.frames(2);
    CHECK(test::shows(">Now<"));
    CHECK(test::shows(">Loading your mods, 1 s<"));
    test::game.clock += 6'000'000;
    loader.frames(1);
    CHECK(test::shows(">Loading your mods, 7 s<"));
    loader.connect("empty", "");
    CHECK(test::shows(">/data/mods<"));
    loader.tell('L', "on\ta\tAlpha\t1.0\t\t1\n");
    CHECK(test::shows(">Alpha<"));
    CHECK(!test::shows(">/data/mods<"));
    CHECK(test::choose("Enable VIModLoader"));
    loader.frames(2);
    CHECK(loader.box().wish == CompanionBox::Wish::No);
    CHECK(!test::shows(">Alpha<"));
}

TEST(vIModLoaderIsStartedAgainWithTheMenu) {
    ModLoader loader(switchedOn);
    CHECK(loader.box().wish == CompanionBox::Wish::Yes);
}

TEST(theButtonsOfTheEmotesAreChangedBeforeTheModsStart) {
    ModLoader loader(switchedOn);
    loader.connect("waiting", "on\tVI-Emotes\tVI-Emotes\t1.2.2\t\t3\n");
    CHECK_EQUAL(loader.count("Fscripts/.data/vi_emotes.json"), 1);
    CHECK_EQUAL(loader.count("G"), 0);
    loader.tell('F', "scripts/.data/vi_emotes.json");
    loader.frames(3);
    CHECK_EQUAL(loader.heard.size(), 3U);
    CHECK_EQUAL(loader.heard[1], "Fscripts/.data/vi_emotes.json\n"
                                 R"({"settings":{"pad_button":"RS","pad_mod":"DPAD_DOWN","version":15}})");
    CHECK_EQUAL(loader.heard[2], "G");
    CHECK_EQUAL(test::game.message, "VI Emotes opens with R3 + D-pad Down");
}

TEST(otherModsStartRightAway) {
    ModLoader loader(switchedOn);
    loader.connect("waiting", "on\ta\tAlpha\t1.0\t\t1\n");
    loader.frames(2);
    CHECK_EQUAL(loader.heard.size(), 1U);
    CHECK_EQUAL(loader.heard[0], "G");
}

TEST(modsStartWithoutAnAnswerToo) {
    ModLoader loader(switchedOn);
    loader.connect("waiting", "on\tVI-Emotes\tVI-Emotes\t1.2.2\t\t3\n");
    CHECK_EQUAL(loader.count("G"), 0);
    test::game.clock += 4'000'000;
    loader.frames(3);
    CHECK_EQUAL(loader.count("G"), 1);
}

TEST(eachModHasItsPage) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::shows(">VI-Emotes<"));
    CHECK(test::shows(">Fast car<"));
    CHECK(test::shows(">Some trainer<")); /* of no mod that is known */
    CHECK(!test::shows(">VI Emotes: 1-1<"));
    CHECK(!test::shows(">Now<"));
    CHECK_EQUAL(shownBy(*rowOf(modsPage, "VI-Emotes")), "On");
    CHECK_EQUAL(shownBy(*rowOf(modsPage, "Fast car")), "Off");
    CHECK(test::choose("VI-Emotes"));
    const Page &emotes = rowOf(modsPage, "VI-Emotes")->page();
    CHECK(rowOf(emotes, "AUDIO")->kind() == ItemKind::Section);
    CHECK(rowOf(emotes, "Emote music")->toggle());
    CHECK_EQUAL(shownBy(*rowOf(emotes, "Music volume")), "100%");
    CHECK_EQUAL(rowOf(emotes, "VI Emotes: 1-1")->page().items.size(), 1);
    test::press(buttons::circle);
    CHECK(test::choose("Fast car"));
    CHECK(test::shows(">Needs another mod<"));
    CHECK(!test::shows(">Emote music<"));
}

TEST(aModIsSwitchedForTheNextStart) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::shows(">Emote music<"));
    CHECK(test::choose("Enable"));
    loader.frames(3);
    CHECK_EQUAL(loader.count("Woff\tVI-Emotes\n"), 1);
    loader.tell('W', "off\tVI-Emotes\n");
    CHECK(!test::shows(">Emote music<"));
    CHECK(test::shows(">Changes the next time you open the game<"));
    CHECK(test::choose("Enable"));
    loader.frames(3);
    CHECK_EQUAL(loader.heard.back(), "W");
    loader.tell('W', "");
    CHECK(test::shows(">Emote music<"));
}

TEST(rowsOfAModSendCommands) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::choose("Reset / Unstuck (stop all)"));
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("menu_id":"vi_emotes","item_id":"stop","type":"action","value":false})"), 1);
    CHECK(test::choose("Emote music"));
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("item_id":"music","type":"toggle","value":false})"), 1);
    CHECK_EQUAL(loader.count(R"("seq":2,)"), 1);
}

TEST(aNumberIsReachedWithManyPresses) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::select("Music volume"));
    test::press(buttons::padRight);
    test::press(buttons::padRight);
    loader.frames(1);
    CHECK_EQUAL(shownBy(*selectedItem()), "150%");
    loader.frames(60);
    CHECK_EQUAL(loader.count(R"("item_id":"volume")"), 2);
    /* On the way there, the player still sees the wanted number. */
    loader.tell('R', replaced(emotePages, "volume: 100%", "volume: 125%"));
    CHECK_EQUAL(shownBy(*selectedItem()), "150%");
    loader.tell('R', replaced(emotePages, "volume: 100%", "volume: 150%"));
    loader.frames(200);
    CHECK_EQUAL(loader.count(R"("item_id":"volume")"), 2);
    CHECK_EQUAL(shownBy(*selectedItem()), "150%");
}

TEST(twoNumbersAreReachedOneAfterTheOther) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::select("Music volume"));
    test::press(buttons::padRight);
    CHECK(test::select("NPC sync radius"));
    test::press(buttons::padLeft);
    test::press(buttons::padLeft);
    loader.frames(120);
    CHECK_EQUAL(shownBy(*selectedItem()), "400 m");
    CHECK_EQUAL(loader.count(R"("item_id":"radius")"), 8); /* 50, 100 and so on up to 400 */
    std::string pages = replaced(emotePages, "radius: 500 m", "radius: 400 m");
    loader.tell('R', pages);
    loader.frames(60);
    CHECK_EQUAL(loader.count(R"("item_id":"volume")"), 1);
    loader.tell('R', replaced(pages, "volume: 100%", "volume: 125%"));
    loader.frames(200);
    CHECK_EQUAL(loader.count(R"("item_id":"radius")"), 8);
    CHECK_EQUAL(loader.count(R"("item_id":"volume")"), 1);
    CHECK_EQUAL(shownBy(*selectedItem()), "400 m");
}

TEST(theMenuMakesRoomForAButton) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::choose("Pad wheel button: RS / R3  (active: D-Pad Down + RS / R3)"));
    loader.frames(2);
    CHECK(isMenuOpen());
    loader.tell('R', replaced(emotePages, "RS / R3  (active: D-Pad Down + RS / R3)", "[PRESS BUTTON OR COMBO...]"));
    loader.frames(2);
    CHECK(!isMenuOpen());
    CHECK_EQUAL(test::game.message, "Press the new buttons now, together.");
}

TEST(buttonsOfTwoThingsAreShown) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::choose("VI-Emotes"));
    CHECK(!test::shows(">The quick wheel has these buttons too<"));
    loader.tell('R', replaced(emotePages, "active: D-Pad Down", "active: D-Pad Left"));
    CHECK(test::shows(">The quick wheel has these buttons too<"));
}

TEST(hotkeysWithR3AloneMakeRoomForTheEmotes) {
    const std::string settings = std::string(switchedOn) + "hotkey_hold=3\nhotkey_r1_down=player/full_heal\n" +
                                 "hotkey_r1_right=player/god_mode\nhotkey_r1_l1=player/full_heal\n";
    ModLoader loader(settings.c_str());
    const uint32_t wheel = buttons::r3 | buttons::padDown;
    CHECK(isHotkey(wheel));
    loader.connect("waiting", "on\tVI-Emotes\tVI-Emotes\t1.2.2\t\t3\n");
    loader.tell('F', "scripts/.data/vi_emotes.json");
    loader.frames(3);
    CHECK_EQUAL(test::game.message, "VI Emotes opens with R3 + D-pad Down"); /* there is nothing else left */
    CHECK(isHotkey(wheel));
    loader.tell('S', "running\n/data/mods");
    loader.tell('R', fullPages());
    CHECK_EQUAL(test::game.message, "R3 + D-pad Down is paused. VI Emotes uses these buttons");
    CHECK(!isHotkey(wheel));
    CHECK(isHotkey(buttons::r3 | buttons::l1));
    test::openMenu();
    CHECK(rows::choose("Settings"));
    CHECK(rows::choose("Hotkeys"));
    test::frame();
    CHECK(test::shows(">Full heal (paused)<"));
    test::press(test::openCombo);

    /* The emotes get their buttons, and L1 for another page of their wheel. */
    const auto seen = [](uint32_t held) { return held & ~test::frame(held); };
    test::frame(buttons::r3);
    CHECK_EQUAL(seen(wheel), wheel);
    CHECK_EQUAL(seen(wheel | buttons::l1), wheel | buttons::l1);
    test::frame();
    test::frame(buttons::r3);
    CHECK_EQUAL(seen(buttons::r3 | buttons::l1), buttons::r3);
    test::frame();

    /* The conga line goes to another button, and the hotkey is back. */
    loader.tell('R', replaced(fullPages(), "D-Pad Down + RS / R3", "D-Pad Up + RS / R3"));
    CHECK(isHotkey(wheel));
}

TEST(theButtonsOfAModStayWithIt) {
    const std::string settings = std::string(switchedOn) + "hotkey_hold=3\nhotkey_r1_up=player/full_heal\n";
    ModLoader loader(settings.c_str());
    loader.run(replaced(emotePages, R"("label": "Go")", R"("label": "Go: RS / R3 + D-Pad Up")"));
    test::press(test::openCombo);
    CHECK(!isHotkey(buttons::r3 | buttons::padUp));
    CHECK(!isHotkey(buttons::r3 | buttons::padDown));
}

TEST(otherHotkeysDoNotMindTheEmotes) {
    const std::string settings = std::string(switchedOn) + "hotkey_r1_down=player/full_heal\n";
    ModLoader loader(settings.c_str());
    loader.run(fullPages());
    test::press(test::openCombo);
    constexpr uint32_t hold = buttons::r3 | buttons::r1;
    CHECK(isHotkey(hold | buttons::padDown));
    test::frame(hold);
    CHECK_EQUAL(test::frame(hold | buttons::padDown), buttons::padDown); /* so the emotes do not see it */
    test::frame();
}

TEST(aLostModLoaderLeavesNoRows) {
    ModLoader loader(switchedOn);
    loader.run();
    loader.box().state = CompanionBox::State::Failed;
    loader.frames(2);
    CHECK(test::shows(">Did not start<"));
    CHECK(!test::shows(">VI-Emotes<"));
    CHECK_EQUAL(modsPage.items.size(), 4);
}

TEST(aNumberThatDoesNotComeIsGivenUp) {
    ModLoader loader(switchedOn);
    loader.run();
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::select("Music volume"));
    test::press(buttons::padRight);
    loader.frames(600); /* the mod never changes it */
    CHECK_EQUAL(loader.count(R"("item_id":"volume")"), 2);
    CHECK_EQUAL(shownBy(*selectedItem()), "100%");
}

TEST(thePlayerHearsWhenTheModsAreReady) {
    ModLoader loader;
    test::openMenu();
    CHECK(rows::choose("Mods"));
    CHECK(test::choose("Enable VIModLoader"));
    loader.connect("entering", "on\tVI-Emotes\tVI-Emotes\t1.2.2\t\t3\n");
    loader.tell('S', "running\n/data/mods");
    CHECK(test::shows(">Loading your mods, 1 s<")); /* their pages are still missing */
    CHECK(std::string(test::game.message) != "Your mods are ready.");
    loader.tell('R', emotePages);
    CHECK_EQUAL(test::game.message, "Your mods are ready.");
    CHECK(!test::shows(">Now<"));
}

TEST(vIEmotesHasAPageOfThisMenu) {
    ModLoader loader(switchedOn);
    loader.run(fullPages());
    const Page &page = pageOf(modsPage, "VI-Emotes");
    const std::vector<std::string> expected = {"Enable",
                                               "Play an emote",
                                               "Random emote",
                                               "Stop everything",
                                               "Party mode",
                                               "Conga line",
                                               "Emote wheel",
                                               "Music",
                                               "Volume",
                                               "Stop when I move",
                                               "Keep facing the same way",
                                               "Put away the weapon in my hand",
                                               "Hide the weapon on my back",
                                               "Original menu"};
    CHECK(namesOn(page) == expected);
    const Page &original = pageOf(page, "Original menu");
    CHECK(rowOf(original, "Emote music"));
    CHECK(rowOf(original, "VI Emotes: 1-1"));
    CHECK(!rowOf(original, "Enable"));

    const Page &wheel = pageOf(page, "Emote wheel");
    CHECK_EQUAL(shownBy(*rowOf(wheel, "Opens with")), "R3 + D-pad Down");
    CHECK_EQUAL(*rowOf(wheel, "Change page with")->choice().index, 0);
    CHECK_EQUAL(*rowOf(wheel, "Look")->choice().index, 1);
    CHECK_EQUAL(shownBy(*rowOf(pageOf(page, "Conga line"), "Buttons")), "R3 + D-pad Right");
    CHECK_EQUAL(*rowOf(pageOf(page, "Party mode"), "Most people")->number().value, 200);

    /* Without music there is no volume. */
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::choose("Music"));
    CHECK(!rowOf(page, "Volume"));
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("menu_id":"vi_emotes","item_id":"music","type":"toggle","value":false})"), 1);

    CHECK(test::choose("Enable"));
    loader.frames(3);
    CHECK_EQUAL(loader.count("Woff\tVI-Emotes\n"), 1);
    CHECK(test::shows(">Changes the next time you open the game<"));
    CHECK(!test::shows(">Play an emote<"));
}

TEST(switchesStayWhereThePlayerPutThem) {
    const std::string pages = fullPages(); /* with music, as before the player switched it off */
    ModLoader loader(switchedOn);
    loader.run(pages);
    const auto own = [] { return rowOf(pageOf(modsPage, "VI-Emotes"), "Music")->toggle(); };
    const auto original = [] {
        return rowOf(pageOf(pageOf(modsPage, "VI-Emotes"), "Original menu"), "Emote music")->toggle();
    };
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::choose("Music"));
    loader.frames(3);
    CHECK(!own());
    CHECK(!original()); /* the mod did not publish it yet */
    loader.tell('R', replaced(pages, "volume: 100%", "volume: 125%"));
    CHECK(!own());
    CHECK(!original());
    CHECK(test::choose("Original menu"));
    CHECK(test::choose("Emote music"));
    loader.frames(3);
    CHECK(own());
    CHECK(original());
    loader.frames(150);
    loader.tell('R', replaced(pages, R"("label": "Emote music", "type": "toggle", "value": true)",
                              R"("label": "Emote music", "type": "toggle", "value": false)"));
    CHECK(!own()); /* something else switched it since then */
    CHECK(!original());
}

TEST(rowsOfTheOwnPageSendWhatTheModKnows) {
    ModLoader loader(switchedOn);
    loader.run(fullPages());
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::choose("Stop everything"));
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("item_id":"stop","type":"action")"), 1);
    CHECK(test::choose("Party mode"));
    CHECK(test::choose("Start or stop"));
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("item_id":"sync")"), 1);
    CHECK(test::select("How far"));
    test::press(buttons::padLeft);
    loader.frames(200);
    CHECK_EQUAL(loader.count(R"("item_id":"radius")"), 18); /* to 450 over the end, and again as it does not come */
    test::press(buttons::circle);
    CHECK(test::choose("Emote wheel"));
    CHECK(test::select("Look"));
    test::press(buttons::padRight);
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("item_id":"wheel_style")"), 1);
}

TEST(aModHasAllKindsOfRows) {
    ModLoader loader(switchedOn);
    loader.run();
    loader.tell('L', "on\tVI-Emotes\tVI-Emotes\t1.2.2\t\tpose.asi\non\tArrows\tArrows\t\t\tother.asi,gpsarrows.asi\n");
    loader.tell('R', arrowPages);
    CHECK(test::choose("Arrows"));
    const Page &page = pageOf(modsPage, "Arrows");
    using Names = std::vector<std::string>;
    CHECK(namesOn(page) == (Names{"Enable", "On the road", "Show", "Size", "Most", "Colour", "State", "Reset"}));
    CHECK_EQUAL(shownBy(*rowOf(page, "State")), "63 m left");
    CHECK(rowOf(page, "Show")->toggle());
    CHECK(test::shows(">1.5<"));
    const Item &colour = *rowOf(page, "Colour");
    CHECK_EQUAL(colour.choice().names[*colour.choice().index], "Pink");
    CHECK(rowOf(pageOf(modsPage, "VI-Emotes"), "Play an emote") == nullptr);
    CHECK(rowOf(pageOf(modsPage, "VI-Emotes"), "Emote music") != nullptr);
}

TEST(rowsOfAModSendTheirValue) {
    ModLoader loader(switchedOn);
    loader.run();
    loader.tell('L', "on\tArrows\tArrows\t\t\tgpsarrows.asi\n");
    loader.tell('R', arrowPages);
    CHECK(test::choose("Arrows"));
    CHECK(test::choose("Show"));
    loader.frames(12);
    CHECK_EQUAL(loader.heard.back(), "P3 0");
    CHECK(test::select("Size"));
    for (int32_t i = 0; i < 3; i++) {
        test::press(buttons::padRight);
    }
    loader.frames(12);
    CHECK_EQUAL(loader.heard.back(), "P4 1.8");
    CHECK(test::select("Most"));
    test::press(buttons::padLeft);
    loader.frames(12);
    CHECK_EQUAL(loader.heard.back(), "P5 9");
    CHECK(test::select("Colour"));
    test::press(buttons::padRight);
    loader.frames(12);
    CHECK_EQUAL(loader.heard.back(), "P6 2");
    loader.heard.clear();
    CHECK(test::choose("Reset"));
    CHECK(test::choose("Reset"));
    loader.frames(30);
    CHECK_EQUAL(loader.count("P8 "), 2);
}

TEST(aValueStaysWhileTheModTakesIt) {
    ModLoader loader(switchedOn);
    loader.run();
    loader.tell('L', "on\tArrows\tArrows\t\t\tgpsarrows.asi\n");
    loader.tell('R', arrowPages);
    CHECK(test::choose("Arrows"));
    CHECK(test::select("Size"));
    test::press(buttons::padRight);
    loader.frames(3);
    loader.tell('R', replaced(arrowPages, "63 m", "62 m")); /* from just before */
    CHECK(test::shows(">1.6<"));
    loader.tell('R', replaced(arrowPages, "1.5,", "1.6,"));
    loader.tell('R', arrowPages); /* the mod was reset since then */
    CHECK(test::shows(">1.5<"));
    test::press(buttons::padRight);
    loader.frames(3);
    CHECK(test::shows(">1.6<"));
    loader.frames(120); /* the mod did not take it */
    CHECK(test::shows(">1.5<"));
}

TEST(emotesAreOnOneListFromAToZ) {
    ModLoader loader(switchedOn);
    loader.run(fullPages());
    const Page &list = pageOf(pageOf(modsPage, "VI-Emotes"), "Play an emote");
    using Names = std::vector<std::string>;
    CHECK(namesOn(list) == (Names{"Show", "6 Steps", "bow", "Doot Doot (6 7)", "Together", "Wave"}));
    CHECK_EQUAL(shownBy(*rowOf(list, "Together")), "3 people");
    CHECK_EQUAL(shownBy(*rowOf(list, "6 Steps")), "Moving");
    CHECK_EQUAL(shownBy(*rowOf(list, "Wave")), "");
    CHECK(test::choose("VI-Emotes"));
    CHECK(test::choose("Play an emote"));
    CHECK(test::select("Show"));
    test::press(buttons::padRight);
    CHECK(namesOn(list) == (Names{"Show", "6 Steps", "Doot Doot (6 7)"}));
    test::press(buttons::padRight);
    CHECK(namesOn(list) == (Names{"Show", "Together"}));
    test::press(buttons::padRight);
    CHECK(namesOn(list) == (Names{"Show", "6 Steps", "bow", "Together"}));
    test::press(buttons::padRight);
    CHECK(test::choose("Doot Doot (6 7)"));
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("menu_id":"vi_emotes_rdr_1","item_id":"e3","type":"action")"), 1);
}

TEST(aRandomEmoteIsForOnePerson) {
    ModLoader loader(switchedOn);
    loader.run(fullPages());
    CHECK(test::choose("VI-Emotes"));
    for (int32_t i = 0; i < 20; i++) {
        CHECK(test::choose("Random emote"));
        loader.frames(12);
    }
    CHECK_EQUAL(loader.count(R"("menu_id":"vi_emotes_rdr_1")"), 20);
    CHECK_EQUAL(loader.count(R"("item_id":"e4")"), 0);
}

TEST(anEmoteCanBeAFavourite) {
    const std::string path = "mods/vi_emotes/play_an_emote/bow";
    const std::string saved = std::string(switchedOn) + "quick_access_started=1\nquick_access=" + path + "\n";
    ModLoader loader(saved.c_str());
    /* The mods come later than the menu. */
    test::openMenu();
    CHECK(rows::choose("Quick access"));
    CHECK(test::shows(">Bow (not there now)<"));
    closeMenu();
    loader.frames(1);
    loader.run(fullPages());
    CHECK(rows::choose("Quick access"));
    CHECK(test::choose("bow"));
    loader.frames(12);
    CHECK_EQUAL(loader.count(R"("item_id":"e2","type":"action")"), 1);

    CHECK(!test::shows(">On now<")); /* the switches of a mod are about how it works */

    /* The mod has more emotes after an update, so they have other numbers. */
    const std::string updated =
        replaced(fullPages(), R"("e1", "label": "Wave")", R"("e7", "label": "Ace", "type": "action"},
  {"id": "e8", "label": "Wave")");
    ModLoader next(replaced(saved, "emote/bow", "emote/wave").c_str());
    next.run(updated);
    CHECK(rows::choose("Quick access"));
    CHECK(test::choose("Wave"));
    next.frames(12);
    CHECK_EQUAL(next.count(R"("item_id":"e8","type":"action")"), 1);
}

TEST(anUpdateThatBreaksTheOwnPageLeavesTheOneOfTheMod) {
    ModLoader loader(switchedOn);
    loader.run(replaced(fullPages(), R"("id": "sync")", R"("id": "party")"));
    const Page &page = pageOf(modsPage, "VI-Emotes");
    CHECK(rowOf(page, "Enable"));
    CHECK(rowOf(page, "Emote music"));
    CHECK(!rowOf(page, "Original menu"));
}

TEST(theOwnPageIsEasyToRead) {
    ModLoader loader(switchedOn);
    loader.run(fullPages());
    const Page &page = pageOf(modsPage, "VI-Emotes");
    int32_t explained = 0;
    for (const Page *each : {&page, &pageOf(page, "Play an emote"), &pageOf(page, "Party mode"),
                             &pageOf(page, "Conga line"), &pageOf(page, "Emote wheel")}) {
        for (const Item &item : each->items) {
            const std::string text = item.explanation() ? item.explanation() : "";
            CHECK(text.size() <= 95 && (text.empty() || text.back() != '.'));
            explained += text.empty() ? 0 : 1;
        }
    }
    CHECK(explained > 12);
}
