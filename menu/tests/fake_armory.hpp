#pragma once

#include "fake_magazines.hpp"
#include "game.hpp"

#include "ol/ol.hpp"

#include <cstring>
#include <deque>
#include <map>
#include <vector>

/* What the game knows about weapons, whether somebody has them or not. */
class FakeArmory {
  public:
    struct Step {
        float from;
        float left;
    };

    struct Gun {
        uint32_t shot = 4; /* a bullet */
        float damage = 0.0F;
        int32_t pellets = 1;
        std::vector<Step> loss;
        float reach = 250.0F;
        float shake = 0.4F;
        float weight = 1.0F;
        float damageFactor = 1.0F;
        float rangeFactor = 1.0F;
        int32_t fixedRounds = 0;
        std::vector<uint32_t> parts; /* that fit */
    };

    FakeArmory() {
        current_ = this;
        ol::test::put(menu::addresses::weaponFind, find);
        ol::test::put(menu::values::weaponKind, 0x28);
        ol::test::put(menu::values::weaponKindData, 0x10);
    }

    FakeArmory(const FakeArmory &) = delete;
    FakeArmory &operator=(const FakeArmory &) = delete;

    void add(ol::Weapon weapon, const Gun &gun) {
        Record &record = records_[weapon];
        record.gun = gun;
        record.connect();
    }

  private:
    template <size_t size> struct Block {
        alignas(8) uint8_t bytes[size] = {};

        template <typename T> void put(size_t place, const T &value) {
            std::memcpy(bytes + place, &value, sizeof value);
        }
    };

    struct Record {
        Gun gun;
        ol::test::FakeStatistics ofWeapon;
        ol::test::FakeStatistics ofItem;
        Block<0x30> asset;
        Block<0x80> item;
        Block<0x120> kind;
        Block<0x440> data;
        Block<0x60> aim;
        Block<0x60> mode;
        Block<0x20> shot;
        Block<0x20> ammo;
        Block<0x50> ammoData;
        Block<0x20> loss;
        Block<0x20> lossData;
        const void *modes[1] = {};

        static const void *at(const auto &block) { return block.bytes; }

        void connect() {
            ofWeapon.add(ol::Statistic::Weight, gun.weight);
            if (gun.fixedRounds > 0) {
                ofWeapon.add(ol::Statistic::Rounds, gun.fixedRounds);
            }
            ofItem.add(ol::Statistic::DamageFactor, gun.damageFactor);
            ofItem.add(ol::Statistic::RangeFactor, gun.rangeFactor);
            asset.put(0x10, at(item));
            asset.put(0x28, at(kind));
            item.put(0x50, static_cast<uint32_t>(gun.parts.size()));
            item.put(0x58, static_cast<const void *>(gun.parts.data()));
            item.put(0x74, ofItem.count());
            item.put(0x78, ofItem.list());
            kind.put(0x10, at(data));
            kind.put(0x24, 1.0F);
            kind.put(0x60, at(aim));
            kind.put(0x108, static_cast<const void *>(modes));
            kind.put(0x110, uint16_t{1});
            data.put(0x1a4, gun.reach);
            data.put(0x434, ofWeapon.count());
            data.put(0x438, ofWeapon.list());
            aim.put(0x58, gun.shake);
            modes[0] = at(mode);
            mode.put(0x10, at(shot));
            mode.put(0x30, at(ammo));
            shot.put(0x18, gun.damage);
            shot.put(0x1c, gun.shot);
            ammo.put(0x10, at(ammoData));
            ammoData.put(0x4c, gun.pellets);
            if (!gun.loss.empty()) {
                mode.put(0x58, at(loss));
                loss.put(0x10, at(lossData));
                lossData.put(0x10, static_cast<const void *>(gun.loss.data()));
                lossData.put(0x18, static_cast<uint16_t>(gun.loss.size()));
            }
        }
    };

    static uintptr_t find(ol::Weapon weapon) {
        const auto found = current_->records_.find(weapon);
        return found == current_->records_.end() ? 0 : reinterpret_cast<uintptr_t>(found->second.asset.bytes);
    }

    static inline FakeArmory *current_ = nullptr;

    std::map<ol::Weapon, Record> records_; /* which never moves them */
};
