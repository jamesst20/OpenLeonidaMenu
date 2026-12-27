#pragma once

#include "ol/person.hpp"

/* The one with the controller:
 *
 *     Player::current().heal();
 *     Player::current().addMoney(500);
 *     Player::current().inventory().giveItem(ItemId::Parachute);
 */

namespace ol {

enum class Account : uint8_t { Cash, Bank };

/* Where a teleport ends. */
enum class Arrival : uint8_t {
    Exact,   /* at the position, also in the air */
    Ground,  /* on the ground or water there, or else back to the start; a height within 100 m or so is enough */
    OnFloor, /* only where there is something to stand on, or else back to the start */
};

class Player : public Person {
  public:
    using Person::Person;

    /* Characters and story moments change who it is, so ask again in every frame. Empty in loading screens. */
    static Player current();

    /* The vehicle they are in, or else the one they used last. */
    [[nodiscard]] Vehicle lastVehicle() const;

    /* Loads the world there and goes, with the vehicle they are in. This takes a moment. Returns false while they
     * are still on the way to another place. */
    static bool teleport(const Vec3 &position, Arrival arrival = Arrival::Exact);
    [[nodiscard]] static bool isTeleporting();

    /* To where the last teleport started. That is a teleport too, so the next time goes forth again. Returns false when
     * there was none, or while they are still on the way. */
    static bool teleportBack();

    /* From 0 to mostStars. */
    static constexpr int32_t mostStars = 6;
    [[nodiscard]] int32_t wantedLevel() const;
    void setWantedLevel(int32_t stars) const;

    /* These return false when the game refuses, which includes taking more than there is. */
    [[nodiscard]] int64_t money(Account account = Account::Cash) const;
    bool addMoney(int64_t amount, Account account = Account::Cash) const;
    bool takeMoney(int64_t amount, Account account = Account::Cash) const;

    /* The game takes limited amounts at once, and the bank has a limit too. */
    [[nodiscard]] int64_t mostToAdd(Account account = Account::Cash) const;

    static constexpr auto teleportNeeds =
        listOf<natives::entitySetPosition, natives::entityFreeze, natives::sceneFocus, natives::sceneLoad,
               natives::sceneStop, natives::focusClear, natives::surfaceHeight>;
    static constexpr auto wantedNeeds =
        listOf<natives::wantedLevel, natives::wantedSet, natives::wantedClear, natives::wantedEndChase,
               natives::wantedEndSearch, natives::wantedForgetCrimes, natives::wantedMax, natives::wantedPoints,
               natives::wantedSetMaxPoints>;
    static constexpr auto moneyNeeds =
        listOf<addresses::inventoryOf, addresses::inventoryBalance, addresses::moneyAdd, addresses::moneyReward,
               addresses::moneyPlan, addresses::moneyTransaction, addresses::moneyApply, addresses::moneyCommit,
               addresses::moneyCancel, addresses::moneyDiscard, addresses::moneyChange, addresses::itemCatalog,
               addresses::gameFree, values::cashReward, values::bankReward>;
};

} // namespace ol
