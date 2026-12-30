#include "self/condition.hpp"

#include "self/self.hpp"

using namespace ol;

namespace {

/* The game has no such thing, so the menu keeps it: a meter that runs empty, and is filled by what goes missing from
 * the inventory. */
class Meter {
  public:
    static constexpr int32_t mostItems = 48;
    static constexpr int32_t full = 100;

    explicit constexpr Meter(const List<const CatalogEntry> &items) : items_(items) {}

    /* Shown on the page, where the player changes it too. */
    [[nodiscard]] constexpr int32_t &shownPercent() { return shownPercent_; }

    void fill() {
        shownPercent_ = full;
        usePercent();
    }

    void usePercent() { level_ = static_cast<float>(shownPercent_) / static_cast<float>(full); }

    /* What the next player already carries is not eaten. */
    void forgetItems() {
        for (int32_t &amount : amounts_) {
            amount = unknown;
        }
    }

    /* `portion` is how much one item fills. */
    void update(const Player &player, float emptySeconds, float portion) {
        const float left = level_ - (frameSeconds() / emptySeconds);
        level_ = left > 0.0F ? left : 0.0F;
        checkNext(player, portion);
        shownPercent_ = percent();
    }

    /* Tells once when it falls below a level. */
    bool isLowNow(int32_t level) {
        const bool wasLow = isLow_;
        isLow_ = percent() < level;
        return isLow_ && !wasLow;
    }

    [[nodiscard]] bool isEmpty() const { return level_ <= 0.0F; }
    [[nodiscard]] int32_t percent() const { return static_cast<int32_t>((level_ * 100.0F) + 0.5F); }

  private:
    static constexpr int32_t unknown = -1;

    /* One in each frame is enough. */
    void checkNext(const Player &player, float portion) {
        next_ = next_ + 1 < items_.size() && next_ + 1 < mostItems ? next_ + 1 : 0;
        int32_t &before = amounts_[next_];
        const int32_t now = player.inventory().amountOf(static_cast<ItemId>(items_[next_].id));
        if (before != unknown && now < before) {
            const float filled = level_ + (portion * static_cast<float>(before - now));
            level_ = filled < 1.0F ? filled : 1.0F;
        }
        before = now;
    }

    const List<const CatalogEntry> &items_;
    int32_t amounts_[mostItems] = {};
    int32_t next_ = 0;
    float level_ = 1.0F;
    int32_t shownPercent_ = full;
    bool isLow_ = false;
};

int32_t foodMinutes; /* from full to empty */
int32_t drinkMinutes;
int32_t foodPortion; /* percent */
int32_t drinkPortion;
bool hurts;
int32_t harm;      /* percent of the health, each time */
int32_t warnBelow; /* percent, 0 for never */
bool isShown;

Meter food(foodItems);
Meter drink(drinkItems);
Player eater;

void fill() {
    food.fill();
    drink.fill();
}

/* The meters stand still while nothing makes use of them. */
bool isUsed() {
    return isShown || hurts || warnBelow > 0;
}

/* This alone does not kill. */
void starve(const Player &player) {
    constexpr float secondsBetween = 5.0F;
    constexpr int32_t leastPercent = 10;
    static float waited;
    waited += frameSeconds();
    if (waited < secondsBetween) {
        return;
    }
    waited = 0.0F;
    const int32_t most = player.maxHealth();
    const int32_t least = most * leastPercent / 100;
    const int32_t health = player.health();
    if (health > least) {
        const int32_t left = health - (most * harm / 100);
        player.setHealth(left > least ? left : least);
    }
}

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
    char drinkText[8];
    TextWriter(foodText).append(food.percent()).append("%");
    TextWriter(drinkText).append(drink.percent()).append("%");
    const TextSpan spans[] = {
        {.text = "Food  ", .size = small, .color = gray},
        {.text = foodText, .size = large, .color = colorOf(food.percent())},
        {.text = "    Water  ", .size = small, .color = gray},
        {.text = drinkText, .size = large, .color = colorOf(drink.percent())},
    };
    showOverlayText(box, spans);
}

