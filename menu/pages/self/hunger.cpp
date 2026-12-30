#include "self/condition.hpp"
#include "stats/fitness.hpp"

using namespace ol;

/* The game knows when Jason and Lucia last ate and slept. Hunger slows down how health comes back, and tiredness does
 * the same to stamina. */

namespace {

constexpr int32_t full = 100;

int32_t food = full; /* percent, of the one who is played */
int32_t rest = full;
bool neverHungry;
bool neverTired;
bool isShown;

uint32_t colorOf(int32_t percent) {
    constexpr uint32_t good = 0xE6E6E6;
    constexpr uint32_t low = 0xFFC83C;
    constexpr uint32_t empty = 0xFF4B4B;
    if (percent >= 30) {
        return good;
    }
    return percent >= 10 ? low : empty;
}

void show() {
    /* To the right of the minimap, above the frame rate and the temperatures. */
    constexpr TextBox box = {.x = 688.0F, .y = 1545.0F, .width = 700.0F, .height = 60.0F};
    constexpr uint32_t gray = 0xD2D2D2;
    constexpr int32_t small = 26;
    constexpr int32_t large = 36;
    char foodText[8];
    char restText[8];
    TextWriter(foodText).append(food).append("%");
    TextWriter(restText).append(rest).append("%");
    const TextSpan spans[] = {
        {.text = shownText("Food  "), .size = small, .color = gray},
        {.text = foodText, .size = large, .color = colorOf(food)},
        {.text = shownText("    Rest  "), .size = small, .color = gray},
        {.text = restText, .size = large, .color = colorOf(rest)},
    };
    showOverlayText(box, spans);
}

void keepFull() {
    constexpr uint32_t framesBetween = 30;
    if (frameNumber() % framesBetween != 0) {
        return;
    }
    for (const Character who : allCharacters) {
        const Fitness fitness = Fitness::of(who);
        if (neverHungry) {
            fitness.setFood(full);
        }
        if (neverTired) {
            fitness.setRest(full);
        }
    }
}

void frame() {
    if (!isMenuOpen() && !neverHungry && !neverTired && !isShown) {
        return;
    }
    Fitness::search();
    keepFull();
    const Fitness fitness = Fitness::ofPlayed();
    if (!fitness) {
        return;
    }
    food = fitness.food();
    rest = fitness.rest();
    if (isShown) {
        show();
    }
}

constexpr IntRange levelRange = {.min = 0, .max = full, .step = 5, .initial = full};

constexpr Setting settings[] = {
    {"never_hungry", neverHungry, false},
    {"never_tired", neverTired, false},
    {"hunger_on_screen", isShown, false},
};

constexpr const OffsetId *known = needs<menu::addresses::fitnessMemory>;

constexpr Item items[] = {
    Number("Food", food, levelRange, "%")
        .onChange([] { Fitness::ofPlayed().setFood(food); })
        .needs(known)
        .about("At 0 the game makes you hungry: health comes back slower. A meal fills it"),
    Number("Rest", rest, levelRange, "%")
        .onChange([] { Fitness::ofPlayed().setRest(rest); })
        .needs(known)
        .about("At 0 the game makes you tired: stamina comes back slower. Sleep fills it"),
    Toggle("Never hungry", neverHungry).needs(known).about("Keeps the food of Jason and Lucia at 100%"),
    Toggle("Never tired", neverTired).needs(known).about("Keeps the rest of Jason and Lucia at 100%"),
    Toggle("Show it on the screen", isShown).needs(known).about("Shows food and rest beside the minimap"),
};

} // namespace

const Feature hungerFeature = {.settings = settings, .init = Fitness::forget, .frame = frame};

const Page hungerPage = {.title = "Hunger and tiredness", .items = items};
