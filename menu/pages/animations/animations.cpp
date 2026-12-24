#include "animations/animations.hpp"

#include "animations/behaviour.hpp"
#include "animations/clip.hpp"
#include "animations/clips.hpp"
#include "animations/favourites.hpp"
#include "animations/paired.hpp"
#include "animations/people.hpp"
#include "animations/tennis.hpp"

using namespace ol;

namespace {

bool loop;
int32_t blend;

Clip chosen;

/* What the menu shows about the clip that was played last. */
class NowPlaying {
  public:
    void start() { seenAt_ = frameNumber(); }
    void stop() { progress_ = -1.0F; }

    /* Call it in every frame. */
    void update() {
        const Person person = animated::firstOfPeople();
        const bool canAsk = chosen && person && areKnown(needs<menu::natives::animationProgress>);
        const float progress = canAsk ? chosen.progress(person) : 0.0F;
        if (progress > 0) {
            seenAt_ = frameNumber();
            progress_ = progress;
        } else if (frameNumber() - seenAt_ > patience) {
            stop();
        }
    }

    void write(TextWriter &out) const {
        if (progress_ < 0) {
            out.append("Nothing");
            return;
        }
        out.append(nameOf(chosen), ", ", static_cast<int32_t>(progress_ * 100.0F), " %");
    }

  private:
    static constexpr uint32_t patience = 10; /* frames, as it is at 0 between two rounds */

    float progress_ = -1.0F;
    uint32_t seenAt_ = 0;
};

NowPlaying nowPlaying;

void start() {
    constexpr float blendSeconds[] = {0.25F, 0.5F, 1.0F};
    const List<const Person> people = animated::choosePeople();
    for (const Person &person : people) {
        chosen.play(person, blendSeconds[blend], loop);
    }
    nowPlaying.start();
    if (people.size() == 0) {
        showHelp("There is nobody on foot to play it.");
    }
}

ClipLoader loader(start);

void stop() {
    loader.cancel();
    nowPlaying.stop();
    animated::stopPeople();
}

void choose(const CatalogEntry &entry) {
    chosen = Clip::of(entry);
    loader.load(chosen);
}

void reset() {
    loader.cancel();
    nowPlaying.stop();
    chosen = {};
    animated::forgetPeople();
}

constexpr const char *blendNames[] = {"Off", "Smooth", "Very smooth", nullptr};

constexpr Setting settings[] = {
    {"animation_on", animated::playOn, animated::target::names, animated::target::me},
    {"animation_radius", animated::radius, animated::radiusRange},
    {"animation_loop", loop, true},
    {"animation_blend", blend, blendNames, 1},
    {"favourite_clips", favouriteClips::numbers},
};

constexpr const OffsetId *playNeeds = needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>;

constexpr Item favouriteItem =
    Action("Add or remove the last clip as favourite", [] { favouriteClips::change(chosen); });

void openClips(const Page &page);

Page clipsPage = {.title = "Clips", .opened = openClips};

void openClips(const Page & /*page*/) {
    static Catalog clips;
    clips = {
        .groups = clipGroups,
        .choose = choose,
        .needs = playNeeds,
        .above = &favouriteItem,
    };
    clips.open(clipsPage);
}

void openFavourites(const Page &page);

Page favouritesPage = {.title = "Favourite clips", .opened = openFavourites};

void openFavourites(const Page & /*page*/) {
    static CatalogEntry entries[favouriteClips::most];
    static CatalogGroup group;
    static Catalog favourites;
    const int32_t size = favouriteClips::size();
    for (int32_t i = 0; i < size; i++) {
        const Clip clip = favouriteClips::at(i);
        entries[i] = {.name = nameOf(clip), .id = clip.id()};
    }
    group.entries = {entries, size};
    favourites = {.groups = {&group, 1}, .choose = choose, .needs = playNeeds};
    favourites.openGroup(favouritesPage, 0);
    if (size == 0) {
        showHelp("You have no favourite clips yet.");
    }
}

constexpr Item items[] = {
    Action("Stop animation", stop).needs(needs<natives::pedStopTasks>),
    Info("Playing now", [](TextWriter &out) { nowPlaying.write(out); }).needs(needs<menu::natives::animationProgress>),
    Choice("Play on", animated::playOn, animated::target::names),
    Number("Radius (m)", animated::radius, animated::radiusRange),
    Submenu("Clips", clipsPage),
    Submenu("Favourite clips", favouritesPage),
    favouriteItem,
    Submenu("Paired animations", pairedPage),
    Submenu("Things to do", thingsToDoPage),
    Action("Tennis swing", swingRacket).needs(tennisNeeds),
    Submenu("Face and walk", facePage),
    Section("How clips are played"),
    Toggle("Loop", loop),
    Choice("Blend", blend, blendNames),
};

} // namespace

const Feature animationsFeature = {
    .settings = settings,
    .init = reset,
    .frame =
        [] {
            loader.update();
            nowPlaying.update();
        },
};

const Page animationsPage = {.title = "Animations Menu", .items = items};
