#pragma once

#include "common/fixed_list.hpp"

/* Changes the clothes of the player. The game needs some frames for each change, so what is picked in the meantime is
 * put together. */

class Dresser {
  public:
    [[nodiscard]] static ol::Clothes clothes() { return ol::Player::current().clothes(); }

    /* What is in a slot, or will be soon. */
    [[nodiscard]] ol::ClothesPiece pieceIn(ol::ClothesSlot slot) const;

    void putOn(const ol::ClothesPiece &piece) { want(piece); }
    void takeOff(ol::ClothesSlot slot) { want({.id = 0, .slot = slot}); }

    /* Puts back what the player wore before the last change. */
    void undo();

    /* Makes the changes once the game is done with the ones before. */
    void frame();

    /* Counts the changes, so that others notice them. */
    [[nodiscard]] uint32_t changes() const { return changes_; }

  private:
    using Pieces = FixedList<ol::ClothesPiece, ol::mostClothesOnPerson>;

    void want(const ol::ClothesPiece &piece);

    Pieces wanted_; /* without an id for a slot to empty */
    Pieces before_;
    uint32_t changes_ = 0;
};

extern Dresser dresser;
