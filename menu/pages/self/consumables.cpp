#include "self/self.hpp"

#include "self/laid_items.hpp"

using namespace ol;

namespace {

/* The names and hashes of the items in the game. */

constexpr CatalogEntry food[] = {
    {.name = "Hors d'Oeuvres", .id = 0x9323dac4},
    {.name = "Bam's Buns", .id = 0xef98fd0e},
    {.name = "Granola Bar", .id = 0x9acf60dc},
    {.name = "Candybox Milk Chocolate", .id = 0x016f1802},
    {.name = "Meteorite Bar", .id = 0x306775f6},
    {.name = "Angel-Os", .id = 0x8c89f165},
    {.name = "Muesli", .id = 0x36e74621},
    {.name = "Bocadillos Chips", .id = 0x590ff684},
    {.name = "Flaming O's Chili Chips", .id = 0xc2af49a0},
    {.name = "Maize Balls", .id = 0xf3b3957b},
    {.name = "Phat Chips", .id = 0x1bfbee46},
    {.name = "Quads Chips", .id = 0xe4679774},
    {.name = "Belial Hot Sauce", .id = 0xa73aaf14},
    {.name = "Glazed Donut", .id = 0xb8399391},
    {.name = "Empanada", .id = 0x835296dd},
    {.name = "Fuel Tank Protein Bar", .id = 0x2beda44a},
    {.name = "Throb Protein Bar", .id = 0xfb46c2fd},
    {.name = "Apple", .id = 0xf7680b7a},
    {.name = "Hot Dog", .id = 0x342c6fb4},
    {.name = "Mac and Cheese", .id = 0x5cfd3336},
    {.name = "Cheese Pasta", .id = 0x084e4017},
    {.name = "Sandwich", .id = 0xb34b51f9},
};

constexpr CatalogEntry drinks[] = {
    {.name = "Barracho Beer", .id = 0x9a004546},
    {.name = "Dreich Pilsner", .id = 0xa3e67035},
    {.name = "Lavazas Beer", .id = 0xa8b4c17a},
    {.name = "Logger Beer", .id = 0x1b00d542},
    {.name = "Patriot Beer", .id = 0x367de062},
    {.name = "Pindayho Beer", .id = 0x644970a6},
    {.name = "Pisswasser Pilsner", .id = 0xf6267653},
    {.name = "Stronzo Beer", .id = 0xbd76596e},
    {.name = "Pisswasser Can", .id = 0x6ce9804c},
    {.name = "Pisswasser 6-Pack", .id = 0xa97b9828},
    {.name = "Patriot 6-Pack", .id = 0x0c6e5db4},
    {.name = "Logger 6-Pack", .id = 0xaef4a2d2},
    {.name = "Barracho 6-Pack", .id = 0xe7db948f},
    {.name = "Lavazas 6-Pack", .id = 0x1b91fbfb},
    {.name = "Pindayho 6-Pack", .id = 0x5377ebc6},
    {.name = "Protein Shake", .id = 0x559c7b9f},
    {.name = "Champagne", .id = 0x507f402d},
    {.name = "La Nuit Etoilee Champagne", .id = 0xdd0ac33a},
    {.name = "Coffee (Mug)", .id = 0xeb2f2d22},
    {.name = "Coffee (Low)", .id = 0x08c43c79},
    {.name = "Coffee (Low 2)", .id = 0xf6f998e4},
    {.name = "Coffee (Mid)", .id = 0x422829a1},
    {.name = "Coffee (High)", .id = 0x980a7e5e},
    {.name = "Coffee Grounds", .id = 0xd36b5c2b},
    {.name = "Sprunk Fuel Soda", .id = 0xf1141769},
    {.name = "Smoothie", .id = 0x258b0101},
    {.name = "Blitz Berry Smoothie", .id = 0x24e8ffc5},
    {.name = "Blitz Green Smoothie", .id = 0xb6332257},
    {.name = "Soda Bottle", .id = 0xc16ec68a},
    {.name = "eCola Soda", .id = 0x74d97430},
    {.name = "Sprunk Soda", .id = 0x3f9c09b6},
    {.name = "Mr Enigma Soda", .id = 0x140fb29a},
    {.name = "Fizzazz Soda", .id = 0xaa685f49},
    {.name = "CBD Soda", .id = 0x40e3c482},
    {.name = "Raine Water", .id = 0x69bc5388},
    {.name = "Macbeth Whiskey", .id = 0x2a91a3b2},
    {.name = "Red: Crimson Harlot", .id = 0x2e232a99},
};

constexpr CatalogEntry medical[] = {
    {.name = "First Aid Kit", .id = 0xd2801c3f},    {.name = "Trauma Kit", .id = 0x5d2bdb2e},
    {.name = "Adrenaline", .id = 0x11b52f05},       {.name = "Zombix", .id = 0x2d06662e},
    {.name = "Energy Bar", .id = 0x71368dcf},       {.name = "Vitality Manifestick", .id = 0x06210773},
    {.name = "Pure Manifestick", .id = 0x38586be1}, {.name = "Body Armor", .id = 0xa4d3299c},
};

constexpr CatalogEntry other[] = {
    {.name = "Ammo Pack", .id = 0xbfd0c5c4},        {.name = "Explosives Pack", .id = 0x083e46a4},
    {.name = "Cigarettes", .id = 0x3c9c3511},       {.name = "Macizo Cigar", .id = 0x2c9435b6},
    {.name = "Driip Vape", .id = 0xdbeca8c0},       {.name = "Joint", .id = 0xa1de5a95},
    {.name = "Coke Baggie", .id = 0x86c4f67d},      {.name = "Pet Snacks x10", .id = 0x98c9086d},
    {.name = "Veterinary Pills", .id = 0xa6d437af},
};

constexpr CatalogGroup groups[] = {
    {.name = "Food", .entries = food},
    {.name = "Drinks", .entries = drinks},
    {.name = "Medical & armor", .entries = medical},
    {.name = "Other", .entries = other},
};

int32_t amount;
constexpr IntRange amountRange = {.min = 1, .max = 10, .step = 1, .initial = 1};

int32_t place;
constexpr const char *placeNames[] = {"In my inventory", "On the ground", nullptr};
constexpr int32_t onGround = 1;

constexpr Item options[] = {
    Number("Amount", amount, amountRange),
    Choice("Put it", place, placeNames).needs(needs<laidItemNeeds>),
};

void give(const CatalogEntry &entry) {
    if (place == onGround) {
        laidItems::put(static_cast<ItemId>(entry.id), amount);
        return;
    }
    const bool isGiven = Player::current().inventory().giveItem(static_cast<ItemId>(entry.id), amount);
    showHelp(isGiven ? "It is in your inventory." : "The game did not accept it.");
}

void openGroups(const Page & /*page*/) {
    static Catalog consumables;
    consumables = {.groups = groups, .choose = give, .needs = needs<Inventory::itemNeeds>};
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

Page consumablesPage = {.title = "Consumables Menu", .opened = openGroups};
