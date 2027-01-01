#pragma once

#include "ol/clothes.hpp"

/* Lets one piece look like another one, on everybody who wears it, such as the head of a character like that of
 * somebody else. For the game it stays what it is: in the wardrobe, in shops and in a save. It shows once the wearer is
 * dressed again. */

namespace ol {

class Disguise {
  public:
    /* Something that a piece says about its wearer. */
    struct Trait {
        uint32_t key = 0;
        List<const uint32_t> values;
    };

    /* What the pieces say that it adds to those of the game. */
    static constexpr uint32_t mark = textKeyOf("ol_disguise");

    enum class Result : uint8_t {
        Done,
        NoRoomYet,   /* the game needs the room now, so try again a little later */
        UsedUp,      /* there were too many different disguises since the game was started */
        NotPossible, /* the game does not know the piece, or somebody else changed it */
    };

    /* `as` is a piece that the game knows now, and may forget afterwards. An empty one makes the piece invisible. The
     * traits go before those of `as`. The piece stays as it is unless it is done. An `as` that shows nothing itself can
     * show another piece `with` it, such as a beard on somebody who wears none. */
    static Result put(const ClothesPiece &piece, const ClothesPiece &as, List<const Trait> traits,
                      const ClothesPiece &with = {});

    static bool isOn(uint32_t piece) { return of(piece) != 0; }

    /* The disguise that a piece has on, or 0. */
    static uint32_t of(uint32_t piece);

    /* Gives a piece its own look back. */
    static void remove(uint32_t piece);

    /* Puts on again what of() returned for the same piece, which always works. */
    static void putBack(uint32_t piece, uint32_t disguise);

    /* Gives every piece its own look back, also what an earlier build of the menu left behind. */
    static void removeAll();

    static constexpr auto needs = listOf<addresses::outfitPieces, addresses::outfitPieceFind, addresses::outfitPieceAdd,
                                         addresses::outfitPieceLock, addresses::lockEnter, addresses::lockLeave>;
};

/* The piece that it is a colour or a picture of: the plain one of its kind. */
ClothesPiece rootOf(const ClothesPiece &piece);

/* All that a piece and its patterns say under a key, in `room`. Returns what was used of the room. */
List<uint32_t> traitOf(const ClothesPiece &piece, uint32_t key, List<uint32_t> room);

} // namespace ol
