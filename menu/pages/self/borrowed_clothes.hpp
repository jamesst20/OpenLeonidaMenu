#pragma once

#include "ol/ol.hpp"

/* The clothes of whoever a character looks like. The game saves what the player wears, so the own clothes stay in the
 * settings of the menu until they come back. */
class BorrowedClothes {
  public:
    [[nodiscard]] constexpr ol::List<uint32_t> numbers() { return numbers_; }

    /* Whether the own clothes wait to come back. */
    [[nodiscard]] bool areOn() const { return numbers_[0] != 0; }

    /* Puts on everything that somebody wears. */
    void putOn(const ol::Outfit &outfit);

    /* The same after a start or a saved game. What the player has changed since then stays, unless the save is from
     * before, as they have their own clothes on then. */
    void putOnAgain(const ol::Outfit &outfit);

    void giveBack();

  private:
    static constexpr int32_t mostPieces = 32;

    void rememberOwn();
    [[nodiscard]] bool isOwn(const ol::ClothesPiece &piece) const;
    [[nodiscard]] int32_t size() const { return static_cast<int32_t>(numbers_[0]) - 1; }

    uint32_t numbers_[1 + (mostPieces * 2)] = {}; /* one more than there are pieces, then each with its style */
};
