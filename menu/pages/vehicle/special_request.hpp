#pragma once

#include "ol/ol.hpp"

/*
 * The garage script finds no item of its own for some vehicles, and then adds nothing. While this is there, it also
 * takes a related one:
 *
 *     if (const SpecialRequest request{garage.code(), true}) {
 *         garage.call(addVehicle, arguments);
 *     }
 *
 * It changes the script in memory. Use it around that one call only, in which the script makes the whole request.
 */
class SpecialRequest {
  public:
    /* The game may refuse a vehicle because of a part that it does not know as an item. Without the parts, the plate
     * has to be left out too, in the arguments of the call. */
    SpecialRequest(uintptr_t code, bool withParts);
    ~SpecialRequest();
    SpecialRequest(const SpecialRequest &) = delete;
    SpecialRequest &operator=(const SpecialRequest &) = delete;

    /* Whether the script is as expected. If not, nothing was changed. */
    explicit operator bool() const { return code_ != 0; }
    static bool isPossible(uintptr_t code);

  private:
    uintptr_t code_;
};

inline constexpr auto specialRequestNeeds = ol::listOf<menu::values::garageLookup, menu::values::garageParts>;
