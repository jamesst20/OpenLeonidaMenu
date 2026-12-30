#include "animations/animations.hpp"

#include "adult/adult.hpp"
#include "animations/behaviour.hpp"
#include "animations/clip.hpp"
#include "animations/clips.hpp"
#include "animations/favourites.hpp"
#include "animations/paired.hpp"
#include "animations/people.hpp"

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
        showProblem("There is nobody on foot to play it.");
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
    Action("Add or remove as favourite", [] { favouriteClips::change(chosen); }).about("The animation you played last");

void openClips(const Page &page);

Page clipsPage = {.title = "Dances & moves", .opened = openClips, .keepsRows = true};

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

Page favouritesPage = {.title = "My favourites", .opened = openFavourites};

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
        showProblem("You have no favourite animations yet.");
    }
}

constexpr Item animationItems[] = {
    Choice("Play on", animated::playOn, animated::target::names)
        .about("Who does the animations; only people on foot can"),
    Action("Stop animation", stop).needs(needs<natives::pedStopTasks>).about("Whoever does one moves normally again"),
    Info("Playing now", [](TextWriter &out) { nowPlaying.write(out); })
        .needs(needs<menu::natives::animationProgress>)
        .about("The animation you started, and how far it is"),
    Number("How far", animated::radius, animated::radiusRange, " m")
        .partOf([] { return animated::playOn == animated::target::everybody; })
        .about("For Everybody nearby: only people up to this far from you"),
    Submenu("Dances & moves", clipsPage).about("Animations of the game, by group"),
    Submenu("Things to do", thingsToDoPage).about("Smoke, sit, exercise or work, until you stop it"),
};

constexpr Item favouriteClipItems[] = {
    Submenu("My favourites", favouritesPage).about("Add one with Add or remove as favourite below"),
};

constexpr Item clipOptionItems[] = {
    Toggle("Repeat", loop).foundBy("loop").about("Plays the animation again and again until you stop it"),
    Choice("Smooth start", blend, blendNames).foundBy("blend").about("How softly one movement goes over into the next"),
    favouriteItem,
};

} // namespace

void stopClip() {
    stop();
}

void playClip(const CatalogEntry &entry) {
    choose(entry);
}

const Feature animationsFeature = {
    .settings = settings,
    .init = reset,
    .frame =
        [] {
            loader.update();
            nowPlaying.update();
        },
    .stop =
        [] {
            stop();
            return true;
        },
};

const Rows animationRows = animationItems;
const Rows favouriteClipRows = favouriteClipItems;
const Rows clipOptionRows = clipOptionItems;
