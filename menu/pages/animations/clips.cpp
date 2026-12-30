#include "animations/clips.hpp"

using namespace ol;

namespace {

/* The clip that most files are about. */
constexpr uint32_t base = textKeyOf("base");

/* The file with something that people do of themselves. */
constexpr uint32_t scenario(const char *what, const char *phase = "base") {
    char file[96] = {};
    uint32_t length = 0;
    const char *const parts[] = {"ambient@scenarios@", what, "@average@", phase};
    for (const char *part : parts) {
        while (*part != '\0') {
            file[length++] = *part++;
        }
    }
    return textKeyOf(file);
}

constexpr uint64_t clip(uint32_t file, uint32_t name = base) {
    return (static_cast<uint64_t>(file) << 32U) | name;
}

constexpr CatalogEntry club[] = {
    {.name = "Railing techno (male)", .id = clip(scenario("lean@railing@front@dance@techno@med@male_a"))},
    {.name = "Bar rock (male)", .id = clip(0x4820dc7e)},
    {.name = "Bar rock (female)", .id = clip(scenario("lean@bar@front@dance@rock@med@female_a"))},
    {.name = "Bar, back, drink (male)", .id = clip(0x89d5a127)},
    {.name = "Bar, back, drink (female)", .id = clip(0x2a153939)},
    {.name = "Railing hip hop (male)", .id = clip(scenario("lean@railing@front@dance@hiphop@med@male_a"))},
    {.name = "Railing hip hop (female)", .id = clip(scenario("lean@railing@front@dance@hiphop@med@female_a"))},
    {.name = "Railing techno (female)", .id = clip(scenario("lean@railing@front@dance@techno@med@female_a"))},
    {.name = "Railing, back (male)", .id = clip(0xfbeec356)},
    {.name = "Railing, back (female)", .id = clip(0x4b480354)},
    {.name = "Railing, side", .id = clip(0x925bdff0)},
    {.name = "DJ reaction (male)", .id = clip(scenario("stand@dance@hiphop@med@male_a", "trans"), 0xe5009113)},
    {.name = "DJ reaction (female)", .id = clip(scenario("stand@dance@hiphop@med@female_a", "trans"), 0xe5009113)},
    {.name = "Song reaction (male)", .id = clip(scenario("stand@dance@hiphop@med@male_a", "trans"), 0x67d4419c)},
    {.name = "Song reaction (female)", .id = clip(scenario("stand@dance@hiphop@med@female_a", "trans"), 0x67d4419c)},
    {.name = "Dancers chatting", .id = clip(0xe22f888e, 0x56179f64)},
    {.name = "Club idle (Jason)", .id = clip(0xd76cb9f0, textKeyOf("idle_var_04"))},
};

constexpr CatalogEntry dances[] = {
    {.name = "Techno (male)", .id = clip(scenario("stand@dance@techno@high@male_a"))},
    {.name = "Hip hop (male)", .id = clip(scenario("stand@dance@hiphop@high@male_a"))},
    {.name = "Techno (female)", .id = clip(scenario("stand@dance@techno@high@female_a"))},
    {.name = "Techno max (male)", .id = clip(scenario("stand@dance@techno@max@male_a"))},
    {.name = "Techno max (female)", .id = clip(scenario("stand@dance@techno@max@female_a"))},
    {.name = "Hip hop (female)", .id = clip(scenario("stand@dance@hiphop@high@female_a"))},
    {.name = "Hip hop chill (male)", .id = clip(scenario("stand@dance@hiphop@med@male_a"))},
    {.name = "Hip hop cringe", .id = clip(scenario("stand@dance@hiphop@cringe@med@male_a"))},
    {.name = "Latin (female)", .id = clip(scenario("stand@dance@latin@high@female_a"))},
    {.name = "Latin (male)", .id = clip(scenario("stand@dance@latin@med@male_a"))},
    {.name = "Rock (male)", .id = clip(scenario("stand@dance@rock@high@male_a"))},
    {.name = "Rock (female)", .id = clip(scenario("stand@dance@rock@high@female_a"))},
    {.name = "Rock max (male)", .id = clip(scenario("stand@dance@rock@max@male_a"))},
    {.name = "Rock max, drink (male)", .id = clip(scenario("stand@dance@rock@drink@max@male_a"))},
    {.name = "Drunk (female)", .id = clip(scenario("stand@dance@drunk@med@female_a"))},
    {.name = "Techno chill (male)", .id = clip(scenario("stand@dance@techno@med@male_a"))},
    {.name = "Techno chill (female)", .id = clip(scenario("stand@dance@techno@med@female_a"))},
    {.name = "Techno slow (male)", .id = clip(scenario("stand@dance@techno@low@male_a"))},
    {.name = "Techno slow (female)", .id = clip(scenario("stand@dance@techno@low@female_a"))},
    {.name = "Hands up (male)", .id = clip(0xa50afacd)},
    {.name = "Hands up (female)", .id = clip(0x4e5a3be4)},
    {.name = "Hands up max (male)", .id = clip(0xa724ca12)},
    {.name = "Hands up max (female)", .id = clip(0xcabdcd60)},
    {.name = "Techno cringe", .id = clip(scenario("stand@dance@techno@cringe@high@male_a"))},
    {.name = "Techno cringe max", .id = clip(scenario("stand@dance@techno@cringe@max@male_a"))},
    {.name = "Hip hop chill (female)", .id = clip(scenario("stand@dance@hiphop@med@female_a"))},
    {.name = "Hip hop slow (male)", .id = clip(scenario("stand@dance@hiphop@low@male_a"))},
    {.name = "Hip hop slow (female)", .id = clip(scenario("stand@dance@hiphop@low@female_a"))},
    {.name = "Latin chill (female)", .id = clip(scenario("stand@dance@latin@med@female_a"))},
    {.name = "Latin slow (male)", .id = clip(scenario("stand@dance@latin@low@male_a"))},
    {.name = "Rock max (female)", .id = clip(scenario("stand@dance@rock@max@female_a"))},
    {.name = "Rock chill (male)", .id = clip(scenario("stand@dance@rock@med@male_a"))},
    {.name = "Rock chill (female)", .id = clip(scenario("stand@dance@rock@med@female_a"))},
    {.name = "EDM (Jason)", .id = clip(0x6aae4f1e, 0xf7752724)},
    {.name = "EDM moves (Jason)", .id = clip(0x46ab3d0e, 0x662f3ea8)},
    {.name = "EDM (Lucia)", .id = clip(0x5ac3d145, 0xf7752724)},
    {.name = "EDM moves (Lucia)", .id = clip(0x584fd1be, 0x662f3ea8)},
    {.name = "Hip hop (Jason)", .id = clip(0x1f3d178f, 0xf7752724)},
    {.name = "Hip hop moves (Jason)", .id = clip(0xd45e2d24, 0x662f3ea8)},
    {.name = "Hip hop (Lucia)", .id = clip(0xc4d6be75, 0xf7752724)},
    {.name = "Hip hop moves (Lucia)", .id = clip(0x5f3d505d, 0x662f3ea8)},
    {.name = "Head bob EDM (Jason)", .id = clip(0x34229811, 0x571eb65e)},
    {.name = "Head bob rock (Jason)", .id = clip(0x9fe334cc, 0x571eb65e)},
    {.name = "Head bob rock (Lucia)", .id = clip(0x47ec4e48, 0x48e873ac)},
};

constexpr CatalogEntry fun[] = {
    {.name = "Push-ups", .id = clip(scenario("kneel@pushups@ground@male_a"))},
    {.name = "Sit-ups", .id = clip(scenario("lying@ground@situps@male_a"))},
    {.name = "Yoga", .id = clip(scenario("sit@ground@yoga@female_a"))},
    {.name = "Meditate", .id = clip(scenario("sit@ground@meditate@male_a"))},
    {.name = "Selfie", .id = clip(0xc8c1f464)},
    {.name = "Drunk (vomit)", .id = clip(scenario("kneel@vomit@drunk@male_a"))},
    {.name = "Smoke (railing)", .id = clip(scenario("lean@railing@front@smoke@male_a"))},
    {.name = "Drunk smoke (railing)", .id = clip(scenario("lean@railing@front@drunk@smoke@male_a"))},
    {.name = "Sunbathe", .id = clip(0xfd645e54)},
    {.name = "Cower", .id = clip(0x23c2361)},
    {.name = "Music, upbeat", .id = clip(0xecf929b6, 0x6535d91d)},
    {.name = "Sleep (Jason)", .id = clip(0x2a603263)},
    {.name = "Sleep (Lucia)", .id = clip(0x80300076)},
    {.name = "Selfie (kneel)", .id = clip(0x957015ee)},
};

constexpr CatalogEntry gestures[] = {
    {.name = "Cheer", .id = clip(scenario("stand@cheer@drink@male_a"))},
    {.name = "Talk (male)", .id = clip(0xf7a1380e, 0x5480ca5c)},
    {.name = "Talk (female)", .id = clip(0xe29025e8, 0x11e811b7)},
    {.name = "Angry (male)", .id = clip(0x68a40019, textKeyOf("aggro_con_punct_frontmid_lr_003"))},
    {.name = "Angry (female)", .id = clip(0x68a04ae2, 0x4e4fd0a)},
    {.name = "Annoyed", .id = clip(0x3af55c24, 0x2eaee3e2)},
    {.name = "Shocked", .id = clip(0x1b8737c5, 0xcc6ab7ae)},
    {.name = "Karen shouting", .id = clip(0xab906998, 0x7b5430cf)},
    {.name = "Cheer (female)", .id = clip(scenario("stand@cheer@drink@female_a"))},
};

constexpr CatalogEntry party[] = {
    {.name = "Rock, drink (male)", .id = clip(scenario("stand@dance@rock@drink@high@male_a"))},
    {.name = "Rock, drink (female)", .id = clip(scenario("stand@dance@rock@drink@high@female_a"))},
    {.name = "Rock max, drink (female)", .id = clip(scenario("stand@dance@rock@drink@max@female_a"))},
    {.name = "Latin, drink (female)", .id = clip(scenario("stand@dance@latin@drink@med@female_a"))},
    {.name = "Hip hop, drink (male)", .id = clip(scenario("stand@dance@hiphop@withproprhand@med@male_a"))},
    {.name = "Hip hop, drink (female)", .id = clip(scenario("stand@dance@hiphop@withproprhand@med@female_a"))},
    {.name = "Hip hop, smoke (male)", .id = clip(scenario("stand@dance@hiphop@smoke@male_a"))},
    {.name = "Hip hop, smoke (female)", .id = clip(scenario("stand@dance@hiphop@smoke@female_a"))},
    {.name = "Latin, phone (female)", .id = clip(scenario("stand@dance@latin@cellphone@low@female_a"))},
    {.name = "Cheer, no drink (male)", .id = clip(scenario("stand@cheer@male_a"))},
    {.name = "Cheer, no drink (female)", .id = clip(scenario("stand@cheer@female_a"))},
    {.name = "Big cheer", .id = clip(0xbea52810, textKeyOf("idle_e"))},
    {.name = "Cheer, smoke", .id = clip(scenario("stand@cheer@smoke@male_a"))},
    {.name = "Toast (shot glass)", .id = clip(0xb79f2ded, textKeyOf("cheers"))},
    {.name = "Beer chug", .id = clip(0x4bb8a96a, textKeyOf("action_ped_00"))},
};

constexpr CatalogEntry sexy[] = {
    {.name = "Sexy hip hop", .id = clip(0xa59fbb61)},      {.name = "Sexy hip hop max", .id = clip(0x658f3f20)},
    {.name = "Sexy latin", .id = clip(0xc3f29f4f)},        {.name = "Sexy latin, hands up", .id = clip(0x7c99ea8)},
    {.name = "Sexy rock max", .id = clip(0xb9241c7)},      {.name = "Sexy techno max", .id = clip(0xa0cd3626)},
    {.name = "Sexy techno", .id = clip(0x39b81ead)},       {.name = "Dancer waiting A", .id = clip(0x3b33b1bf)},
    {.name = "Dancer waiting B", .id = clip(0x82cdb9ed)},  {.name = "Dancer waiting C", .id = clip(0x71b424e3)},
    {.name = "Sexy (railing)", .id = clip(0x839252ce)},    {.name = "Sexy hip hop chill", .id = clip(0x2c63d338)},
    {.name = "Sexy hip hop slow", .id = clip(0xe84050a6)}, {.name = "Sexy hip hop (male)", .id = clip(0xdee0968b)},
    {.name = "Sexy latin slow", .id = clip(0xa6b133e5)},   {.name = "Sexy latin (male)", .id = clip(0xed0c8b2a)},
    {.name = "Sexy rock", .id = clip(0x36ad24d3)},         {.name = "Sexy rock chill", .id = clip(0x381f284d)},
    {.name = "Sexy rock (male)", .id = clip(0x7c54e4a7)},  {.name = "Sexy rock max (male)", .id = clip(0xaaa41129)},
    {.name = "Sexy techno chill", .id = clip(0x428d3fc2)}, {.name = "Sexy techno (male)", .id = clip(0xb65fd6bd)},
    {.name = "Sexy latin, drink", .id = clip(0xd1b0d7b5)}, {.name = "Sexy latin, phone", .id = clip(0xd000627c)},
};

constexpr CatalogEntry stripClub[] = {
    {.name = "Pole dance (front)", .id = clip(0x1af750ea)},
    {.name = "Pole dance (back)", .id = clip(0x9e467f4b)},
    {.name = "Pole look (loop)", .id = clip(0x414e899b)},
    {.name = "Pole idle (low)", .id = clip(0xca116c73)},
    {.name = "Pole idle (med)", .id = clip(0x557f5607)},
    {.name = "Pole enter", .id = clip(0xf2335cfa)},
    {.name = "Stripper idle 1", .id = clip(0xe2a2bec7)},
    {.name = "Stripper idle 2", .id = clip(0x52f24601)},
    {.name = "Stripper walk", .id = clip(0xbd687306)},
    {.name = "Club dance (Jason)", .id = clip(0x554619ef)},
    {.name = "Club head bob (Jason)", .id = clip(0xbb1e00ad)},
    {.name = "Club paired (Jason)", .id = clip(0xe4e2a902)},
    {.name = "Pole dance (front) 2", .id = clip(0x557f5607, 0x369043fc)},
    {.name = "Pole dance (back) 2", .id = clip(0x3d6f30c5, 0x369043fc)},
    {.name = "Pole routine A", .id = clip(0xf606b268, 0xcd04b0dc)},
    {.name = "Pole routine B", .id = clip(0xf606b268, 0x494d1756)},
    {.name = "Pole routine C", .id = clip(0x3dd61ed6, 0xd0941ef4)},
    {.name = "Pole routine D", .id = clip(0x3dd61ed6, 0xfb3ed49a)},
    {.name = "Pole routine E", .id = clip(0x66b95c0b, 0x30333683)},
    {.name = "Pole routine F", .id = clip(0x66b95c0b, 0x895e15b1)},
    {.name = "Pole VIP show", .id = clip(0xc0c1305c, 0xd0a026a4)},
    {.name = "Pole spin", .id = clip(0xb59f6205, 0xba1f5aea)},
    {.name = "Floor dance A", .id = clip(0x8154292, 0xec579eeb)},
    {.name = "Floor dance A (low)", .id = clip(0x8154292, 0x38e03d2e)},
    {.name = "Floor dance B", .id = clip(0x8154292, 0x8321f048)},
    {.name = "Floor dance C (low)", .id = clip(0x8154292, 0x241ac660)},
    {.name = "Cage dance A", .id = clip(0x19a0c51f, 0xe1efefcd)},
    {.name = "Cage dance B", .id = clip(0x19a0c51f, 0xa5ac1547)},
    {.name = "Cage dance C", .id = clip(0xb56a88b, 0xa98785a6)},
    {.name = "Private dance", .id = clip(0xdb490a65, 0xc22389b)},
    {.name = "Private dance twerk", .id = clip(0xe5d16d9d, 0xb6ecd980)},
    {.name = "Private dance tease", .id = clip(0xe5d16d9d, 0xb17d5d86)},
    {.name = "Stage show (4.5 min)", .id = clip(0x1d84f778, 0x615e042d)},
    {.name = "Strip club moves (Jason)", .id = clip(0x2c9d7f43, 0x662f3ea8)},
};

constexpr CatalogEntry twerk[] = {
    {.name = "Twerk", .id = clip(0x2bab5202)},
    {.name = "Twerk 2", .id = clip(0x6e5a327a)},
    {.name = "Twerk (stage)", .id = clip(0xab3118e5)},
    {.name = "Twerk (booth)", .id = clip(0xcdd5d05c)},
    {.name = "Twerk (railing)", .id = clip(0x73e909b8)},
    {.name = "Twerk (stage) 2", .id = clip(0x5cbb8a0d)},
    {.name = "Twerk (booth) 2", .id = clip(0x2e2d6f93)},
    {.name = "Twerk (railing) 2", .id = clip(0xf0ae49f5)},
    {.name = "Twerk moves A", .id = clip(0xfd8a8c8d, 0x483be753)},
    {.name = "Twerk moves B", .id = clip(0xfd8a8c8d, 0xeb9fae18)},
    {.name = "Twerk moves C", .id = clip(0x4df70cd4, 0x369043fc)},
    {.name = "Twerk moves D", .id = clip(0xffd974c1, 0x95b699b)},
    {.name = "Twerk (stage) moves", .id = clip(0xae8ade42, 0x483be753)},
    {.name = "Twerk (booth) moves", .id = clip(0xf3551da3, 0xeb9fae18)},
    {.name = "Twerk (railing) moves", .id = clip(0x256dd1b2, 0xeb9fae18)},
    {.name = "Show-off twerk", .id = clip(0x7848d6a1, 0x3e476e49)},
    {.name = "Show-off twerk (low)", .id = clip(0x7848d6a1, 0xeeb69f47)},
    {.name = "Show-off twerk (male)", .id = clip(0x7848d6a1, 0x4075c7f5)},
    {.name = "Male twerk (low)", .id = clip(0x7848d6a1, 0xe40fc06b)},
    {.name = "Twerk tease", .id = clip(0xfb0ee537, 0xdfad277e)},
    {.name = "Club twerk A", .id = clip(0x7fa102d9, 0xce1df4a)},
    {.name = "Club twerk B", .id = clip(0x7fa102d9, 0x1736f3f4)},
    {.name = "Club twerk C", .id = clip(0x7fa102d9, 0xcf73e46f)},
    {.name = "Club twerk (male)", .id = clip(0x7fa102d9, 0x72f2bb8e)},
};

constexpr CatalogEntry privateDance[] = {
    {.name = "Private dance", .id = clip(0xdb490a65, 0xc22389b)},
    {.name = "Private dance twerk", .id = clip(0xe5d16d9d, 0xb6ecd980)},
    {.name = "Private dance tease", .id = clip(0xe5d16d9d, 0xb17d5d86)},
};
constexpr CatalogGroup adult[] = {
    {.name = "Sexy", .entries = sexy},
    {.name = "Strip club", .entries = stripClub},
    {.name = "Twerk", .entries = twerk},
    {.name = "Private dance", .entries = privateDance},
};

constexpr CatalogGroup all[] = {
    {.name = "Club", .entries = club},         {.name = "Dances", .entries = dances}, {.name = "Fun", .entries = fun},
    {.name = "Gestures", .entries = gestures}, {.name = "Party", .entries = party},
};

} // namespace

const List<const CatalogGroup> clipGroups = all;
const List<const CatalogGroup> adultClipGroups = adult;
