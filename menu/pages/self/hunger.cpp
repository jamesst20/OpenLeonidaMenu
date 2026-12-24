#include "self/condition.hpp"

#include "self/self.hpp"

using namespace ol;

namespace {

/* The game has no such thing, so the menu keeps it: a meter that runs empty, and is filled by what goes missing from
 * the inventory. */
class Meter {
  public:
    static constexpr int32_t mostItems = 48;

    explicit constexpr Meter(const List<const CatalogEntry> &items) : items_(items) {}

    void fill() { level_ = 1.0F; }

    /* What the next player already carries is not eaten. */
    void forgetItems() {
        for (int32_t &amount : amounts_) {
            amount = unknown;
        }
    }

    void update(const Player &player, float emptySeconds) {
        const float left = level_ - (frameSeconds() / emptySeconds);
        level_ = left > 0.0F ? left : 0.0F;
        checkNext(player);
    }

    [[nodiscard]] bool isEmpty() const { return level_ <= 0.0F; }
    [[nodiscard]] int32_t percent() const { return static_cast<int32_t>((level_ * 100.0F) + 0.5F); }

  private:
    static constexpr int32_t unknown = -1;

    /* One in each frame is enough. */
    void checkNext(const Player &player) {
        constexpr float portion = 0.35F;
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
};

bool isOn;
int32_t minutes; /* from full to empty */
bool hurts;
bool isShown;

Meter food(foodItems);
Meter drink(drinkItems);
Player eater;

void fill() {
    food.fill();
    drink.fill();
}

/* This alone does not kill. */
void starve(const Player &player) {
    constexpr float secondsBetween = 5.0F;
    constexpr int32_t steps = 50;
    constexpr int32_t least = 10; /* percent */
    static float waited;
    waited += frameSeconds();
    if (waited < secondsBetween) {
        return;
    }
    waited = 0.0F;
    const int32_t most = player.maxHealth();
    const int32_t health = player.health();
    if (health > most * least / 100) {
        player.setHealth(health - (most / steps));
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

void frame() {
    constexpr float secondsInMinute = 60.0F;
    const Player player = Player::current();
    if (!isOn || !player || !player.isAlive()) {
        eater = {};
        return;
    }
    if (player != eater) {
        eater = player;
        food.forgetItems();
        drink.forgetItems();
    }
    const float seconds = static_cast<float>(minutes) * secondsInMinute;
    food.update(player, seconds);
    drink.update(player, seconds);
    if (hurts && (food.isEmpty() || drink.isEmpty())) {
        starve(player);
    }
    if (isShown) {
        show();
    }
}

constexpr IntRange minuteRange = {.min = 10, .max = 240, .step = 10, .initial = 60};

constexpr Setting settings[] = {
    {"hunger", isOn, false},
    {"hunger_minutes", minutes, minuteRange},
    {"hunger_hurts", hurts, true},
    {"hunger_shown", isShown, true},
};

constexpr Item items[] = {
    Toggle("Hunger and thirst", isOn).onChange(fill).needs(needs<Inventory::itemNeeds>),
    Number("Hungry after (minutes)", minutes, minuteRange),
    Toggle("Lose health when empty", hurts).needs(needs<Person::healthNeeds>),
    Toggle("Show it on the screen", isShown),
    Action("Eat and drink", fill),
};

} // namespace

const Feature hungerFeature = {.settings = settings, .init = fill, .frame = frame};

const Page hungerPage = {.title = "Hunger and thirst", .items = items};
