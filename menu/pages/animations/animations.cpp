#include "animations/animations.hpp"

#include "adult/adult.hpp"
#include "animations/behaviour.hpp"
#include "animations/clip.hpp"
#include "animations/clips.hpp"
#include "animations/favourites.hpp"
#include "animations/paired.hpp"
#include "animations/people.hpp"
#include "bodyguard/bodyguard.hpp"
#include "common/entity_name.hpp"
#include "common/fixed_list.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

constexpr float blendSeconds[] = {0.25F, 0.5F, 1.0F};

bool loop;
int32_t blend;
Clip chosen;

/* What the menu shows about the first one of those whom the page is about. */
class NowPlaying {
  public:
    void stop() { progress_ = -1.0F; }

    /* Call it in every frame. */
    void update() {
        const Person person = who::first();
        const animated::Doing doing = animated::doingOf(person);
        if (person != person_ || doing != doing_) {
            person_ = person;
            doing_ = doing;
            stop();
        }
        const Clip &clip = doing.clip;
        const bool canAsk = clip && person && areKnown(needs<menu::natives::animationProgress>);
        const float progress = canAsk ? clip.progress(person) : 0.0F;
        if (progress > 0) {
            seenAt_ = frameNumber();
            progress_ = progress;
        } else if (frameNumber() - seenAt_ > patience) {
            stop();
        }
    }

    void write(TextWriter &out) const {
        if (doing_.thing) {
            out.append(MenuText{doing_.thing});
        } else if (progress_ >= 0) {
            out.append(MenuText{nameOf(doing_.clip)}, ", ", static_cast<int32_t>(progress_ * 100.0F), " %");
        } else {
            out.write("Nothing");
        }
    }

  private:
    static constexpr uint32_t patience = 10; /* frames, as it is at 0 between two rounds */

    Person person_;
    animated::Doing doing_;
    float progress_ = -1.0F;
    uint32_t seenAt_ = 0;
};

NowPlaying nowPlaying;

/* Lets the player pick one move for themselves and another for somebody else, then runs both together. */
class PartnerSync {
  public:
    enum Target : int32_t { Off = 0, Partner = 1, Nearest = 2, Bodyguard = 3 };

    static constexpr const char *targetNames[] = {"Off", "Partner", "Nearest person", "Bodyguard", nullptr};

    [[nodiscard]] constexpr int32_t &target() { return target_; }
    [[nodiscard]] bool isEnabled() const { return target_ != Off; }
    [[nodiscard]] bool isLoading() const { return isLoading_; }

    /* First call remembers the player's move and returns false; second call prepares both clips and returns true. */
    bool pick(const Clip &clip) {
        if (!hasOwn_) {
            ownClip_ = clip;
            hasOwn_ = true;
            isLoading_ = false;
            showHelp("Your move is picked. Now choose one for the other person.");
            return false;
        }
        otherClip_ = clip;
        hasOwn_ = false;
        isLoading_ = true;
        return true;
    }

    [[nodiscard]] Clip ownClip() const { return ownClip_; }
    [[nodiscard]] Clip otherClip() const { return otherClip_; }

    void play() {
        isLoading_ = false;
        const Person player = Player::current();
        const Person other = findOther(player);
        if (!animated::mayPlay(player) || !other) {
            explainMissing();
            return;
        }
        const Vec3 origin = player.position();
        const Vec3 forward = player.forward();
        const float yaw = headingOf(forward.x, forward.y);
        animated::addPlaying(player, {.clip = ownClip_});
        animated::addPlaying(other, {.clip = otherClip_});
        active_.clear();
        active_.add(player);
        active_.add(other);
        ownClip_.playSynced(player, origin, yaw, blendSeconds[blend], loop);
        otherClip_.playSynced(other, origin, yaw, blendSeconds[blend], loop);
    }

    void cancelPending() {
        hasOwn_ = false;
        isLoading_ = false;
    }

    void stop() {
        cancelPending();
        if (!active_.isEmpty()) {
            animated::stopThese({active_.begin(), active_.size()});
            active_.clear();
        }
    }

