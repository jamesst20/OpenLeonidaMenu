#include "self/borrowed_clothes.hpp"

#include "common/fixed_list.hpp"
#include "self/dresser.hpp"
#include "self/lent_ties.hpp"

using namespace ol;

namespace {

using Garments = FixedList<ClothesPiece, mostClothesOnPerson>;

Garments garmentsOf(const Outfit &outfit) {
    static ClothesPiece room[mostClothesOnPerson];
    Garments found;
    for (const ClothesPiece &piece : piecesOf(outfit, room)) {
        if (isGarment(piece)) {
            found.add(piece);
        }
    }
    return found;
}

Garments wornGarments() {
    static ClothesPiece room[mostClothesOnPerson];
    Garments found;
    for (const ClothesPiece &piece : Dresser::clothes().garments(room)) {
        found.add(piece);
    }
    return found;
}

bool hasSlot(const Garments &garments, ClothesSlot slot) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &piece : garments) {
        if (piece.slot == slot) {
            return true;
        }
    }
    return false;
}

/* The vest from the inventory of the game still protects the player. */
bool isOwnVest(const ClothesPiece &piece) {
    return piece.slot == ClothesSlot::BodyArmour && piece == OwnArmour(Player::current()).piece();
}

void wearOnly(const Garments &garments) {
    for (const ClothesPiece &piece : wornGarments()) {
        if (!hasSlot(garments, piece.slot) && !isOwnVest(piece)) {
            dresser.takeOff(piece.slot);
        }
    }
    for (const ClothesPiece &piece : garments) {
        dresser.putOn(piece);
    }
}

ClothesPiece savedPiece(uint32_t id, uint32_t style) {
    const int32_t tie = LentTies::numberOf({.id = id});
    ClothesPiece piece = tie > 0 ? LentTies::at(tie) : pieceOf(id);
    piece.style = style;
    return piece;
}

} // namespace

void BorrowedClothes::rememberOwn() {
    int32_t used = 0;
    for (const ClothesPiece &piece : wornGarments()) {
        if (used < mostPieces) {
            numbers_[1 + (used * 2)] = piece.id;
            numbers_[2 + (used * 2)] = piece.style;
            used++;
        }
    }
    numbers_[0] = static_cast<uint32_t>(used) + 1;
}

bool BorrowedClothes::isOwn(const ClothesPiece &piece) const {
    for (int32_t i = 0; i < size(); i++) {
        if (numbers_[1 + (i * 2)] == piece.id) {
            return true;
        }
    }
    return false;
}

void BorrowedClothes::putOn(const Outfit &outfit) {
    const Garments theirs = garmentsOf(outfit);
    if (theirs.isEmpty()) { /* their clothes are a part of the body */
        giveBack();
        return;
    }
    if (!areOn()) {
        rememberOwn();
    }
    wearOnly(theirs);
}

void BorrowedClothes::putOnAgain(const Outfit &outfit) {
    const Garments theirs = garmentsOf(outfit);
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &piece : wornGarments()) {
        if (theirs.has(piece) && !isOwn(piece)) {
            return;
        }
    }
    if (!theirs.isEmpty()) {
        numbers_[0] = 0;
    }
    putOn(outfit);
}

void BorrowedClothes::giveBack() {
    Garments own;
    for (int32_t i = 0; i < size(); i++) {
        if (const ClothesPiece piece = savedPiece(numbers_[1 + (i * 2)], numbers_[2 + (i * 2)])) {
            own.add(piece);
        }
    }
    if (!own.isEmpty()) {
        wearOnly(own);
    }
    for (uint32_t &number : numbers_) {
        number = 0;
    }
}
