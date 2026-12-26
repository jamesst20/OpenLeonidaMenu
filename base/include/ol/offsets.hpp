#pragma once

#include "ol/types.hpp"

/*
 * Game addresses, natives and values by name. They come from the JSON files in base/offsets and
 * menu/offsets, one per game version, and the loader picks the ones for the running game:
 *
 *     ol::natives::name,   ol::addresses::name,   ol::values::name      from base/offsets
 *     menu::natives::name, menu::addresses::name, menu::values::name    from menu/offsets
 */

namespace ol {

/* The place of an entry in the table of the running game. */
struct OffsetId {
    uint32_t index = 0; /* 0 for none */

    /* Whether the running game version has this entry. */
    [[nodiscard]] bool isKnown() const;

    /* What the table has for it, or 0 when it is not known for this version. */
    [[nodiscard]] uint64_t raw() const;
};

/* A function or variable of the game. */
struct AddressId : OffsetId {
    /* Where it is in the running game, or 0 when it is not known for this version. */
    [[nodiscard]] uintptr_t get() const { return raw(); }

    /* The function there, or nullptr: addresses::showHelp.function<void(void *, const char *)>() */
    template <typename Signature> [[nodiscard]] Signature *function() const {
        return reinterpret_cast<Signature *>(get());
    }

    /* The variable there, read anew on every use. Only for an address that is known. */
    template <typename T> [[nodiscard]] const volatile T &variable() const {
        return *reinterpret_cast<const volatile T *>(get());
    }
};

/* A plain number, such as a field's place in a structure. */
struct ValueId : OffsetId {
    /* An unknown one reads as 0, which is also a valid place, so check isKnown() or list it in the menu item's
     * `needs`. */
    [[nodiscard]] uint64_t get() const { return raw(); }
};

/* A list of entries that something cannot work without. */
template <int32_t size> struct OffsetList {
    OffsetId ids[size + 1] = {}; /* the last one is empty */
};

namespace detail {

constexpr OffsetList<1> asList(OffsetId id) {
    return {{id, {}}};
}

template <int32_t size> constexpr OffsetList<size> asList(const OffsetList<size> &list) {
    return list;
}

template <int32_t a, int32_t b> constexpr OffsetList<a + b> operator+(const OffsetList<a> &x, const OffsetList<b> &y) {
    OffsetList<a + b> all;
    for (int32_t i = 0; i < a; i++) {
        all.ids[i] = x.ids[i];
    }
    for (int32_t i = 0; i < b; i++) {
        all.ids[a + i] = y.ids[i];
    }
    return all;
}

template <auto... parts> inline constexpr auto joined = (asList(parts) + ...);

} // namespace detail

/* A named list, which can be part of others: constexpr auto personNeeds = listOf<modelNeeds, addresses::personAdd>; */
template <auto... parts> inline constexpr auto listOf = detail::joined<parts...>;

/* For the `needs` of a menu item: .needs(needs<personNeeds, menu::natives::setHealth>) */
template <auto... parts> inline constexpr const OffsetId *needs = detail::joined<parts...>.ids;

/* True when every entry in the list is known, and for a nullptr list. */
bool areKnown(const OffsetId *list);

} // namespace ol