void warn() {
    const bool isHungry = food.isLowNow(warnBelow);
    const bool isThirsty = drink.isLowNow(warnBelow);
    if (isHungry && isThirsty) {
        showHelp("You are hungry and thirsty.");
    } else if (isHungry) {
        showHelp("You are hungry.");
    } else if (isThirsty) {
        showHelp("You are thirsty.");
    }
}

void update(Meter &meter, const Player &player, int32_t minutes, int32_t portion) {
    constexpr float secondsInMinute = 60.0F;
    meter.update(player, static_cast<float>(minutes) * secondsInMinute, static_cast<float>(portion) / 100.0F);
}

void frame() {
    const Player player = Player::current();
    if (!isUsed() || !player || !player.isAlive()) {
        eater = {};
        return;
    }
    if (player != eater) {
        eater = player;
        food.forgetItems();
        drink.forgetItems();
    }
    update(food, player, foodMinutes, foodPortion);
    update(drink, player, drinkMinutes, drinkPortion);
    warn();
    if (hurts && (food.isEmpty() || drink.isEmpty())) {
        starve(player);
    }
    if (isShown) {
        show();
    }
}

constexpr IntRange minuteRange = {.min = 10, .max = 240, .step = 10, .initial = 60};
constexpr IntRange portionRange = {.min = 5, .max = 100, .step = 5, .initial = 35};
constexpr IntRange harmRange = {.min = 1, .max = 20, .step = 1, .initial = 2};
constexpr IntRange warnRange = {.min = 0, .max = 50, .step = 5, .initial = 0};
constexpr IntRange levelRange = {.min = 0, .max = Meter::full, .step = 5, .initial = Meter::full};

constexpr Setting settings[] = {
    {"hunger_minutes", foodMinutes, minuteRange},
    {"thirst_minutes", drinkMinutes, minuteRange},
    {"hunger_food_portion", foodPortion, portionRange},
    {"hunger_drink_portion", drinkPortion, portionRange},
    {"hunger_takes_health", hurts, false},
    {"hunger_harm", harm, harmRange},
    {"hunger_warning", warnBelow, warnRange},
    {"hunger_on_screen", isShown, false},
};

constexpr Item items[] = {
    Number("Food", food.shownPercent(), levelRange, "%")
        .onChange([] { food.usePercent(); })
        .about("Runs down once one of the options below is on; what you eat fills it again"),
    Number("Water", drink.shownPercent(), levelRange, "%")
        .onChange([] { drink.usePercent(); })
        .about("Runs down once one of the options below is on; what you drink fills it again"),
    Section("What it does"),
    Toggle("Lose health when empty", hurts)
        .needs(needs<Inventory::itemNeeds, Person::healthNeeds>)
        .about("An empty meter takes health every 5 seconds, but never kills you"),
    Number("Health lost every 5 seconds", harm, harmRange, "%").partOf(hurts).needs(needs<Person::healthNeeds>),
    Number("Warn me below", warnBelow, warnRange, "%")
        .needs(needs<Inventory::itemNeeds>)
        .about("A message tells you when a meter falls below this; 0 for never"),
    Toggle("Show it on the screen", isShown)
        .needs(needs<Inventory::itemNeeds>)
        .about("Shows both meters beside the minimap"),
    Section("How fast"),
    Number("Hungry after (minutes)", foodMinutes, minuteRange).about("How long a full food meter lasts"),
    Number("Thirsty after (minutes)", drinkMinutes, minuteRange).about("How long a full water meter lasts"),
    Number("Food fills", foodPortion, portionRange, "%").about("How much of the food meter one item fills"),
    Number("Drink fills", drinkPortion, portionRange, "%").about("How much of the water meter one item fills"),
};

} // namespace

const Feature hungerFeature = {.settings = settings, .init = fill, .frame = frame};

const Page hungerPage = {.title = "Hunger and thirst", .items = items};
