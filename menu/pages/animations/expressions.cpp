#include "animations/expressions.hpp"

#include "animations/clip.hpp"
#include "animations/faces.hpp"
#include "animations/people.hpp"
#include "common/fixed_list.hpp"
#include "who/who.hpp"

using namespace ol;

namespace {

/* What a script puts on a face is gone when that script ends, and only the same one can take it off again. */
using Which = ScriptScope::Which;

bool hasFace(const Person &person) {
    return person.isOut() && person.isAlive() && !person.isAnimal();
}

/* Those whose face stays as it is until it is normal again. */
class Wearers {
  public:
    void put(const Person &person, const CatalogEntry &face) {
        constexpr int32_t strongest = 6; /* over what the game wants to show, such as the mood */
        menu::natives::pedFace.call(person, static_cast<uint32_t>(face.id), strongest);
        forget(person);
        if (wearers_.isFull()) {
            takeOff(0);
        }
        wearers_.add({.person = person, .face = face.name, .isPlayer = person == Player::current()});
    }

    void takeOff(const Person &person) {
        const int32_t place = placeOf(person);
        if (place >= 0) {
            takeOff(place);
        }
    }

    void takeOffAll() {
        while (!wearers_.isEmpty()) {
            takeOff(wearers_.size() - 1);
        }
    }

    void forgetAll() { wearers_.clear(); }

    /* The dead get the face of the game, and so does whom the player was before. */
    void update() {
        for (int32_t i = wearers_.size() - 1; i >= 0; i--) {
            const Wearer &each = wearers_[i];
            if (!hasFace(each.person) || (each.isPlayer && each.person != Player::current())) {
                takeOff(i);
            }
        }
    }

    [[nodiscard]] bool isEmpty() const { return wearers_.isEmpty(); }

    /* nullptr for a normal one. */
    [[nodiscard]] const char *faceOf(const Person &person) const {
        const int32_t place = placeOf(person);
        return place < 0 ? nullptr : wearers_[place].face;
    }

  private:
    struct Wearer {
        Person person;
        const char *face = nullptr;
        bool isPlayer = false;
    };

    /* -1 for somebody with a normal face. */
    [[nodiscard]] int32_t placeOf(const Person &person) const {
        for (int32_t i = 0; i < wearers_.size(); i++) {
            if (wearers_[i].person == person) {
                return i;
            }
        }
        return -1;
    }

    void forget(const Person &person) {
        const int32_t place = placeOf(person);
        if (place >= 0) {
            wearers_.remove(place);
        }
    }

    void takeOff(int32_t place) {
        if (wearers_[place].person) {
            menu::natives::pedClearFace.call(wearers_[place].person);
        }
        wearers_.remove(place);
    }

    FixedList<Wearer, 2 * LockedChoice::most> wearers_;
};

Wearers wearers;

who::People ready() {
    who::People people;
    if (who::isPlayer()) {
        people.add(Player::current());
    } else {
        people = who::others();
    }
    for (int32_t i = people.size() - 1; i >= 0; i--) {
        if (!hasFace(people[i])) {
            people.remove(i);
        }
    }
    return people;
}

/* Plays a clip on the faces once. Its file has to be there for that long. */
class OnceOnly {
  public:
    constexpr OnceOnly() : loader_(whenLoaded) {}

    void play(const Clip &clip, const who::People &people);

    void update() {
        loader_.update();
        if (!files_.isEmpty() && frameNumber() - askedAt_ > longest) {
            release();
        }
    }

    void stop() {
        loader_.cancel();
        release();
    }

    /* The files went with what the game had loaded. */
    void forget() {
        loader_.cancel();
        files_.clear();
    }

    [[nodiscard]] bool isBusy() const { return loader_.isLoading() || !files_.isEmpty(); }

  private:
    static constexpr int32_t fileCount = 3;
    static constexpr uint32_t longest = 1200; /* frames, to load a clip and then to play it to its end */

    static void whenLoaded();

    void release() {
        for (const uint32_t file : files_) {
            menu::natives::animationFree.call(file);
        }
        files_.clear();
    }

    ClipLoader loader_;
    Clip clip_;
    who::People people_;
    FixedList<uint32_t, fileCount> files_;
    uint32_t askedAt_ = 0;
};

OnceOnly onceOnly;

void OnceOnly::play(const Clip &clip, const who::People &people) {
    clip_ = clip;
    people_ = people;
    askedAt_ = frameNumber();
    const bool isLoaded = (menu::natives::animationLoaded.call<uint32_t>(clip.file) & 1U) != 0;
    if (!isLoaded && !files_.has(clip.file)) { /* what the game loaded for itself stays */
        files_.add(clip.file);
    }
    loader_.load(clip);
}

void OnceOnly::whenLoaded() {
    for (const Person &person : onceOnly.people_) {
        if (hasFace(person)) {
            menu::natives::pedFaceClip.call(person, onceOnly.clip_.name, onceOnly.clip_.file);
        }
    }
}

LastUsed lastFaces;

void choose(const CatalogEntry &entry) {
    const ScriptScope script(Which::Main);
    const who::People people = ready();
    if (people.isEmpty() || !script) {
        showProblem(who::isNobody ? "Nobody is chosen." : "There is nobody whose face can change.");
        return;
    }
    lastFaces.add(entry);
    if (const Clip clip = Clip::of(entry); clip) {
        onceOnly.play(clip, people);
        return;
    }
    for (const Person &person : people) {
        wearers.put(person, entry);
    }
}

void makeNormal() {
    const ScriptScope script(Which::Main);
    if (!script) {
        return;
    }
    if (who::isPlayer()) {
        wearers.takeOff(Player::current());
    }
    for (const Person &person : who::others()) {
        wearers.takeOff(person);
    }
}

void writeFace(TextWriter &out) {
    const char *const face = wearers.faceOf(who::first());
    out.append(MenuText{face ? face : "Normal"});
}

inline constexpr auto stayNeeds = listOf<menu::natives::pedFace, menu::natives::pedClearFace>;
inline constexpr auto onceNeeds = listOf<menu::natives::pedFaceClip, menu::natives::animationLoad,
                                         menu::natives::animationLoaded, menu::natives::animationFree>;

void open(const Page & /*page*/) {
    static Catalog faces;
    static constexpr Item normal =
        Action("Normal face", makeNormal).needs(needs<stayNeeds>).about("Takes off the face that stays");
    static constexpr Item extra[] = {Info("Face now", writeFace).about("Of the first one of those you chose")};
    faces = {
        .groups = faceGroups,
        .choose = choose,
        .needs = needs<stayNeeds, onceNeeds>,
        .above = &normal,
        .extra = extra,
        .lastUsed = &lastFaces,
    };
    faces.open(expressionsPage);
}

constexpr Setting settings[] = {{"last_faces", lastFaces.numbers()}};

void frame() {
    if (wearers.isEmpty() && !onceOnly.isBusy()) {
        return;
    }
    const ScriptScope script(Which::Main);
    if (script) {
        wearers.update();
        onceOnly.update();
    }
}

bool stop() {
    const ScriptScope script(Which::Main);
    if (script) {
        wearers.takeOffAll();
        onceOnly.stop();
    }
    return true;
}

} // namespace

Page expressionsPage = {.title = "Expressions", .opened = open, .keepsRows = true};

const Feature expressionsFeature = {
    .settings = settings,
    .init =
        [] {
            wearers.forgetAll();
            onceOnly.forget();
        },
    .frame = frame,
    .stop = stop,
};
