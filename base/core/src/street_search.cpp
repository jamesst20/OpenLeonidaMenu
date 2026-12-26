#include "core/street_search.hpp"

#include "ol/angle.hpp"
#include "ol/motion.hpp"

namespace ol {

namespace {

constexpr float sky = 1000.0F;     /* above everything */
constexpr float stepLength = 4.0F; /* metres */
constexpr float wall = 3.0F;       /* a change in one step that is more than a slope */
constexpr float sameLevel = 2.5F;  /* stairs, kerbs and low walls */
constexpr float flat = 1.5F;       /* in one step, to stand on */
constexpr float dry = 0.6F;        /* the sea is at 0 */
constexpr float leastClearance = 8.0F;
constexpr float mostClearance = 32.0F;
constexpr int32_t looksPerFrame = 20;
constexpr int32_t streetShare = 5; /* one in five places is on the street or lower; fewer are pits */

} // namespace

void StreetSearch::start(const Vec3 &middle, float height) {
    middle_ = {.x = middle.x, .y = middle.y, .z = height};
    spot_ = middle_;
    line_ = 0;
    step_ = 0;
    known_ = 0;
    street_ = 0.0F;
}

Vec3 StreetSearch::placeOf(const Vec3 &middle, int32_t line, int32_t step) {
    const float angle = fullTurn * static_cast<float>(line) / static_cast<float>(lines);
    const float distance = stepLength * static_cast<float>(step + 1);
    return middle + Vec3{.x = sin(angle) * distance, .y = cos(angle) * distance};
}

StreetSearch::State StreetSearch::update() {
    for (int32_t i = 0; i < looksPerFrame && line_ < lines; i++) {
        look();
    }
    return line_ < lines ? State::Looking : finish();
}

void StreetSearch::look() {
    Sample &sample = samples_[line_][step_];
    Vec3 place = placeOf(middle_, line_, step_);
    place.z = sky;
    sample = {};
    sample.isKnown = surfaceBelow(place, sample.height);
    if (sample.isKnown) {
        const float before = step_ > 0 ? samples_[line_][step_ - 1].height : middle_.z;
        const float change = sample.height - before;
        sample.walls = step_ > 0 ? samples_[line_][step_ - 1].walls : 0.0F;
        sample.walls += __builtin_fabsf(change) > wall ? change : 0.0F;
        known_++;
        step_++;
    } else { /* the rest of the line is not loaded either */
        for (; step_ < steps; step_++) {
            samples_[line_][step_] = {};
        }
    }
    if (step_ >= steps) {
        step_ = 0;
        line_++;
    }
}

/* The lowest level that enough places are on. */
void StreetSearch::findStreet() {
    street_ = 0.0F;
    for (const auto &line : samples_) {
        for (const Sample &sample : line) {
            if (!sample.isKnown || sample.walls >= street_) {
                continue;
            }
            int32_t below = 0;
            for (const auto &otherLine : samples_) {
                for (const Sample &other : otherLine) {
                    below += other.isKnown && other.walls <= sample.walls ? 1 : 0;
                }
            }
            if (below * streetShare >= known_) {
                street_ = sample.walls;
            }
        }
    }
}

bool StreetSearch::isStreet(const Sample &sample) const {
    return sample.isKnown && sample.walls <= street_ + sameLevel && sample.height > dry;
}

/* The nearest step that is this far from the wall behind it and has more street after it, or `steps`. */
int32_t StreetSearch::firstOn(int32_t line, float clearance) const {
    const Sample *const samples = samples_[line];
    float clear = 0.0F;
    for (int32_t i = 0; i + 1 < steps; i++) {
        clear = isStreet(samples[i]) ? clear + stepLength : 0.0F;
        const bool isFlat = __builtin_fabsf(samples[i + 1].height - samples[i].height) < flat;
        if (clear > clearance && isFlat && isStreet(samples[i + 1])) {
            return i;
        }
    }
    return steps;
}

bool StreetSearch::choose(float clearance) {
    int32_t nearest = steps;
    for (int32_t line = 0; line < lines; line++) {
        const int32_t step = firstOn(line, clearance);
        if (step < nearest) {
            nearest = step;
            spot_ = placeOf(middle_, line, step);
            spot_.z = samples_[line][step].height;
        }
    }
    return nearest < steps;
}

StreetSearch::State StreetSearch::finish() {
    findStreet();
    if (known_ == 0) {
        return State::Nothing;
    }
    if (street_ + sameLevel >= 0.0F && middle_.z > dry) {
        return State::AtMiddle;
    }
    /* Further from a high building, to see it, or else anywhere next to it. */
    float clearance = drop() / 2.0F;
    clearance = clearance < leastClearance ? leastClearance : clearance > mostClearance ? mostClearance : clearance;
    return choose(clearance) || choose(0.0F) ? State::Beside : State::Nothing;
}

} // namespace ol
