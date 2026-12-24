#include "animations/clips.hpp"

using namespace ol;

namespace {

constexpr uint64_t clip(uint32_t file, uint32_t name) {
    return (static_cast<uint64_t>(file) << 32U) | name;
}

constexpr CatalogEntry club[] = {
    {.name = "Bar rock (male)", .id = clip(0x6cd074c, 0x44e21c90)},
    {.name = "Bar rock (female)", .id = clip(0x89d5a127, 0x44e21c90)},
    {.name = "Bar, back, drink (male)", .id = clip(0x2a153939, 0x44e21c90)},
    {.name = "Bar, back, drink (fem.)", .id = clip(0x47a37f2c, 0x44e21c90)},
    {.name = "Railing hip hop (male)", .id = clip(0x947d513d, 0x44e21c90)},
    {.name = "Railing hip hop (female)", .id = clip(0xc3254fbf, 0x44e21c90)},
    {.name = "Railing techno (female)", .id = clip(0xfbeec356, 0x44e21c90)},
    {.name = "Railing, back (male)", .id = clip(0x4b480354, 0x44e21c90)},
    {.name = "Railing, back (female)", .id = clip(0x925bdff0, 0x44e21c90)},
    {.name = "Railing, side", .id = clip(0xe03cf8a2, 0xe5009113)},
    {.name = "DJ reaction (male)", .id = clip(0x91dd540c, 0xe5009113)},
    {.name = "DJ reaction (female)", .id = clip(0xe03cf8a2, 0x67d4419c)},
    {.name = "Song reaction (male)", .id = clip(0x91dd540c, 0x67d4419c)},
    {.name = "Song reaction (female)", .id = clip(0xe22f888e, 0x56179f64)},
    {.name = "Dancers chatting", .id = clip(0xd76cb9f0, 0x20f114bf)},
};

constexpr CatalogEntry dances[] = {
    {.name = "Techno (male)", .id = clip(0x2cebb2a8, 0x44e21c90)},
    {.name = "Drunk (vomit)", .id = clip(0x8675e147, 0x44e21c90)},
    {.name = "Techno (female)", .id = clip(0x5689abc2, 0x44e21c90)},
    {.name = "Techno max (male)", .id = clip(0x9730739c, 0x44e21c90)},
    {.name = "Techno max (female)", .id = clip(0x434dedee, 0x44e21c90)},
    {.name = "Hip hop (female)", .id = clip(0x2d1e34c3, 0x44e21c90)},
    {.name = "Hip hop chill (male)", .id = clip(0x5f0ca9b2, 0x44e21c90)},
    {.name = "Hip hop cringe", .id = clip(0xc5ab6f52, 0x44e21c90)},
    {.name = "Latin (female)", .id = clip(0x3b963227, 0x44e21c90)},
    {.name = "Latin (male)", .id = clip(0x5c8e85a1, 0x44e21c90)},
    {.name = "Rock (male)", .id = clip(0x494aa8df, 0x44e21c90)},
    {.name = "Rock (female)", .id = clip(0xad267991, 0x44e21c90)},
    {.name = "Rock max (male)", .id = clip(0x1105e3fa, 0x44e21c90)},
    {.name = "Rock + drink", .id = clip(0xecc06fb9, 0x44e21c90)},
    {.name = "Drunk dance", .id = clip(0xd9c4e41, 0x44e21c90)},
    {.name = "Selfie (kneel)", .id = clip(0xe194ddb7, 0x44e21c90)},
    {.name = "Techno chill (male)", .id = clip(0x8916fa75, 0x44e21c90)},
    {.name = "Techno chill (female)", .id = clip(0x8f71c720, 0x44e21c90)},
    {.name = "Techno slow (male)", .id = clip(0xbf01cb98, 0x44e21c90)},
    {.name = "Techno slow (female)", .id = clip(0xa50afacd, 0x44e21c90)},
    {.name = "Hands up (male)", .id = clip(0x4e5a3be4, 0x44e21c90)},
    {.name = "Hands up (female)", .id = clip(0xa724ca12, 0x44e21c90)},
    {.name = "Hands up max (male)", .id = clip(0xcabdcd60, 0x44e21c90)},
    {.name = "Hands up max (female)", .id = clip(0x84e75610, 0x44e21c90)},
    {.name = "Techno cringe", .id = clip(0x7d5533fd, 0x44e21c90)},
    {.name = "Techno cringe max", .id = clip(0x57a6dc6d, 0x44e21c90)},
    {.name = "Hip hop chill (female)", .id = clip(0xbc82d7, 0x44e21c90)},
    {.name = "Hip hop slow (male)", .id = clip(0xe3bb038e, 0x44e21c90)},
    {.name = "Hip hop slow (female)", .id = clip(0xcaf1987a, 0x44e21c90)},
    {.name = "Latin chill (female)", .id = clip(0x7bd69aed, 0x44e21c90)},
    {.name = "Latin slow (male)", .id = clip(0x6da0e528, 0x44e21c90)},
    {.name = "Rock max (female)", .id = clip(0xd5649287, 0x44e21c90)},
    {.name = "Rock chill (male)", .id = clip(0xb278a9e2, 0x44e21c90)},
    {.name = "Rock chill (female)", .id = clip(0x6aae4f1e, 0xf7752724)},
    {.name = "EDM (Jason)", .id = clip(0x46ab3d0e, 0x662f3ea8)},
    {.name = "EDM moves (Jason)", .id = clip(0x5ac3d145, 0xf7752724)},
    {.name = "EDM (Lucia)", .id = clip(0x584fd1be, 0x662f3ea8)},
    {.name = "EDM moves (Lucia)", .id = clip(0x1f3d178f, 0xf7752724)},
    {.name = "Hip hop (Jason)", .id = clip(0xd45e2d24, 0x662f3ea8)},
    {.name = "Hip hop moves (Jason)", .id = clip(0xc4d6be75, 0xf7752724)},
    {.name = "Hip hop (Lucia)", .id = clip(0x5f3d505d, 0x662f3ea8)},
    {.name = "Hip hop moves (Lucia)", .id = clip(0x34229811, 0x571eb65e)},
    {.name = "Head bob EDM (Jason)", .id = clip(0x9fe334cc, 0x571eb65e)},
    {.name = "Head bob rock (Jason)", .id = clip(0x47ec4e48, 0x48e873ac)},
};

constexpr CatalogEntry fun[] = {
    {.name = "Push-ups", .id = clip(0x4fd35842, 0x44e21c90)},
    {.name = "Sit-ups", .id = clip(0xba6ba533, 0x44e21c90)},
    {.name = "Yoga", .id = clip(0x5da5bfaf, 0x44e21c90)},
    {.name = "Cheer", .id = clip(0xc8c1f464, 0x44e21c90)},
    {.name = "Selfie", .id = clip(0xeacd2b51, 0x44e21c90)},
    {.name = "Cheer (female)", .id = clip(0x18ecc0c3, 0x44e21c90)},
    {.name = "Smoke (railing)", .id = clip(0x86361461, 0x44e21c90)},
    {.name = "Drunk smoke (railing)", .id = clip(0xfd645e54, 0x44e21c90)},
    {.name = "Sunbathe", .id = clip(0x23c2361, 0x44e21c90)},
    {.name = "Cower", .id = clip(0xecf929b6, 0x6535d91d)},
    {.name = "Music, upbeat", .id = clip(0x2a603263, 0x44e21c90)},
    {.name = "Sleep (Jason)", .id = clip(0x80300076, 0x44e21c90)},
    {.name = "Sleep (Lucia)", .id = clip(0x957015ee, 0x44e21c90)},
};

constexpr CatalogEntry gestures[] = {
    {.name = "Meditate", .id = clip(0x87d32656, 0x44e21c90)},
    {.name = "Talk (male)", .id = clip(0xe29025e8, 0x11e811b7)},
    {.name = "Talk (female)", .id = clip(0x68a40019, 0xbd31d6d5)},
    {.name = "Angry (male)", .id = clip(0x68a04ae2, 0x4e4fd0a)},
    {.name = "Angry (female)", .id = clip(0x3af55c24, 0x2eaee3e2)},
    {.name = "Annoyed", .id = clip(0x1b8737c5, 0xcc6ab7ae)},
    {.name = "Shocked", .id = clip(0xab906998, 0x7b5430cf)},
    {.name = "Karen shouting", .id = clip(0x101fe1c1, 0x44e21c90)},
};

constexpr CatalogEntry party[] = {
    {.name = "Club idle (Jason)", .id = clip(0xa82e4642, 0x44e21c90)},
    {.name = "Drink dance (male)", .id = clip(0x81285ac5, 0x44e21c90)},
    {.name = "Drink dance (female)", .id = clip(0xf814a81a, 0x44e21c90)},
    {.name = "Drink dance max (female)", .id = clip(0xe153af1d, 0x44e21c90)},
    {.name = "Latin, drink", .id = clip(0xd1b0d7b5, 0x44e21c90)},
    {.name = "Hip hop, drink (male)", .id = clip(0xe84758e3, 0x44e21c90)},
    {.name = "Hip hop, drink (female)", .id = clip(0xbaca79c6, 0x44e21c90)},
    {.name = "Hip hop, smoke (male)", .id = clip(0x882cc9b4, 0x44e21c90)},
    {.name = "Hip hop, smoke (female)", .id = clip(0xf176ecae, 0x44e21c90)},
    {.name = "Latin, phone", .id = clip(0xd000627c, 0x44e21c90)},
    {.name = "Cheer, no drink (male)", .id = clip(0xe578e53b, 0x44e21c90)},
    {.name = "Cheer, no drink (female)", .id = clip(0xbea52810, 0x369043fc)},
    {.name = "Big cheer", .id = clip(0x135503c6, 0x44e21c90)},
    {.name = "Cheer, smoke", .id = clip(0xb79f2ded, 0xd8c01075)},
    {.name = "Toast (shot glass)", .id = clip(0x4bb8a96a, 0x615e042d)},
};

constexpr CatalogGroup all[] = {
    {.name = "Club", .entries = club},         {.name = "Dances", .entries = dances}, {.name = "Fun", .entries = fun},
    {.name = "Gestures", .entries = gestures}, {.name = "Party", .entries = party},
};

} // namespace

const List<const CatalogGroup> clipGroups = all;
