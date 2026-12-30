#include "weapon/weapon.hpp"

#include "common/game_lists.hpp"
#include "common/natural_order.hpp"
#include "weapon/weapon_card.hpp"

using namespace ol;

/* Weapons with a look of their own, such as the gun of a character, in the same groups as the ordinary ones. */

namespace {

class VariantList {
  public:
    /* Names are copied: the game may move its texts. */
    List<const CatalogGroup> write() {
        variants_ = weaponVariants(room_);
        used_ = 0;
        groupCount_ = 0;
        for (const CatalogGroup &ordinary : weaponGroups()) {
            const int32_t first = used_;
            for (const CatalogEntry &weapon : ordinary.entries) {
                addVariantsOf(weapon);
            }
            if (used_ > first) {
                groups_[groupCount_++] = {
                    .name = ordinary.name,
                    .icon = ordinary.icon,
                    .entries = {&entries_[first], used_ - first},
                };
            }
        }
        return {groups_, groupCount_};
    }

    [[nodiscard]] const WeaponVariant &variantOf(const CatalogEntry &entry) const {
        return variants_[static_cast<int32_t>(entry.id)];
    }

  private:
    /* Sorts those of one weapon by their names. */
    void addVariantsOf(const CatalogEntry &weapon) {
        const int32_t first = used_;
        int32_t unnamed = 0;
        for (int32_t i = 0; i < variants_.size(); i++) {
            if (variants_[i].weapon != weaponOf(weapon)) {
                continue;
            }
            TextWriter name(names_[i]);
            if (const char *own = nameOf(variants_[i])) {
                name.append(own);
            } else {
                name.append(weapon.name, " ", ++unnamed);
            }
            int32_t place = used_++;
            for (; place > first && comesBefore(names_[i], entries_[place - 1].name); place--) {
                entries_[place] = entries_[place - 1];
            }
            entries_[place] = {.name = names_[i], .id = static_cast<uint64_t>(i), .picture = weapon.picture};
        }
    }

    WeaponVariant room_[mostWeaponVariants];
    List<const WeaponVariant> variants_;
    char names_[mostWeaponVariants][64] = {};
    CatalogEntry entries_[mostWeaponVariants];
    int32_t used_ = 0;
    CatalogGroup groups_[weaponKinds];
    int32_t groupCount_ = 0;
};

VariantList list;

/* Some have another magazine than the ordinary gun. */
void writeFacts(PictureFacts &out, const CatalogEntry &entry) {
    WeaponCard{.weapon = list.variantOf(entry).weapon}.write(out);
}

void openGroups(const Page & /*page*/) {
    static Catalog catalog;
    catalog = {
        .groups = list.write(),
        .choose = [](const CatalogEntry &entry) { giveWeapon(list.variantOf(entry)); },
        .needs = needs<Inventory::weaponNeeds, weaponVariantNeeds>,
        .areNames = true,
        .factsOf = writeFacts,
    };
    catalog.open(variantsPage);
}

} // namespace

Page variantsPage = {.title = "Special weapons", .opened = openGroups, .keepsRows = true};
