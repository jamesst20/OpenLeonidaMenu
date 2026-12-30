#pragma once

#include "common/fixed_list.hpp"

/* Whether an outfit is not for a scene of a mission, where somebody may be in their underwear. */
bool isEverydayOutfit(const char *name);

/* Dresses one person after the other in whole outfits, as these have to load. */
class OutfitQueue {
  public:
    static constexpr int32_t most = 50;
    static constexpr uint32_t anyVariant = 0; /* any of the everyday ones of their model */

    /* A quiet one says nothing when the model has no such clothes, as animals. */
    void add(const ol::Person &person, uint32_t variant, bool isQuiet = false) {
        waiting_.add({.person = person, .variant = variant, .isQuiet = isQuiet});
    }

    /* One that somebody wore before. */
    void add(const ol::Person &person, const ol::Outfit &outfit) { waiting_.add({.person = person, .outfit = outfit}); }

    /* Drops those that did not start yet. */
    void clear() { waiting_.clear(); }

    /* Call it every frame. */
    void update();

    [[nodiscard]] bool isBusy() const { return loading_ || !waiting_.isEmpty(); }

    void forget() { *this = {}; }

  private:
    struct Order {
        ol::Person person;
        uint32_t variant = anyVariant;
        ol::Outfit outfit;
        bool isQuiet = false;
    };

    void startNext();

    FixedList<Order, most> waiting_;
    ol::Person person_;
    ol::Outfit loading_;
    uint32_t since_ = 0;
};
