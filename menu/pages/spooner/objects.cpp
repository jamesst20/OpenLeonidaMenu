#include "spooner/objects.hpp"

using namespace ol;

namespace {

constexpr CatalogEntry object(const char *name, const char *model) {
    return {.name = name, .id = hashOf(model)};
}

/* Name and model of objects to place. */

constexpr CatalogEntry ramps[] = {
    object("Bike ramp", "prop_am_bike_ramp_01a"),
    object("Bowling ramp", "prop_am_bowling_ramp_01a"),
    object("Shipping container", "prop_am_container_01a"),
};

constexpr CatalogEntry explosives[] = {
    object("Explosive barrel", "prop_am_barrel_exp_01a"),
    object("Explosive jerry can", "prop_am_jerrycan_exp_01a"),
    {.name = "Explosive pumpkin", .id = 0xe76284a5dea5c857},
    object("Exploding watermelon", "prop_am_watermelon_exp_01a"),
    {.name = "Biohazard barrel", .id = 0xa547d832edf2e103},
};

constexpr CatalogEntry fun[] = {
    object("Lawn flamingo", "prop_am_garden_ornament_flamingo_01a"),
    object("Inflatable flamingo", "prop_am_inflatable_flamingo_01a"),
    object("Inflatable alligator", "prop_am_inflatable_alligator_01a"),
    {.name = "Stuffed alligator", .id = 0xa771f05517cd6fe8},
    object("Inflatable ice cube", "prop_am_excon_inflatable_icecube_01a"),
    object("Dinghy", "prop_am_inflatable_dinghy_01a"),
    object("Beach ball", "prop_am_beachball_01a"),
    object("Bowling ball", "prop_am_bowling_ball_01a"),
    object("Cannon ball", "prop_am_cannon_ball_01a"),
    object("Surfboard", "prop_am_surfboard_01a"),
    object("Donut", "prop_am_donut_01a"),
    object("Skull", "prop_am_halloween_skull_01a"),
    object("Giant skull", "prop_am_excon_halloween_skull_xl_01a"),
    object("Shark jaw", "prop_am_shark_jaw_01a"),
    object("Giant tyre", "prop_am_excon_oversizedtire_01a"),
    object("Coffin", "prop_am_excon_coffin_01a"),
    object("Garden gnome", "prop_am_gnome_01a"),
    object("Tiki statue", "prop_am_tikiman_01a"),
};

constexpr CatalogEntry street[] = {
    object("Traffic cone", "prop_am_roadcone_01a"),    object("Portable toilet", "prop_am_toilet_portable_01a"),
    object("Dumpster", "prop_am_dumpster_01a"),        object("Shopping cart", "prop_am_cart_shopping_01a"),
    object("Hay bale", "prop_am_haybale_01a"),         object("Soda machine", "prop_am_vending_soda_01a"),
    object("ATM", "prop_am_atm_fleeca_01a"),           object("Fire hydrant", "prop_am_firehydrant_01a"),
    object("Mailbox", "prop_am_mailbox_01a"),          object("Bench", "prop_am_bench_01a"),
    object("Street light", "prop_am_streetlight_01a"),
};

constexpr CatalogEntry home[] = {
    object("Toilet", "prop_am_toilet_01c"), object("Jukebox", "prop_am_jukebox_01a"),
    object("Piano", "prop_am_piano_01a"),   object("Drum kit", "prop_am_drum_kit_01a"),
    object("Sofa", "prop_am_sofa_01a_3s"),  object("TV", "prop_am_tv_01a"),
    object("BBQ grill", "prop_am_bbq_01a"), object("Wheelchair", "prop_am_wheelchair_folded_01a"),
};

constexpr CatalogEntry valuables[] = {
    object("Gold bar", "prop_am_excon_gold_bar_01a"),
    object("Cash trolley", "prop_am_com_cash_trolley_01a"),
    {.name = "Cash bin bag", .id = 0xd0eb066852f87a30},
    {.name = "Duffel bag", .id = 0xcc8b2ec5037e818d},
};

constexpr CatalogEntry towing[] = {
    {.name = "Tow hook", .id = 0xc1d577a256c0db87},
    {.name = "Tow hook (large)", .id = 0xb6410b08dd393fe1},
    {.name = "Tow hook (small)", .id = 0x874ee829afa7ec25},
    {.name = "Tow hook (extra small)", .id = 0xb28d094657de7e73},
    {.name = "Airport tow bar 1", .id = 0x0d814d61636381d2},
    {.name = "Airport tow bar 2", .id = 0xcbd60d5438751751},
};

constexpr CatalogGroup all[] = {
    {.name = "Ramps", .entries = ramps},   {.name = "Explosives", .entries = explosives},
    {.name = "Fun", .entries = fun},       {.name = "Street", .entries = street},
    {.name = "Home", .entries = home},     {.name = "Valuables", .entries = valuables},
    {.name = "Towing", .entries = towing},
};

} // namespace

const List<const CatalogGroup> objectGroups = all;