    void forget() {
        cancelPending();
        ownClip_ = {};
        otherClip_ = {};
        active_.clear();
    }

  private:
    static constexpr float reach = 15.0F; /* metres */

    [[nodiscard]] Person findOther(const Person &player) const {
        if (target_ == Partner) {
            const auto other =
                menu::natives::partnerPed.isKnown() ? menu::natives::partnerPed.call<Person>() : Person();
            return other && other != player && animated::mayPlay(other) && other.distanceTo(player) <= reach ? other
                                                                                                             : Person();
        }
        if (target_ == Bodyguard) {
            static Person closest;
            static float best;
            closest = {};
            best = reach;
            eachGuard([](const Person &guard) {
                const Person self = Player::current();
                const float distance = guard.distanceTo(self);
                if (guard != self && animated::mayPlay(guard) && distance <= best) {
                    closest = guard;
                    best = distance;
                }
            });
            return closest;
        }
        return target_ == Nearest ? animated::nearestPersonOnFoot() : Person();
    }

    void explainMissing() const {
        if (target_ == Partner) {
            showProblem("Your partner must be on foot nearby.");
        } else if (target_ == Bodyguard) {
            showProblem("No bodyguard is on foot nearby.");
        } else {
            showProblem("Nobody else is on foot nearby.");
        }
    }

    int32_t target_ = Off;
    bool hasOwn_ = false;
    bool isLoading_ = false;
    Clip ownClip_;
    Clip otherClip_;
    FixedList<Person, 2> active_;
};

PartnerSync partnerSync;

void start() {
    if (partnerSync.isLoading()) {
        partnerSync.play();
        return;
    }
    const List<const Person> people = animated::readyPeople({.clip = chosen});
    for (const Person &person : people) {
        chosen.play(person, blendSeconds[blend], loop);
    }
    if (people.size() == 0) {
        animated::explainNobody();
    }
}

ClipLoader loader(start);

void stop() {
    loader.cancel();
    nowPlaying.stop();
    animated::stopPeople();
    partnerSync.stop();
}

void choose(const CatalogEntry &entry) {
    const Clip clip = Clip::of(entry);
    if (partnerSync.isEnabled()) {
        if (!partnerSync.pick(clip)) {
            loader.cancel();
            return;
        }
        chosen = partnerSync.ownClip();
        loader.loadPair(partnerSync.ownClip(), partnerSync.otherClip());
        return;
    }
    partnerSync.cancelPending();
    chosen = clip;
    animated::choosePeople();
    loader.load(chosen);
}

void reset() {
    loader.cancel();
    partnerSync.forget();
    nowPlaying.stop();
    chosen = {};
    animated::forgetEverybody();
}

/* --- Playing now list ------------------------------------------------------------------------ */

struct PlayingRow {
    Person person;
    LabelRoom<96> label;
};

constexpr int32_t mostPlayingShown = 32;

PlayingRow playingRows[mostPlayingShown];
Item playingItems[mostPlayingShown + 2];

void populatePlayingNow();

void stopAllPlaying() {
    loader.cancel();
    partnerSync.forget();
    nowPlaying.stop();
    animated::stopEverybody();
    populatePlayingNow();
}

void stopPlayingRow(const Item &item) {
    const auto &row = item.context<PlayingRow>();
    animated::stopOne(row.person);
    nowPlaying.stop();
    populatePlayingNow();
}

void openPlayingNow(const Page &page);

Page playingNowPage = {.title = "Playing now", .opened = openPlayingNow};

void populatePlayingNow() {
    int32_t used = 0;
    playingItems[used++] = Action("Stop all", stopAllPlaying)
                               .needs(needs<natives::pedStopTasks>)
                               .about("Ends every animation that the menu started");
    const int32_t total = animated::activeCount();
    for (int32_t i = 0; i < total && i < mostPlayingShown; i++) {
        const animated::Active active = animated::activeAt(i);
        PlayingRow &row = playingRows[i];
        row.person = active.person;
        const RowText label = row.label.write([&](TextWriter &out) {
            writeEntityName(out, active.person);
            out.append(": ");
            if (active.doing.thing) {
                out.append(MenuText{active.doing.thing});
            } else if (active.doing.clip) {
                out.append(MenuText{nameOf(active.doing.clip)});
            } else {
                out.append(MenuText{"Animation"});
            }
        });
        playingItems[used++] = Action(label, stopPlayingRow)
                                   .with(&row)
                                   .needs(needs<natives::pedStopTasks>)
                                   .about("Ends the animation of this person");
    }
    if (total == 0) {
        playingItems[used++] = Info("Nobody is animating now", nullptr);
    }
    playingNowPage.items = {playingItems, used};
}

