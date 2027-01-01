#include "vehicle/exhaust_pops.hpp"

#include "vehicle/dashboard.hpp"
#include "vehicle/engine_pops.hpp"
#include "vehicle/gearbox.hpp"
#include "vehicle/manual_gears.hpp"

using namespace ol;

namespace {

bool isOn;
int32_t fewest;
int32_t most;

constexpr const char *kindNames[] = {"Standard", "Full", nullptr};
constexpr int32_t full = 1;
int32_t kind;

/* --- How hard the engine works -------------------------------------------------------------------- */

/* From 0 to 1 for these revs in this gear. The game does not tell the torque, so this is a guess: there is more of it
 * with more revs, and the wheels get more of it in a low gear. */
float pullOf(float revs, int32_t gear) {
    constexpr float none = 0.25F; /* of the most revs; an idle engine has less */
    constexpr float full = 0.85F;
    constexpr float lessEachGear = 0.05F;
    constexpr float least = 0.75F;
    const float part = clamp((revs - none) / (full - none), 0.0F, 1.0F);
    return part * clamp(1.0F - (lessEachGear * static_cast<float>(gear - 1)), least, 1.0F);
}

/* It takes a while to build up with the accelerator held, and goes away faster without it. */
class Load {
  public:
    /* Call it for each step of pacedFrames(). */
    void update(float pull, bool isGas) {
        constexpr float up = 0.07F; /* of the way in a step: most of it in a second */
        constexpr float down = 0.2F;
        value_ += isGas ? (pull - value_) * up : -value_ * down;
    }

    [[nodiscard]] float value() const { return value_; }

  private:
    float value_ = 0.0F;
};

/* --- The pops ------------------------------------------------------------------------------------- */

/* Anything between the two numbers of the player by chance, with more of them for more load. None for a short tap. */
int32_t popsFor(float load) {
    constexpr float leastLoad = 0.15F;
    constexpr float weight = 0.6F; /* of the load; the rest is chance */
    if (load < leastLoad) {
        return 0;
    }
    const float part = (load * weight) + (randomBetween(0.0F, 1.0F) * (1.0F - weight));
    const int32_t more = most - fewest;
    return fewest + clamp(static_cast<int32_t>(part * static_cast<float>(more + 1)), 0, more);
}

class Pops {
  public:
    void start(float load) {
        const int32_t pops = popsFor(load);
        if (pops > left_) {
            left_ = pops;
            isNew_ = true;
        }
    }

    void stop() {
        left_ = 0;
        isBusy_ = false;
        free_.stop();
    }

    /* Call it every frame. */
    void update(const Vehicle &vehicle) {
        constexpr uint32_t patience = 1000; /* milliseconds without a pop, and the engine will not do it */
        constexpr uint32_t rest = 1000;     /* until the last one has ended */
        if (left_ == 0 && !isBusy_) {
            return;
        }
        const EnginePops engine = EnginePops::of(vehicle);
        if (!engine) {
            stop();
            return;
        }
        const uint32_t now = engine.clock();
        if (isNew_) {
            begin(engine, now);
        }
        if (engine.last() != last_) {
            last_ = engine.last();
            since_ = now;
            gap_ = gap();
            left_--;
        }
        const uint32_t waited = now - since_;
        if (waited > (left_ > 0 ? patience : rest)) {
            stop();
        } else if (left_ > 0 && waited >= gap_) {
            engine.again(padInput().isHeld(buttons::r2));
        }
    }

  private:
    void begin(const EnginePops &engine, uint32_t now) {
        constexpr uint32_t justNow = 50;
        isNew_ = false;
        isBusy_ = true;
        free_.start(engine, kind == full);
        last_ = engine.last();
        since_ = now;
        gap_ = 0;
        if (now - last_ < justNow) { /* the engine was faster, with the one that it makes by itself */
            left_--;
            gap_ = gap();
        }
    }

