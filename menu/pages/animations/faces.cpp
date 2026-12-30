#include "animations/faces.hpp"

using namespace ol;

namespace {

constexpr CatalogEntry stays(const char *name, uint32_t face) {
    return {.name = name, .id = face};
}

constexpr CatalogEntry clipOf(const char *name, uint32_t file, const char *clip) {
    return {.name = name, .id = (static_cast<uint64_t>(file) << 32U) | textKeyOf(clip)};
}

/* The three files with the clips that fit everybody. */
constexpr CatalogEntry reaction(const char *name, const char *clip) {
    return clipOf(name, 0x1fab9236, clip);
}
constexpr CatalogEntry gesture(const char *name, const char *clip) {
    return clipOf(name, 0x85205e2a, clip);
}
constexpr CatalogEntry detail(const char *name, const char *clip) {
    return clipOf(name, 0x90a9c8c9, clip);
}

/* --- Until the face is normal again ---------------------------------------------------------- */

constexpr CatalogEntry happy[] = {
    stays("Content", 0xa13fa7cf),   stays("Happy", 0x2c823f84),     stays("Excited", 0xb64f4133),
    stays("Approving", 0xe95852a1), stays("Confident", 0x0053d38f), stays("Awkward smile", 0xece37c28),
};

constexpr CatalogEntry angry[] = {
    stays("Irritated", 0xc51610d7),    stays("Angry", 0x08322eb1),   stays("Furious", 0xbc76d2d9),
    stays("Disapproving", 0x29ead293), stays("Judging", 0x5a2c5d10), stays("Angry and hurt", 0xab85d7c4),
    stays("Fighting", 0xad95aeba),
};

constexpr CatalogEntry sad[] = {
    stays("Sad", 0x45614007),
    stays("Worried", 0x1a465006),
    stays("Bored", 0x6392ff7a),
    stays("Disgusted", 0x4292f843),
};

constexpr CatalogEntry scared[] = {
    stays("Cautious", 0xb903d7c6), stays("Nervous", 0xd9af07f8),      stays("Scared", 0xdd86aa56),
    stays("Panicked", 0xde533bc6), stays("Cowering", 0x39e0226d),     stays("Under fire", 0x3817c516),
    stays("Shocked", 0x99f9397b),  stays("In disbelief", 0x9f1828e7),
};

constexpr CatalogEntry hurt[] = {
    stays("Hurt", 0x6f4c55a2),         stays("Badly hurt", 0x1b5ee309),     stays("Sick", 0x330402d1),
    stays("Burning eyes", 0x57a6b3f3), stays("Electric shock", 0x6a5285b0), stays("Drowning", 0x5394da0f),
};

constexpr CatalogEntry tired[] = {
    stays("Tired", 0x8f43e955),     stays("Exhausted", 0xb0f8f6d3),      stays("Asleep", 0x0b416790),
    stays("Dazed", 0xd408bb55),     stays("Half conscious", 0xc59c8840), stays("Tipsy", 0xb4c5105c),
    stays("Drunk", 0xb0ae0236),     stays("Very drunk", 0xa22aae19),     stays("Stoned", 0x613d6a32),
    stays("On a high", 0x46af9c4f), stays("Twitchy", 0xd09d05c2),
};

constexpr CatalogEntry busy[] = {
    stays("Curious", 0xd2e19126),          stays("Concentrating", 0x9c974c06),
    stays("Meditating", 0x98119880),       stays("Eyes closed", 0x50425244),
    stays("Aiming", 0x271639e1),           stays("Left eye closed", 0x83ac72a9),
    stays("Right eye closed", 0x028b7390), stays("Dancing calmly", 0x561c881b),
    stays("Dancing wildly", 0xa2f51d8d),   stays("Headbanging", 0x182ef20b),
    stays("Working out", 0x0a5a9665),      stays("Lifting weights", 0x9cb6522f),
    stays("Showing muscles", 0x7e3ee4a6),  stays("Struggling", 0x2146b56a),
    stays("In the wind", 0xe6a7b7d4),      stays("Holding the breath", 0x45b7bcad),
};

/* --- Once ------------------------------------------------------------------------------------ */

constexpr CatalogEntry friendlyOnce[] = {
    gesture("Smile", "gm_mi_facehappy_01"),
    detail("Broad smile", "gm_opensmile_big_02"),
    detail("Smile with the mouth closed", "gm_closed_smile_01"),
    detail("Smirk", "gm_smirk_01"),
    detail("Crooked smirk", "gm_smirk_r_01"),
    reaction("Approval", "gm_os_approving_01"),
    detail("Cheer", "gm_cheer_01"),
    reaction("Happy surprise", "gm_os_surprised_happy_02"),
    reaction("Relief", "gm_os_relief_01"),
    gesture("Blow a kiss", "gm_mi_facekiss_01"),
};

constexpr CatalogEntry angryOnce[] = {
    reaction("Annoyance", "gm_os_annoyed_03"),
    reaction("Flash of anger", "gm_os_angry_03"),
    gesture("Outburst of rage", "gm_mi_faceangry_extreme_01"),
    reaction("Angry surprise", "gm_os_surprised_angry_01"),
    reaction("Disapproval", "gm_os_disapproving_04"),
    reaction("Look down on somebody", "gm_os_judgy_01"),
    detail("Sneer", "gm_sneer_01"),
    detail("Snarl", "gm_snarl_01"),
    detail("Bare the teeth", "gm_st_bareteeth_01"),
    detail("Grit the teeth", "gm_gritteeth_03_long"),
    detail("Clench the jaw", "gm_jawclench_02"),
};

constexpr CatalogEntry shockedOnce[] = {
    reaction("Mild surprise", "gm_os_surprised_mild_01"),
    reaction("Scared surprise", "gm_os_surprised_scared_01"),
    reaction("Startled", "gm_os_flinch_startled_01"),
    reaction("Flinch", "gm_os_flinch_01"),
    reaction("Recoil in shock", "gm_os_recoilshocked_02"),
    reaction("Appalled", "gm_os_appalled_02"),
    detail("Jaw drops", "gm_mouthopen_browsup_01"),
    detail("Gasp in panic", "gm_panic_mouthopen_01"),
    gesture("Confusion", "gm_mi_faceconfused_01"),
    reaction("Disgust", "gm_os_disgust_long_01"),
    detail("Wrinkle the nose", "gm_nosewrinkle_upperlipraise_01"),
    detail("Yuck, tongue out", "gm_grosstongueout_01"),
};

constexpr CatalogEntry painOnce[] = {
    reaction("Moment of sadness", "gm_os_sad_01"),
    reaction("Wince", "gm_os_painwincemedium_02"),
    reaction("Pain", "gm_os_painmedium_01"),
    reaction("Agony", "gm_os_painextreme_06"),
    detail("Bear the pain, eyes closed", "gm_pained_eyesclosed_01"),
    reaction("Hit on the head", "gm_os_painhitheadmedium_01"),
    reaction("Hit in the stomach", "gm_os_painhitstomachmedium_01"),
    detail("Grimace", "gm_grimmace_01_long"),
    detail("Strain", "gm_straining_01"),
    detail("Choke", "gm_choke_01"),
    detail("Choke, eyes rolled back", "gm_choke_eyesrolledback_01"),
    detail("Feel sick", "gm_feelingsick_02"),
};

constexpr CatalogEntry eyesOnce[] = {
    gesture("Raise the eyebrows", "gm_mi_browsup_01"),
    gesture("Raise the left eyebrow", "gm_mi_browup_l_01"),
    gesture("Raise the right eyebrow", "gm_mi_browup_r_01"),
    detail("Wiggle the eyebrows", "gm_browswave_01"),
    gesture("Frown", "gm_mi_browsdown_01"),
    gesture("Pleading eyebrows", "gm_mi_browsinup_01"),
    gesture("Wide eyes", "gm_mi_eyeswide_01"),
    gesture("Squint", "gm_mi_eyessquint_01"),
    detail("Suspicious squint", "gm_judgyeyesquint_01"),
    detail("Wink with the left eye", "gm_extremesquint_01_l"),
    detail("Wink with the right eye", "gm_extremesquint_01_r"),
    gesture("Squeeze the eyes shut", "gm_mi_eyessqueezedclosed_01"),
    detail("Glance up", "gm_dart_up_01"),
    detail("Glance down", "gm_dart_down_01"),
    detail("Glance left", "gm_dart_l_01"),
    detail("Glance right", "gm_dart_r_01"),
    detail("Look around, lost", "gm_unfocused_lookaround_03"),
};

constexpr CatalogEntry mouthOnce[] = {
    detail("Talk without a sound", "gm_talking_01_m"),
    detail("Stick the tongue out", "gm_tongueout_01"),
    detail("Lick the teeth", "gm_teethlick_01"),
    detail("Bite the lip", "gm_lipbite_01"),
    gesture("Press the lips together", "gm_mi_lippress_01"),
    detail("Purse the lips", "gm_pursedlips_asymm_l_01"),
    detail("Puff the cheeks", "gm_cheekspuff_high_01"),
    detail("Blow", "gm_blow_01_m"),
    detail("Chew", "gm_chewing_mouthclosed_r_01"),
    detail("Chew and swallow", "gm_chewing_swallow_01"),
    detail("Gulp", "gm_gulp_02"),
    detail("Sniff", "gm_sniffling_01"),
    reaction("Yawn", "gm_os_yawnlong_01"),
    detail("Breathe heavily", "gm_heavybreath_browsup_and_down_01"),
    detail("Stretch the jaw", "gm_jawstretch_01"),
    detail("Shift the jaw", "gm_jawshift_02"),
    gesture("Shrug with the mouth", "gm_mi_shrug_01"),
};

constexpr CatalogGroup groups[] = {
    {.name = "Happy", .entries = happy},
    {.name = "Angry", .entries = angry},
    {.name = "Sad", .entries = sad},
    {.name = "Scared", .entries = scared},
    {.name = "Hurt or sick", .entries = hurt},
    {.name = "Tired, drunk or high", .entries = tired},
    {.name = "Busy", .entries = busy},
    {.name = "Once: happy", .entries = friendlyOnce},
    {.name = "Once: angry", .entries = angryOnce},
    {.name = "Once: surprise and disgust", .entries = shockedOnce},
    {.name = "Once: pain and sadness", .entries = painOnce},
    {.name = "Once: eyes and eyebrows", .entries = eyesOnce},
    {.name = "Once: mouth and nose", .entries = mouthOnce},
};

} // namespace

const List<const CatalogGroup> faceGroups = groups;
