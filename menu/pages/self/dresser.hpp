#pragma once

#include "common/fixed_list.hpp"
#include "self/lent_ties.hpp"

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

    /* Makes the changes once the game is done with the ones before. They wait for a tie that has to be lent first. */
    void frame();

    /* Takes the ties that are lent off whoever wears them. Call it in each frame until none is lent any more. */
    void takeBackTies();

    /* Drops what was picked but is not on its way yet. */
    void forget() {
        wanted_.clear();
        isUndoing_ = false;
    }

    /* Whether something was picked that is not on its way yet. */
    [[nodiscard]] bool isWaiting() const { return !wanted_.isEmpty(); }

    /* Whether the player may not wear yet what was picked last. */
    [[nodiscard]] bool isBusy() const;

    /* Counts the changes, so that others notice them. */
    [[nodiscard]] uint32_t changes() const { return changes_; }

  private:
    using Pieces = FixedList<ol::ClothesPiece, ol::mostClothesOnPerson>;

    /* Whom something was picked for. They may be somebody else by the time that a tie is there. */
    struct Wearer {
        ol::Handle handle;
        uint64_t model = 0;

        friend bool operator==(const Wearer &a, const Wearer &b) = default;
    };

    static Wearer wearer();

    void want(const ol::ClothesPiece &piece);
    [[nodiscard]] ol::ClothesPiece nextJacket() const;
    void fitTie();
    [[nodiscard]] LentTies::Answer borrowTie() const;

    Pieces wanted_; /* without an id for a slot to empty */
    Wearer wantedFor_;
    Pieces before_;
    bool wasDressed_ = false; /* before the last change */
    bool isUndoing_ = false;
    ol::Person wornBy_; /* those from before */
    uint32_t busyAt_ = 0;
    uint32_t changes_ = 0;
};

extern Dresser dresser;
