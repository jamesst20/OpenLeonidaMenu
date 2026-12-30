#include "common/catalog_name.hpp"
#include "common/fixed_list.hpp"
#include "common/picture_change.hpp"
#include "misc/misc.hpp"
#include "misc/night_goggles.hpp"
#include "misc/screen_effects.hpp"
#include "misc/wireframe.hpp"

using namespace ol;

namespace {

/* --- Camera shake ---------------------------------------------------------------------------- */

int32_t shake;
int32_t shakeAmount;

constexpr const char *shakeNames[] = {"Off", "Hand", "Drunk", nullptr};
constexpr uint32_t shakes[] = {0, 0xec6aa82d, 0x38208c89};
static_assert(count(shakeNames) == count(shakes) + 1, "one name for each shake");

void stopShake() {
    menu::natives::cameraStopShake.call(1);
}

/* The game ends it by itself after a while. */
void keepShaking() {
    if (!menu::natives::cameraShaking.call<bool>()) {
        menu::natives::cameraShake.call(shakes[shake], static_cast<float>(shakeAmount) / 10.0F);
    }
}

/* --- Screen effects -------------------------------------------------------------------------- */

constexpr uint32_t noEffect = 0;

bool nightVision;
bool drunk;
uint32_t chosenEffect;  /* from the list, or none */
int32_t effectStrength; /* percent */

void showEffect(uint32_t effect) {
    if (effect == noEffect) {
        menu::natives::screenEffectClear.call();
        return;
    }
    menu::natives::screenEffect.call(effect);
    menu::natives::screenEffectStrength.call(static_cast<float>(effectStrength) / 100.0F);
}

/* The game shows one at a time. */
uint32_t wantedEffect(const Player &player) {
    constexpr uint32_t nightVisionEffect = 0x8655eac1;
    constexpr uint32_t drunkEffect = 0x926b7772;
    const bool isAiming = aimNightVision && padInput().isHeld(buttons::l2) && !player.vehicle();
    if (nightVision || nightGoggles || isAiming) {
        return nightVisionEffect;
    }
    return drunk ? drunkEffect : chosenEffect;
}

void updateEffect(const Player &player) {
    static uint32_t shown;
    static int32_t shownStrength;
    const uint32_t effect = wantedEffect(player);
    if (effect != shown || (effect != noEffect && effectStrength != shownStrength)) {
        showEffect(effect);
        shown = effect;
        shownStrength = effectStrength;
    }
}

EntitySwitch drunkWalk(drunk, [](const Entity &player, bool on) {
    menu::natives::pedDrunk.call(player, on, on ? 1.0F : 0.0F);
});

void frame() {
    constexpr uint32_t shakeFrames = 10;
    const Player player = Player::current();
    drunkWalk.update(player);
    updateEffect(player);
    if (shake != 0 && frameNumber() % shakeFrames == 0) {
        keepShaking();
    }
}

/* --- The pages ------------------------------------------------------------------------------- */

/* The game skips some of its changes. */
bool isSwitchedOff(const CatalogEntry &effect) {
    constexpr uintptr_t flagsField = 0x48;
    constexpr uint32_t off = 0x40;
    const PictureChange *const change = findPictureChange(static_cast<uint32_t>(effect.id));
    return change && (memory::read<uint32_t>(reinterpret_cast<uintptr_t>(change) + flagsField) & off) != 0;
}

int32_t countWorking(const CatalogGroup &group) {
    int32_t working = 0;
    for (const CatalogEntry &effect : group.entries) {
        working += isSwitchedOff(effect) ? 0 : 1;
    }
    return working;
}

/* All groups, without the effects that can do nothing as long as there is room to leave them out. */
List<const CatalogGroup> workingEffects() {
    constexpr int32_t room = 256;
    static FixedList<CatalogEntry, room> effects;
    static FixedList<CatalogGroup, Catalog::mostGroups> groups;
    effects.clear();
    groups.clear();
    for (const CatalogGroup &group : screenEffectGroups) {
        const int32_t working = countWorking(group);
        if (working == group.entries.size() || effects.size() + working > room) {
            groups.add(group);
            continue;
        }
        const CatalogEntry *const first = effects.end();
        for (const CatalogEntry &effect : group.entries) {
            if (!isSwitchedOff(effect)) {
                effects.add(effect);
            }
        }
        groups.add({.name = group.name, .icon = group.icon, .entries = {first, working}});
    }
    return groups;
}

extern Page allEffectsPage;

void openEffects(const Page & /*page*/) {
    static Catalog effects;
    effects = {
        .groups = workingEffects(),
        .choose = [](const CatalogEntry &entry) { chosenEffect = static_cast<uint32_t>(entry.id); },
        .needs = needs<effectNeeds>,
    };
    effects.open(allEffectsPage);
}

Page allEffectsPage = {.title = "All screen effects", .opened = openEffects, .keepsRows = true};

void writeChosenEffect(TextWriter &out) {
    const char *const name = nameIn(screenEffectGroups, chosenEffect);
    out.append(name ? name : "None");
}

void writeShakeAmount(TextWriter &out, const Item & /*item*/) {
    out.append(shakeAmount * 10, "%");
}

constexpr IntRange amountRange = {.min = 1, .max = 30, .step = 1, .initial = 10};
constexpr IntRange strengthRange = {.min = 10, .max = 100, .step = 10, .initial = 100};

constexpr Setting settings[] = {
    {"shake_amount", shakeAmount, amountRange},
    {"screen_effect_strength", effectStrength, strengthRange},
};

constexpr const OffsetId *shakeNeeds =
    needs<menu::natives::cameraShake, menu::natives::cameraShaking, menu::natives::cameraStopShake>;

constexpr Item shakeItems[] = {
    Choice("Camera shake", shake, shakeNames)
        .onChange(stopShake)
        .needs(shakeNeeds)
        .about("The camera shakes all the time"),
    Number("Shake strength", shakeAmount, amountRange)
        .shows(writeShakeAmount)
        .partOf([] { return shake != 0; })
        .onChange(stopShake)
        .needs(shakeNeeds)
        .about("How hard the camera shakes; 100% is normal"),
};

constexpr Item screenEffectItems[] = {
    Toggle("Night vision", nightVision).needs(needs<effectNeeds>).about("You can see in the dark"),
    Toggle("Night vision goggles", nightGoggles)
        .needs(needs<effectNeeds, Clothes::needs>)
        .about("Your character wears them too, and gets the hat or glasses back later"),
    Toggle("Wireframe", wireframe).needs(wireframeNeeds).about("Draws the world with lines only"),
    Toggle("Drunk mode", drunk)
        .needs(needs<effectNeeds, menu::natives::pedDrunk>)
        .about("You walk as if you were drunk, and the picture shows it"),
    Submenu("All screen effects", allEffectsPage)
        .shows(writeChosenEffect)
        .about("Every effect of the game; only one at a time"),
    Number("Effect strength", effectStrength, strengthRange, "%")
        .about("How strong the screen effect is, also for night vision"),
    Action("Stop screen effect", [] { chosenEffect = noEffect; }).about("Ends the one from All screen effects"),
};

} // namespace

bool aimNightVision;

const Feature viewFeature = {.settings = settings, .frame = frame};

const Rows shakeRows = shakeItems;
const Rows screenEffectRows = screenEffectItems;
