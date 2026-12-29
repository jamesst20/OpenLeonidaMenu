#pragma once

#include "ol/ol.hpp"

/*
 * The ties for the bodies of men, which no shop has. The game only knows one while an outfit that it belongs to is
 * loaded, so somebody else's outfit is borrowed for as long as the tie is worn.
 *
 * The Dresser borrows what it puts on. Nobody else has to.
 */
class LentTies {
  public:
    static constexpr int32_t count = 13;

    enum class Answer : uint8_t { Ready, Wait, Failed };

    /* None, and then a name for each one. */
    [[nodiscard]] static ol::Names names();

    /* From 1, or 0 for any other piece. */
    [[nodiscard]] static int32_t numberOf(const ol::ClothesPiece &piece);

    /* Also while the game does not know it. */
    [[nodiscard]] static ol::ClothesPiece at(int32_t number);

    /* The same tie, in the way that it goes with a jacket, or without one. */
    [[nodiscard]] static ol::ClothesPiece fitted(const ol::ClothesPiece &tie, const ol::ClothesPiece &jacket);

    /* Ask in each frame until it is ready or failed. The user is told why it failed. */
    Answer borrow(const ol::ClothesPiece &tie);

    /* Gives back what nobody wears any more. Not while clothes are on their way to somebody. */
    void returnUnused();

    /* Takes a tie off somebody who still wears one. Returns false when there is nobody, or when they cannot change. */
    [[nodiscard]] bool takeBack() const;

    [[nodiscard]] bool isAnyLent() const;

    /* After the game has unloaded everything by itself. */
    void forget() { *this = {}; }

  private:
    struct Loan {
        ol::Outfit outfit;
        uint32_t start = 0;
        ol::Person wearer;
    };

    static void giveBack(Loan &loan);

    Loan loans_[count]; /* one for each tie */
};

extern LentTies lentTies;
