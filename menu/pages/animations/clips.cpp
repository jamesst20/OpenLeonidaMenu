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

constexpr CatalogGroup all[] = {
    {.name = "Club", .entries = club},         {.name = "Dances", .entries = dances}, {.name = "Fun", .entries = fun},
    {.name = "Gestures", .entries = gestures}, {.name = "Party", .entries = party},
};

} // namespace

const List<const CatalogGroup> clipGroups = all;
