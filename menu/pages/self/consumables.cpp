#include "self/self.hpp"

#include "self/laid_items.hpp"

using namespace ol;

namespace {

/* The names here are the same in every language. */

/* The game's own name of an item is also the key of its text. */
constexpr CatalogEntry item(const char *english, const char *name) {
    return {.name = english, .id = textKeyOf(name)};
}

constexpr CatalogEntry food[] = {
    item("Hors d'Oeuvres", "consumable_food_appetizer_001"),
    item("Bam's Buns", "consumable_food_cake_001"),
    item("Granola Bar", "consumable_food_candy_001"),
    item("Candybox Milk Chocolate", "consumable_food_candy_bar_001"),
    item("Meteorite Bar", "consumable_food_candy_bar_002"),
    item("Angel-Os", "consumable_food_cereal_box_001"),
    item("Muesli", "consumable_food_cereal_box_003"),
    item("Bocadillos Chips", "consumable_food_chips_bocadillos_001"),
    item("Flaming O's Chili Chips", "consumable_food_chips_flamingos_001"),
    item("Maize Balls", "consumable_food_chips_maizeballs_001"),
    item("Phat Chips", "consumable_food_chips_phatchips_001"),
    item("Quads Chips", "consumable_food_chips_quads_001"),
    item("Belial Hot Sauce", "consumable_food_condiment_001"),
    item("Glazed Donut", "consumable_food_donut_001"),
    item("Empanada", "consumable_food_empanada_001"),
    item("Fuel Tank Protein Bar", "consumable_food_energy_bar_001"),
    item("Throb Protein Bar", "consumable_food_energy_bar_002"),
    item("Apple", "consumable_food_fruit_apple_001"),
    item("Hot Dog", "consumable_food_hotdog_001"),
    item("Mac and Cheese", "consumable_food_mac_and_cheese_001"),
    item("Cheese Pasta", "consumable_food_ready_meal_001"),
    item("Sandwich", "consumable_food_sandwich_001"),
};

constexpr CatalogEntry drinks[] = {
    item("Barracho Beer", "consumable_drink_beer_bottle_barracho_001"),
    item("Dreich Pilsner", "consumable_drink_beer_bottle_dreich_001"),
    item("Lavazas Beer", "consumable_drink_beer_bottle_lavazas_001"),
    item("Logger Beer", "consumable_drink_beer_bottle_logger_001"),
    item("Patriot Beer", "consumable_drink_beer_bottle_patriot_001"),
    item("Pindayho Beer", "consumable_drink_beer_bottle_pindayho_001"),
    item("Pisswasser Pilsner", "consumable_drink_beer_bottle_pisswasser_001"),
    item("Stronzo Beer", "consumable_drink_beer_bottle_stronzo_001"),
    item("Pisswasser Can", "consumable_drink_beer_can_pisswasser_001"),
    item("Pisswasser 6-Pack", "consumable_drink_beer_pack_001"),
    item("Patriot 6-Pack", "consumable_drink_beer_pack_002"),
    item("Logger 6-Pack", "consumable_drink_beer_pack_003"),
    item("Barracho 6-Pack", "consumable_drink_beer_pack_004"),
    item("Lavazas 6-Pack", "consumable_drink_beer_pack_005"),
    item("Pindayho 6-Pack", "consumable_drink_beer_pack_006"),
    item("Protein Shake", "consumable_drink_bottle_protein_shake_001"),
    item("Champagne", "consumable_drink_champagne_bottle_low_001"),
    item("La Nuit Etoilee Champagne", "consumable_drink_champagne_glass_001"),
    item("Coffee (Mug)", "consumable_drink_coffee_mug_001"),
    item("Coffee (Low)", "consumable_drink_coffee_low_001"),
    item("Coffee (Low 2)", "consumable_drink_coffee_low_002"),
    item("Coffee (Mid)", "consumable_drink_coffee_mid_001"),
    item("Coffee (High)", "consumable_drink_coffee_high_001"),
    item("Coffee Grounds", "consumable_drink_coffee_grounds_001"),
    item("Sprunk Fuel Soda", "consumable_drink_energy_drink_001"),
    item("Smoothie", "consumable_drink_smoothie_001"),
    item("Blitz Berry Smoothie", "consumable_drink_smoothie_002"),
    item("Blitz Green Smoothie", "consumable_drink_smoothie_003"),
    item("Soda Bottle", "consumable_drink_soda_bottle_001"),
    item("eCola Soda", "consumable_drink_soda_can_001"),
    item("Sprunk Soda", "consumable_drink_soda_can_002"),
    item("Mr Enigma Soda", "consumable_drink_soda_can_003"),
    item("Fizzazz Soda", "consumable_drink_soda_can_005"),
    item("CBD Soda", "consumable_drink_soda_can_cbd_001"),
    item("Raine Water", "consumable_drink_water_bottle_001"),
    item("Macbeth Whiskey", "consumable_drink_whiskey_bottle_001"),
    item("Red: Crimson Harlot", "consumable_drink_wine_bottle_red_low_001"),
};

constexpr CatalogEntry medical[] = {
    item("First Aid Kit", "consumable_pocket_first_aid_kit_001"),
    item("Trauma Kit", "consumable_pocket_trauma_kit_001"),
    item("Adrenaline", "consumable_pocket_bullshark_001"),
    item("Zombix", "consumable_pocket_pills_001"),
    item("Energy Bar", "consumable_pocket_health_bar_001"),
    item("Vitality Manifestick", "consumable_pocket_manifestick_001"),
    item("Pure Manifestick", "consumable_pocket_manifestick_002"),
    {.name = "Body Armor", .id = 0xa4d3299c},
};

constexpr CatalogEntry other[] = {
    item("Ammo Pack", "consumable_pocket_ammo_bag_001"),
    item("Explosives Pack", "consumable_pocket_explosives_bag_001"),
    item("Cigarettes", "consumable_pocket_cigarettes_001"),
    item("Macizo Cigar", "consumable_pocket_cigars_001"),
    item("Driip Vape", "consumable_pocket_vape_001"),
    item("Joint", "consumable_pocket_weed_420"),
    item("Coke Baggie", "consumable_pocket_item_001"),
    item("Pet Snacks x10", "consumable_pocket_petsnack_001"),
    item("Veterinary Pills", "consumable_pocket_vet_pills_001"),
};

constexpr CatalogGroup groups[] = {
    {.name = "Food", .entries = food},
    {.name = "Drinks", .entries = drinks},
    {.name = "Medical & armor", .entries = medical},
    {.name = "Other", .entries = other},
};

const char *gameNameOf(const CatalogEntry &entry) {
    return gameText(static_cast<uint32_t>(entry.id));
}

int32_t amount;
constexpr IntRange amountRange = {.min = 1, .max = 10, .step = 1, .initial = 1};

int32_t place;
constexpr const char *placeNames[] = {"In my inventory", "On the ground", nullptr};
constexpr int32_t onGround = 1;

constexpr Item options[] = {
    Number("Amount", amount, amountRange).about("How many you get each time"),
    Choice("Put it", place, placeNames)
        .needs(needs<laidItemNeeds>)
        .about("On the ground: walk over it to pick it up, if you have room for it"),
};

void give(const CatalogEntry &entry) {
    if (place == onGround) {
        laidItems::put(static_cast<ItemId>(entry.id), amount);
        return;
    }
    const bool isGiven = Player::current().inventory().giveItem(static_cast<ItemId>(entry.id), amount);
    if (isGiven) {
        showHelp("It is in your inventory.");
    } else {
        showProblem("The game did not accept it.");
    }
}

void openGroups(const Page & /*page*/) {
    static Catalog consumables;
    consumables = {
        .groups = groups,
        .choose = give,
        .needs = needs<Inventory::itemNeeds>,
        .areNames = true,
        .gameNameOf = gameNameOf,
    };
    consumables.open(consumablesPage);
    static Item rows[count(options) + Catalog::mostGroups];
    int32_t used = 0;
    for (const Item &option : options) {
        rows[used++] = option;
    }
    for (const Item &group : consumablesPage.items) {
        rows[used++] = group;
    }
    consumablesPage.items = {rows, used};
}

constexpr Setting settings[] = {
    {"consumables_amount", amount, amountRange},
    {"consumables_place", place, placeNames, 0},
};

} // namespace

const List<const CatalogEntry> foodItems = food;
const List<const CatalogEntry> drinkItems = drinks;

const Feature consumablesFeature = {.settings = settings, .init = laidItems::reset, .frame = laidItems::update};

Page consumablesPage = {.title = "Food, drinks and medicine", .opened = openGroups, .keepsRows = true};
