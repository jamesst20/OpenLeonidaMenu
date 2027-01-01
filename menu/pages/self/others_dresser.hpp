#pragma once

#include "common/outfit_queue.hpp"

/* Whose clothes fit somebody, also the player. Their body decides, so that it is right for who wears nothing or
 * something of the others. Anyone when the menu cannot tell. */
ol::MadeFor fitOf(const ol::Person &person);

/* Whether the menu may change the clothes of somebody else. */
bool mayBeDressed(const ol::Person &person);

/*
 * Changes the clothes of everybody but the player, one after the other. Most garments only make room for another one,
 * or go when an undo gives back what was worn before them. When the game refuses or drops one, they get the old one
 * back.
 */
class OthersDresser {
  public:
    static constexpr int32_t most = OutfitQueue::most;

    /* What is in a slot, or will be soon. */
    [[nodiscard]] ol::ClothesPiece pieceIn(const ol::Person &person, ol::ClothesSlot slot) const;

    /* Returns false when it is made for others. */
    bool putOn(const ol::Person &person, const ol::ClothesPiece &piece);

    /* For tattoos, beards, make-up, hats, sunglasses and masks. Other garments stay on. */
    void clear(const ol::Person &person, const ol::ClothesPiece &piece);

    /* One of the whole outfits of their model. Returns false when it does not have this one. */
    bool wear(const ol::Person &person, uint32_t variant);

    /* Call it before somebody else changes all that they wear. */
    void rememberOwn(const ol::Person &person);

    /* These return false when there is nothing to give back. */
    bool undo(const ol::Person &person);
    bool giveBackOwn(const ol::Person &person);

    void frame();

    /* Lets go of the outfits that are kept for them. Returns false while somebody still changes. */
    bool stop();

    /* After the game has unloaded everything by itself. */
    void forget() {
        customers_.clear();
        outfits_.forget();
    }

  private:
    static constexpr int32_t mostWishes = 64;
    static constexpr int32_t mostWorn = 128;

    struct Customer {
        ol::Person person;
        uint64_t model = 0;
        ol::Outfit own; /* before the first change; loaded */
        FixedList<ol::ClothesPiece, mostWishes> wishes;
        FixedList<ol::ClothesPiece, mostWorn> before; /* the last change of single pieces */
        uint32_t changedAt = 0;                       /* a frame, or 0 when there is nothing to look at */
        bool wasDressed = false;                      /* before that change */
        bool lostClothes = false;                     /* the game dropped some in an earlier one */
        bool mayHaveOtherModel = false;               /* from a whole outfit */

        [[nodiscard]] bool isStill(const ol::Person &other) const {
            return person == other && (mayHaveOtherModel || model == other.model());
        }
    };

    [[nodiscard]] const Customer *find(const ol::Person &person) const;

    /* A new one if need be. nullptr when all places are taken by people who still wait. */
    Customer *open(const ol::Person &person);
    Customer *makeRoom();
    void close(int32_t index);
    void closeGone();

    static void wish(Customer &customer, const ol::ClothesPiece &piece);
    static bool wishBefore(Customer &customer);
    static void change(Customer &customer);
    void check(Customer &customer);

    FixedList<Customer, most> customers_;
    OutfitQueue outfits_;
};

extern OthersDresser othersDresser;
