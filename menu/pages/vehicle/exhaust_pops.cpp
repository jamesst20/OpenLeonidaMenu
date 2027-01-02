#include "vehicle/exhaust_pops.hpp"

#include "vehicle/dashboard.hpp"
#include "vehicle/engine_pops.hpp"
#include "vehicle/gearbox.hpp"
#include "vehicle/manual_gears.hpp"

#include "common/lowest_is.hpp"

using namespace ol;

namespace {

bool isOn;
int32_t fromRevs; /* percent of the most */
bool whenLetGo;
bool whenLower;

/* --- What it sounds like --------------------------------------------------------------------------- */

constexpr const char *speedNames[] = {"Slow", "Normal", "Fast", "Machine gun", nullptr};
enum Speed : int32_t { Slow, Normal, Fast, MachineGun };

constexpr const char *rhythmNames[] = {"Random", "Even", "Slowing down", nullptr};
enum Rhythm : int32_t { Random, Even, SlowingDown };

struct Sound {
    int32_t fewest;
    int32_t most;
    int32_t chance; /* percent */
    int32_t speed;
    int32_t rhythm;
    int32_t bangs; /* percent of the pops; with 0 the vehicle sounds as always */
};

Sound sound;
Sound own; /* what the player made, for when they come back from a preset */

constexpr const char *presetNames[] = {"My own", "Subtle", "Street", "Race", "Anti-lag", nullptr};
constexpr int32_t myOwn = 0;
int32_t preset;

/* Those after the first name. */
constexpr Sound presets[] = {
    {.fewest = 1, .most = 3, .chance = 60, .speed = Slow, .rhythm = Random, .bangs = 0},
    {.fewest = 2, .most = 6, .chance = 80, .speed = Normal, .rhythm = Random, .bangs = 30},
    {.fewest = 4, .most = 10, .chance = 100, .speed = Fast, .rhythm = SlowingDown, .bangs = 70},
    {.fewest = 8, .most = 15, .chance = 100, .speed = MachineGun, .rhythm = Even, .bangs = 100},
};
static_assert(count(presetNames) == count(presets) + 2, "one name for each preset");

bool happens(int32_t percent) {
    return randomBelow(100) < percent;
}

int32_t somePops() {
    return sound.fewest + randomBelow(sound.most - sound.fewest + 1);
}

/* Milliseconds from one pop to the next, for a part of the burst from 0 to 1. */
uint32_t gapAt(float part) {
    struct Gap {
        int32_t shortest;
        int32_t longest;
    };
    constexpr Gap gaps[] = {
        {.shortest = 130, .longest = 280},
        {.shortest = 50, .longest = 140},
        {.shortest = 25, .longest = 70},
        {.shortest = 0, .longest = 15},
    };
    constexpr float slower = 200.0F; /* at the end */
    const auto [shortest, longest] = gaps[sound.speed];
    const int32_t middle = (shortest + longest) / 2;
    switch (sound.rhythm) {
    case Even:
        return static_cast<uint32_t>(middle);
    case SlowingDown:
        return static_cast<uint32_t>(middle + static_cast<int32_t>(slower * part * part));
    default:
        return static_cast<uint32_t>(shortest + randomBelow(longest - shortest + 1));
    }
}

/* --- The pops ------------------------------------------------------------------------------------- */

class Pops {
  public:
    void start(int32_t pops) {
        if (pops > left_) {
            left_ = pops;
            all_ = pops;
            isNew_ = true;
        }
    }

    void stop() {
        left_ = 0;
        isBusy_ = false;
        free_.stop();
    }

    /* Call it every frame. The engine only pops when this asks for it. */
    void update(const Vehicle &vehicle) {
        constexpr uint32_t patience = 1000; /* milliseconds without a pop, and the engine will not do it */
        constexpr uint32_t rest = 1000;     /* until the last one has ended */
        const EnginePops engine = EnginePops::of(vehicle);
        if (!engine) {
            stop();
            return;
        }
        if (left_ == 0 && !isBusy_) {
            engine.quiet();
            return;
        }
        const uint32_t now = engine.clock();
        if (isNew_) {
            begin(engine, now);
        }
        if (engine.last() != last_) {
            last_ = engine.last();
            since_ = now;
            left_--;
            gap_ = gapAt(static_cast<float>(all_ - left_) / static_cast<float>(all_));
            isBang_ = happens(sound.bangs);
        }
        const uint32_t waited = now - since_;
        if (waited > (left_ > 0 ? patience : rest)) {
            stop();
        } else if (left_ > 0 && waited >= gap_) {
            free_.choose(isBang_); /* not sooner, as the pop before may still have to roll its dice */
            engine.again(padInput().isHeld(buttons::r2));
        } else {
            engine.quiet();
        }
    }

