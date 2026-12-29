#pragma once

#include "common/fixed_list.hpp"

/* Clothes as rows for a page: one for each kind of garment, with its colours to pick from in place. The texts are
 * copies, because the game can unload its own at any time. */

class Shelf {
  public:
    using Pieces = ol::List<const ol::ClothesPiece>;

    /* Puts pieces with a name on the shelf, in the order of the names. */
    void fill(Pieces pieces);

    /* Room for the pieces to put on it. They may stay there. */
    [[nodiscard]] ol::List<ol::ClothesPiece> room() { return pieces_; }

    /* The rows. The first one takes off what is in `emptied`, unless that is None. */
    ol::List<const ol::Item> rows(ol::ClothesSlot emptied);

    /* The same pieces, but choosing one takes it off. */
    ol::List<const ol::Item> rowsToTakeOff();

    /* For the pages with these rows: the garment in the colour that is chosen. */
    static ol::Texture pictureOf(const ol::Item &item);

  private:
    static constexpr int32_t mostRows = 256;
    static constexpr int32_t textRoom = 20000;

    /* Some pieces of the same name, next to each other in pieces_. */
    struct Garment {
        const char *name;
        int32_t first;
        int32_t count;
        int32_t chosen; /* the colour */
    };

    /* Returns a copy, or nullptr when there is no room left. */
    const char *keep(const char *text);
    const char *keepOnce(const char *name);

    void nameColours();

    static void choose(const ol::Item &item);
    static void putOn(const Garment &garment);
    static void changeColour(const ol::Item &item);
    static void takeOff(const ol::Item &item);

    [[nodiscard]] const ol::ClothesPiece &chosenOf(const Garment &garment) const {
        return pieces_[garment.first + garment.chosen];
    }

    /* Whether nothing has to take its place. */
    [[nodiscard]] bool canBeTakenOff(const ol::ClothesPiece &piece) const;

    [[nodiscard]] ol::Item rowOf(Garment &garment) const;
    void writeRows(bool showsWorn);

    ol::ClothesPiece pieces_[ol::mostClothesInSlot] = {};
    const char *colours_[ol::mostClothesInSlot + mostRows] = {}; /* those of each garment end with nullptr */
    FixedList<Garment, mostRows> garments_;
    ol::Item items_[mostRows + 1];
    ol::ClothesSlot emptied_ = ol::ClothesSlot::None;
    char texts_[textRoom] = {};
    int32_t textSize_ = 0;
};

extern Shelf shelf;
