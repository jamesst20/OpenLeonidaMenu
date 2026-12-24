#include "teleport/scenes.hpp"

using namespace ol;

namespace {

/* The names are the game's own. The player lands on the ground at the first thing of each scene. */
constexpr HiddenMap scene(const char *name, const char *part, float x, float y) {
    return {.name = name, .id = hashOf(part), .floor = {.x = x, .y = y, .z = HiddenMap::noHeight}};
}

constexpr HiddenMap scenes[] = {
    scene("Beach party 1", "beach_party_lrg_01", -6766.0F, 4107.0F),
    scene("Beach party 2", "beach_party_lrg_02", -7144.0F, 3150.0F),
    scene("Beach party 3", "beach_party_lrg_03", -6754.0F, 3850.0F),
    scene("Beach party 4", "beach_party_lrg_05", -4353.0F, -7418.0F),
    scene("Beach party 5", "beach_party_sml_04", -5762.0F, -6701.0F),
    scene("House party", "ss_42_house_party", -1349.0F, -743.0F),
    scene("Rooftop party", "vi_17_rooftop_party", 284.0F, 1117.0F),
    scene("Ladies' night", "tw10_04_ladies_night", -6361.0F, 3591.0F),
    scene("Barbecue at the tiki bar", "ky_49_cal_tiki_bbq", -2954.0F, -6681.0F),
    scene("Camp at the race track", "lo_rtrk_04_camping", -6218.0F, 1665.0F),
    scene("Yard sale 1", "ec_yardsale_04", -1483.0F, 2706.0F),
    scene("Yard sale 2", "ky_34_yard_sale", -2188.0F, -5513.0F),
    scene("Yard sale 3", "tw10_02b_ec_yardsale01", -6343.0F, 2832.0F),
    scene("Crashed plane", "ma_mar_02_kf_crashedplane", -3015.0F, -3874.0F),
    scene("Burning ruins", "fh_shl_01_ruins_01_burning", -5331.0F, 6689.0F),
    scene("Roadblock at the bridge", "ky_24_bridge_roadblock", -3416.0F, -6827.0F),
    scene("Drive-by", "nm_24_driveby", -770.0F, 926.0F),
    scene("Smashed container", "po_02c_smash_container", 1413.0F, -540.0F),
    scene("Memorial", "tr_sby_01_igm_memorial", -2707.0F, -4725.0F),
    scene("Ghost hotel", "ec_ghost_hotel", -652.0F, 663.0F),
    scene("Biker bar hideout", "lo_lkl_04_fcbikerbar_active", -2038.0F, 3915.0F),
    scene("Rusty anchor hideout", "ky_27b_rustyanchor_active", -2271.0F, -5263.0F),
    scene("Exotic animal dealers", "ky_42_criminalexoticanimals_active", -2461.0F, -5971.0F),
    scene("Chop shop", "ss_50_vehiclechopshop_active", -1450.0F, -1337.0F),
    scene("Bowling alley hideout", "tw10_03_bowling_active", -6348.0F, 3213.0F),
    scene("Van garage", "tw10_04d_koltvangarage_active", -6512.0F, 3544.0F),
    scene("Stash house", "tw10_07b_koltstashhouse_active", -6349.0F, 4306.0F),
    scene("Car theft ring", "vi_13_cartheftring_active", 120.0F, 315.0F),
    scene("Hangar of the owner", "nb_lel_01_hangar_bought", -770.0F, 4367.0F),
};

static_assert(sizeof(scenes) / sizeof(scenes[0]) <= MapGroup::most, "the page has too few rows");

} // namespace

const List<const HiddenMap> worldScenes = scenes;