  private:
    void begin(const EnginePops &engine, uint32_t now) {
        isNew_ = false;
        isBusy_ = true;
        free_.start(engine, sound.bangs > 0);
        last_ = engine.last();
        since_ = now;
        gap_ = 0;
        isBang_ = happens(sound.bangs);
    }

    int32_t left_ = 0;
    int32_t all_ = 0; /* of this burst */
    bool isNew_ = false;
    bool isBusy_ = false; /* something is changed that has to be given back */
    bool isBang_ = false; /* the next one */
    uint32_t last_ = 0;
    uint32_t since_ = 0; /* the last pop, or the start */
    uint32_t gap_ = 0;
    FreePops free_;
};

/* --- The vehicle ---------------------------------------------------------------------------------- */

class Exhaust {
  public:
    /* Call every frame with the vehicle that the player drives, or without one. */
    void update(const Vehicle &vehicle) {
        const uintptr_t object = vehicle.object();
        if (object == 0 || object != object_) {
            stop();
            object_ = object;
        }
        if (object == 0 || !isForRoads(vehicle)) {
            return;
        }
        const Gearbox box = Gearbox::of(vehicle);
        isElectric_ = box ? box.isElectric : isElectric_; /* there is none for a moment while it changes gears */
        const Dashboard board = Dashboard::of(vehicle, 0.0F, 0.0F);
        mostRevs_ = isElectric_ ? 0.0F : board.most;
        canPop_ = !isElectric_ && (!board.hasRevs || board.revs > 0.0F);
        if (!canPop_) {
            pops_.stop(); /* without an engine that runs */
            return;
        }
        listen(box, board);
        pops_.update(vehicle);
    }

    /* Some pops at once, whatever the engine does. Returns false without one that runs. */
    bool tryOut() {
        if (canPop_) {
            pops_.start(clamp(somePops(), 1, sound.most > 0 ? sound.most : 1));
        }
        return canPop_;
    }

    /* Per minute, or 0 if they are not known. */
    [[nodiscard]] float mostRevs() const { return mostRevs_; }

    void stop() {
        pops_.stop();
        *this = {};
    }

  private:
    /* As a part of the most. An engine without them always has enough. */
    static float revsOf(const Dashboard &board) { return board.hasRevs ? board.revs / board.most : 1.0F; }

    void popFrom(float revs) {
        if (revs * 100.0F >= static_cast<float>(fromRevs) && happens(sound.chance)) {
            pops_.start(somePops());
        }
    }

    void listen(const Gearbox &box, const Dashboard &board) {
        const Input &pad = padInput();
        if (pad.isPressed(buttons::r2)) {
            pops_.stop();
        }
        if (whenLetGo && (pad.released & buttons::r2) != 0) {
            popFrom(revsOf(board));
        }
        if (whenLower && manualGears::wentDown() && box && box.data.gear > box.data.firstForwards) {
            /* The lower gear makes the engine faster, whether there is gas or not. */
            popFrom(revsOf(board) * box.between(box.data.gear - 1, box.data.gear));
        }
    }

