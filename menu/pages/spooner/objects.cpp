#include "spooner/objects.hpp"

using namespace ol;

namespace {

/* Name and model of objects to place. */

constexpr CatalogEntry ramps[] = {
    {.name = "Bike ramp", .id = 0x54fb846b4b7d7821},
    {.name = "Bowling ramp", .id = 0x5bf44c7b7cc9fe4f},
    {.name = "Shipping container", .id = 0x37dc370ee2ede8fc},
};

constexpr CatalogEntry explosives[] = {
    {.name = "Explosive barrel", .id = 0xfb6b3117c230e686},  {.name = "Explosive jerry can", .id = 0x5d78aec35ae39b98},
    {.name = "Explosive pumpkin", .id = 0xe76284a5dea5c857}, {.name = "Exploding watermelon", .id = 0x87b6f2ea54816d80},
    {.name = "Biohazard barrel", .id = 0xa547d832edf2e103},
};

constexpr CatalogEntry fun[] = {
    {.name = "Lawn flamingo", .id = 0xe1145537e1fb77c},
    {.name = "Inflatable flamingo", .id = 0x992c7f4de2e27e16},
    {.name = "Inflatable alligator", .id = 0x68c16b76d9bed91},
    {.name = "Stuffed alligator", .id = 0xa771f05517cd6fe8},
    {.name = "Inflatable ice cube", .id = 0x3cd0fb9012983d63},
    {.name = "Dinghy", .id = 0xb76fdf33b290c7ea},
    {.name = "Beach ball", .id = 0xe5f2391d468c4722},
    {.name = "Bowling ball", .id = 0x2a416caecdfe9ac9},
    {.name = "Cannon ball", .id = 0xa7106ed7d653ac1e},
    {.name = "Surfboard", .id = 0xc1114394a87fb245},
    {.name = "Donut", .id = 0x725c3915dd86a26c},
    {.name = "Skull", .id = 0xcc9bee44b7cb88a4},
    {.name = "Giant skull", .id = 0xced5a017fa6a2c9f},
    {.name = "Shark jaw", .id = 0x66f8cac5c977f896},
    {.name = "Giant tyre", .id = 0xeb20ccf9e20a45e8},
    {.name = "Coffin", .id = 0xbfbe1f3f93a833ce},
    {.name = "Garden gnome", .id = 0xa60020e0c5a8d3b3},
    {.name = "Tiki statue", .id = 0x290e06789ac035a1},
};

constexpr CatalogEntry street[] = {
    {.name = "Traffic cone", .id = 0x3505fbfe0f42198f}, {.name = "Portable toilet", .id = 0xf58da3b9f8cc282e},
    {.name = "Dumpster", .id = 0x562d22a2b2a59d6a},     {.name = "Shopping cart", .id = 0xcf1460d522d05a67},
    {.name = "Hay bale", .id = 0x94a3f84147ae8483},     {.name = "Soda machine", .id = 0x8fe45c3c4de4d871},
    {.name = "ATM", .id = 0x8f05406f0830a899},          {.name = "Fire hydrant", .id = 0x8a71eb2c1c204212},
    {.name = "Mailbox", .id = 0x339846d537db3765},      {.name = "Bench", .id = 0x4492d5e6432e8193},
    {.name = "Street light", .id = 0x6ef495cae5017fd8},
};

constexpr CatalogEntry home[] = {
    {.name = "Toilet", .id = 0x32486c93e6f55d94},    {.name = "Jukebox", .id = 0xc6bd7f71eabb3f0a},
    {.name = "Piano", .id = 0xe59f5e488a5ed79f},     {.name = "Drum kit", .id = 0x21d04418acc5300d},
    {.name = "Sofa", .id = 0x2c89e0d0dc2be180},      {.name = "TV", .id = 0x7b6178e02aee5083},
    {.name = "BBQ grill", .id = 0x58fd5140111d2e7c}, {.name = "Wheelchair", .id = 0x8015f102ccd47040},
};

constexpr CatalogEntry valuables[] = {
    {.name = "Gold bar", .id = 0xac1e7338ab198c8e},
    {.name = "Cash trolley", .id = 0x43ad0f7814c886a6},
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