    /* Milliseconds, so that no two bursts sound the same. */
    static uint32_t gap() {
        constexpr int32_t shortest = 50;
        constexpr int32_t longest = 140;
        return static_cast<uint32_t>(shortest + randomBelow(longest - shortest + 1));
    }

    int32_t left_ = 0;
    bool isNew_ = false;
    bool isBusy_ = false; /* something is changed that has to be given back */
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
        if (isElectric_ || (board.hasRevs && board.revs <= 0.0F)) {
            pops_.stop(); /* without an engine that runs */
            load_ = {};
            return;
        }
        listen(box, board);
        if (pacedFrames() != step_) {
            step_ = pacedFrames();
            load_.update(pullOf(revsOf(board), board.gear), padInput().isHeld(buttons::r2));
        }
        pops_.update(vehicle);
    }

    void stop() {
        pops_.stop();
        *this = {};
    }

  private:
    static float revsOf(const Dashboard &board) {
        constexpr float unknown = 0.7F;
        return board.hasRevs ? board.revs / board.most : unknown;
    }

    void listen(const Gearbox &box, const Dashboard &board) {
        const Input &pad = padInput();
        if (pad.isPressed(buttons::r2)) {
            pops_.stop();
        }
        if ((pad.released & buttons::r2) != 0) {
            pops_.start(load_.value());
        }
        if (manualGears::wentDown() && box && box.data.gear > box.data.firstForwards) {
            /* The lower gear makes the engine faster, whether there is gas or not. */
            const int32_t lower = box.data.gear - 1;
            const float revs = revsOf(board) * box.between(lower, box.data.gear);
            pops_.start(pullOf(revs, lower - box.data.firstForwards + 1));
        }
    }

    uintptr_t object_ = 0;
    uint32_t step_ = 0;
    bool isElectric_ = false;
    Load load_;
    Pops pops_;
};

Exhaust exhaust;

constexpr auto needed = listOf<enginePopsNeeds, manualGears::drivenNeeds>;

void frame() {
    exhaust.update(isOn && areKnown(needs<needed>) ? manualGears::drivenVehicle() : Vehicle());
}

/* --- The page ------------------------------------------------------------------------------------- */

constexpr IntRange fewestRange = {.min = 0, .max = 15, .step = 1, .initial = 2};
constexpr IntRange mostRange = {.min = 0, .max = 15, .step = 1, .initial = 6};

const Setting settings[] = {
    {"exhaust_pops", isOn, false},
    {"exhaust_pops_min", fewest, fewestRange},
    {"exhaust_pops_max", most, mostRange},
    {"exhaust_pops_kind", kind, kindNames, 0},
};

/* The one that the player changes takes the other one along. */
void keepMost() {
    most = most < fewest ? fewest : most;
}

void keepFewest() {
    fewest = fewest > most ? most : fewest;
}

constexpr Events events = {.playEnded = [] { exhaust.stop(); }};

constexpr Item items[] = {
    Toggle("Pops and bangs", isOn)
        .foundBy("backfire exhaust flames anti-lag")
        .needs(needs<needed>)
        .about("When you let go of R2, or change to a lower gear by hand; not for electric vehicles"),
    Number("Minimum pops", fewest, fewestRange)
        .partOf(isOn)
        .onChange([] { keepMost(); })
        .needs(needs<needed>)
        .about("How many there are at least, unless you only tapped R2"),
    Number("Maximum pops", most, mostRange)
        .partOf(isOn)
        .onChange([] { keepFewest(); })
        .needs(needs<needed>)
        .about("Long and hard acceleration gets you closer to this"),
    Choice("Intensity", kind, kindNames)
        .partOf(isOn)
        .needs(needs<needed>)
        .foundBy("loud bangs crackle flames")
        .about("Standard sounds as the vehicle always does; Full has only loud bangs, with flames"),
};

} // namespace

const Page exhaustPopsPage = {.title = "Pops & bangs", .items = items};

const Feature exhaustPopsFeature = {
    .settings = settings,
    .init =
        [] {
            keepMost(); /* the file can say anything */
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