    uintptr_t object_ = 0;
    bool isElectric_ = false;
    bool canPop_ = false;
    float mostRevs_ = 0.0F;
    Pops pops_;
};

Exhaust exhaust;

constexpr auto needed = listOf<enginePopsNeeds, manualGears::drivenNeeds>;

void frame() {
    exhaust.update(isOn && areKnown(needs<needed>) ? manualGears::drivenVehicle() : Vehicle());
}

/* --- The page ------------------------------------------------------------------------------------- */

constexpr IntRange revsRange = {.min = 0, .max = 95, .step = 5, .initial = 60};
constexpr IntRange fewestRange = {.min = 0, .max = 15, .step = 1, .initial = 2};
constexpr IntRange mostRange = {.min = 0, .max = 15, .step = 1, .initial = 6};
constexpr IntRange chanceRange = {.min = 10, .max = 100, .step = 10, .initial = 100};
constexpr IntRange bangsRange = {.min = 0, .max = 100, .step = 10, .initial = 0};

const Setting settings[] = {
    {"exhaust_pops", isOn, false},
    {"exhaust_pops_revs", fromRevs, revsRange},
    {"exhaust_pops_let_go", whenLetGo, true},
    {"exhaust_pops_lower_gear", whenLower, true},
    {"exhaust_pops_preset", preset, presetNames, myOwn},
    {"exhaust_pops_min", sound.fewest, fewestRange},
    {"exhaust_pops_max", sound.most, mostRange},
    {"exhaust_pops_chance", sound.chance, chanceRange},
    {"exhaust_pops_speed", sound.speed, speedNames, Normal},
    {"exhaust_pops_rhythm", sound.rhythm, rhythmNames, Random},
    {"exhaust_pops_bangs", sound.bangs, bangsRange},
    {"exhaust_pops_own_min", own.fewest, fewestRange},
    {"exhaust_pops_own_max", own.most, mostRange},
    {"exhaust_pops_own_chance", own.chance, chanceRange},
    {"exhaust_pops_own_speed", own.speed, speedNames, Normal},
    {"exhaust_pops_own_rhythm", own.rhythm, rhythmNames, Random},
    {"exhaust_pops_own_bangs", own.bangs, bangsRange},
};

void keepOwn() {
    preset = myOwn;
    own = sound;
}

/* The one that the player changes takes the other one along. */
void keepMost() {
    sound.most = sound.most < sound.fewest ? sound.fewest : sound.most;
    keepOwn();
}

void keepFewest() {
    sound.fewest = sound.fewest > sound.most ? sound.most : sound.fewest;
    keepOwn();
}

void usePreset() {
    sound = preset == myOwn ? own : presets[preset - 1];
}

/* The file can say anything. */
void checkSaved() {
    own.most = own.most < own.fewest ? own.fewest : own.most;
    if (preset == myOwn) {
        keepMost();
    } else {
        usePreset();
    }
}

/* With what it means for the vehicle that the player drives. */
void writeRevs(TextWriter &out) {
    constexpr int32_t round = 50;
    const auto most = static_cast<int32_t>(exhaust.mostRevs());
    if (fromRevs == 0) {
        out.append(MenuText{"Any"});
    } else if (most > 0) {
        out.write("{1}% ({2} rpm)", fromRevs, ((most * fromRevs / 100) + (round / 2)) / round * round);
    } else {
        out.append(fromRevs, "%");
    }
}

void tryOut() {
    if (!exhaust.tryOut()) {
        showProblem("Sit in a vehicle with a running engine first.");
    }
}

constexpr Events events = {.playEnded = [] { exhaust.stop(); }};

constexpr Item items[] = {
    Toggle("Pops and bangs", isOn)
        .foundBy("backfire exhaust flames anti-lag")
        .needs(needs<needed>)
        .about("The exhaust only pops when you choose it here; not for electric vehicles"),
    Action("Try it", tryOut)
        .partOf(isOn)
        .needs(needs<needed>)
        .about("Some pops at once, in the vehicle that you drive"),
    Section("When it pops"),
    Number("From revs", fromRevs, revsRange, "%")
        .shows(writeRevs)
        .partOf(isOn)
        .needs(needs<needed>)
        .foundBy("rpm threshold")
        .about("No pops below this; it is a part of the highest revs of your vehicle"),
    Toggle("When you let go of R2", whenLetGo).partOf(isOn).needs(needs<needed>).about("Also after a short tap"),
    Toggle("When you shift down", whenLower)
        .partOf(isOn)
        .needs(needs<needed, gearboxNeeds>)
        .about("Only with Manual gears, and if the lower gear makes the engine fast enough"),
    Section("What it sounds like"),
    Choice("Preset", preset, presetNames)
        .partOf(isOn)
        .onChange([] { usePreset(); })
        .needs(needs<needed>)
        .about("Sets all rows below. Change one of them, and it becomes My own"),
    Number("Minimum pops", sound.fewest, fewestRange)
        .partOf(isOn)
        .onChange([] { keepMost(); })
        .needs(needs<needed>)
        .about("A random number each time, from this to the maximum"),
    Number("Maximum pops", sound.most, mostRange)
        .partOf(isOn)
        .onChange([] { keepFewest(); })
        .needs(needs<needed>)
        .about("Set both to the same number for always exactly that many"),
    Number("Chance", sound.chance, chanceRange, "%")
        .partOf(isOn)
        .onChange([] { keepOwn(); })
        .needs(needs<needed>)
        .about("How often it pops at all"),
    Choice("Speed of the pops", sound.speed, speedNames)
        .partOf(isOn)
        .onChange([] { keepOwn(); })
        .needs(needs<needed>)
        .about("How soon the next one comes"),
    Choice("Rhythm", sound.rhythm, rhythmNames)
        .partOf(isOn)
        .onChange([] { keepOwn(); })
        .needs(needs<needed>)
        .about("Slowing down begins fast, and then takes longer from pop to pop"),
    Number("Loud bangs", sound.bangs, bangsRange, "%")
        .shows(lowestIs<"Standard">)
        .partOf(isOn)
        .onChange([] { keepOwn(); })
        .needs(needs<needed>)
        .foundBy("intensity crackle flames")
        .about("How many are loud, with a flame; the others crackle. Standard is the vehicle's own sound"),
};

} // namespace

const Page exhaustPopsPage = {.title = "Pops & bangs", .items = items};

const Feature exhaustPopsFeature = {
    .settings = settings,
    .init =
        [] {
            checkSaved();
            exhaust.stop();
        },
    .frame = frame,
    .events = &events,
    .stop =
        [] {
            isOn = false;
            exhaust.stop();
            return true;
        },
};
