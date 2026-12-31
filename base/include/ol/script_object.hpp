#pragma once

#include "ol/native.hpp"
#include "ol/types.hpp"

/*
 * Objects of the game's own scripts, and calling their methods as other scripts do. For what no native does:
 *
 *     constexpr ScriptObject::Kind garage = {.id = 0x2c8cd7bd1508eaf5, .methods = 0xb9};
 *     constexpr ScriptObject::Method countPlaces = {.slot = 0x33, .code = menu::values::garageCountPlaces, ...};
 *
 *     const ScriptObject object = ScriptObject::service(0x472d68eb, garage);
 *     uint64_t places = 0;
 *     if (object.isReady() && object.has(countPlaces) && object.call(countPlaces, {}, &places)) {
 *         ...
 *     }
 *
 * The game moves its objects, so look for one again in every frame. A method gets what the script would give it and
 * checks nothing: wrong arguments can crash the game.
 */

namespace ol {

class ScriptObject {
  public:
    /* What it is, the same in every version of the game. */
    struct Kind {
        uint64_t id = 0;
        uint16_t methods = 0; /* how many there are */
    };

    struct Method {
        uint16_t slot = 0;
        ValueId code;        /* where it is in its program, which is different in every version */
        uint64_t starts = 0; /* its first 8 bytes */
    };

    static constexpr int32_t mostArguments = 16;

    constexpr ScriptObject() = default;

    /* One that a script offers to the others under a name. Empty when there is none, or when it is of another kind. */
    static ScriptObject service(uint32_t name, const Kind &kind);

    /* One of the same script that this one keeps at a place in itself, or an empty one. */
    [[nodiscard]] ScriptObject member(uint32_t place, const Kind &kind) const;

    explicit operator bool() const { return address_ != 0; }
    [[nodiscard]] uintptr_t address() const { return address_; }

    /* Whether the game has this method where it is expected. */
    [[nodiscard]] bool has(const Method &method) const;

    /* Where the code of a method is in memory, or 0 when it is not where it is expected. It is data for the game, which
     * a script brings along anew with every load. */
    [[nodiscard]] uintptr_t codeAddress(const Method &method) const;

    /* Whether its script can run something now. It can also when it is the one that runs, as the menu has its turn
     * after the script's own. If not, try again in the next frame. */
    [[nodiscard]] bool isReady() const;

    /* Returns false when it did not run to its end. `result` is for a method that gives one number back, and
     * the object itself is not one of the arguments. */
    bool call(const Method &method, List<const uint64_t> arguments, uint64_t *result = nullptr) const;

  private:
    constexpr ScriptObject(uintptr_t address, uint32_t script) : address_(address), script_(script) {}

    uintptr_t address_ = 0;
    uint32_t script_ = 0; /* the number of the one that it belongs to */
};

inline constexpr auto scriptObjectNeeds =
    listOf<addresses::scriptFind, addresses::scriptEnter, addresses::scriptInvoke, addresses::scriptContextPool,
           addresses::scriptPooledContextClass, addresses::scriptServices, addresses::scriptObjects,
           addresses::scriptThreadClass, addresses::inventoryLock, addresses::lockEnter, addresses::lockLeave,
           values::scriptVariable, values::scriptObjectsVariable>;

} // namespace ol
