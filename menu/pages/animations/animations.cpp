#include "animations/animations.hpp"

#include "animations/behaviour.hpp"
#include "animations/clip.hpp"
#include "animations/clips.hpp"
#include "animations/paired.hpp"
#include "animations/people.hpp"

using namespace ol;

namespace {

bool loop;
int32_t blend;

Clip chosen;

void start() {
    constexpr float blendSeconds[] = {0.25F, 0.5F, 1.0F};
    const List<const Person> people = animated::choosePeople();
    for (const Person &person : people) {
        chosen.play(person, blendSeconds[blend], loop);
    }
    if (people.size() == 0) {
        showHelp("There is nobody on foot to play it.");
    }
}

ClipLoader loader(start);

void stop() {
    loader.cancel();
    animated::stopPeople();
}

void choose(const CatalogEntry &entry) {
    chosen = Clip::of(entry);
    loader.load(chosen);
}

void reset() {
    loader.cancel();
    animated::forgetPeople();
}

constexpr const char *blendNames[] = {"Off", "Smooth", "Very smooth", nullptr};

constexpr Setting settings[] = {
    {"animation_on", animated::playOn, animated::target::names, animated::target::me},
    {"animation_radius", animated::radius, animated::radiusRange},
    {"animation_loop", loop, true},
    {"animation_blend", blend, blendNames, 1},
};

void openClips(const Page &page);

Page clipsPage = {.title = "Clips", .opened = openClips};

void openClips(const Page & /*page*/) {
    static Catalog clips;
    clips = {
        .groups = clipGroups,
        .choose = choose,
        .needs = needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>,
    };
    clips.open(clipsPage);
}

constexpr Item items[] = {
    Action("Stop animation", stop).needs(needs<natives::pedStopTasks>),
    Choice("Play on", animated::playOn, animated::target::names),
    Number("Radius (m)", animated::radius, animated::radiusRange),
    Submenu("Clips", clipsPage),
    Submenu("Paired animations", pairedPage),
    Submenu("Things to do", thingsToDoPage),
    Submenu("Face and walk", facePage),
    Section("How clips are played"),
    Toggle("Loop", loop),
    Choice("Blend", blend, blendNames),
};

} // namespace

const Feature animationsFeature = {.settings = settings, .init = reset, .frame = [] { loader.update(); }};

const Page animationsPage = {.title = "Animations Menu", .items = items};