void openPlayingNow(const Page & /*page*/) {
    populatePlayingNow();
}

/* --- Settings and pages ---------------------------------------------------------------------- */

constexpr const char *blendNames[] = {"Off", "Smooth", "Very smooth", nullptr};

constexpr Setting settings[] = {
    {"animation_loop", loop, true},
    {"animation_blend", blend, blendNames, 1},
    {"animation_sync_partner", partnerSync.target(), PartnerSync::targetNames, PartnerSync::Off},
    {"favourite_clips", favouriteClips::numbers},
};

constexpr const OffsetId *playNeeds = needs<clipNeeds, natives::pedStopTasks, nearbyNeeds>;

void openClips(const Page &page);

Page clipsPage = {.title = "Dances & moves", .opened = openClips, .keepsRows = true};

void openClips(const Page & /*page*/) {
    static Catalog clips;
    clips = {
        .groups = clipGroups,
        .choose = choose,
        .needs = playNeeds,
        .above = &favouriteClipItem,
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
    who::forEverybody(Action("Stop animation", stop)
                          .needs(needs<natives::pedStopTasks>)
                          .about("Those chosen above move normally again")),
    Submenu("Playing now", playingNowPage)
        .shows([](TextWriter &out) { nowPlaying.write(out); })
        .about("Shows who is animating, and lets you stop one person or everyone"),
    who::forEverybody(Submenu("Dances & moves", clipsPage).about("Animations of the game, by group")),
    who::forEverybody(Submenu("Things to do", thingsToDoPage).about("Smoke, sit, exercise or work, until you stop it")),
};

constexpr Item favouriteClipItems[] = {
    who::forEverybody(Submenu("My favourites", favouritesPage).about("Add one with Add or remove as favourite below")),
};

constexpr Item clipOptionItems[] = {
    Toggle("Repeat", loop).foundBy("loop").about("Plays the animation again and again until you stop it"),
    Choice("Smooth start", blend, blendNames).foundBy("blend").about("How softly one movement goes over into the next"),
    Choice("Sync with somebody", partnerSync.target(), PartnerSync::targetNames)
        .foundBy("partner")
        .onChange([] { partnerSync.cancelPending(); })
        .about("Choose one animation for yourself, then a second one for somebody else, and start both at once"),
    Action("Add or remove as favourite", [] { favouriteClips::change(chosen); }).about("The animation you played last"),
};

} // namespace

const Item favouriteClipItem =
    Action("Add or remove as favourite", [] { favouriteClips::change(chosen); }).about("The animation you played last");

const Item syncPartnerItem =
    Choice("Sync with somebody", partnerSync.target(), PartnerSync::targetNames)
        .foundBy("partner")
        .onChange([] { partnerSync.cancelPending(); })
        .about("Choose one animation for yourself, then a second one for somebody else, and start both at once");

void stopClip() {
    stop();
}

void playClip(const CatalogEntry &entry) {
    choose(entry);
}

void playClipOn(const Clip &clip, List<const Person> people) {
    partnerSync.cancelPending();
    chosen = clip;
    animated::chooseThese(people);
    loader.load(chosen);
}

const Feature animationsFeature = {
    .settings = settings,
    .init = reset,
    .frame =
        [] {
            loader.update();
            animated::update();
            nowPlaying.update();
        },
    .stop =
        [] {
            loader.cancel();
            partnerSync.forget();
            nowPlaying.stop();
            animated::stopEverybody();
            return true;
        },
};

const Rows animationRows = animationItems;
const Rows favouriteClipRows = favouriteClipItems;
const Rows clipOptionRows = clipOptionItems;
