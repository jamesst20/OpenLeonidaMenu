#pragma once

#include "common/parts.hpp"

/* Gives other people the body and the clothes of the player, whatever they were before. They have to load first. */
class Lookalike {
  public:
    void dress(const ol::Person &person) { waiting_.add(person); }

    void update();
    void forget() { *this = {}; }

    static constexpr auto needs =
        ol::listOf<menu::addresses::partLists, menu::addresses::partListLoad, menu::natives::partListOpen,
                   menu::natives::partListClose, menu::natives::partListCopyWorn, ol::natives::outfitLoaded,
                   ol::natives::pedWear>;

  private:
    void load();
    void finish();

    FixedList<ol::Person, 16> waiting_;
    PartList list_; /* open while the look loads */
    ol::Outfit look_;
    uint32_t since_ = 0;
};
