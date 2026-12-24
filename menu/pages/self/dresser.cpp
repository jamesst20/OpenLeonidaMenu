#include "self/dresser.hpp"

using namespace ol;

Dresser dresser;

ClothesPiece Dresser::pieceIn(ClothesSlot slot) const {
    for (const ClothesPiece &piece : wanted_) {
        if (piece.slot == slot) {
            return piece;
        }
    }
    return clothes().pieceIn(slot);
}

/* The last wish for a slot counts. */
void Dresser::want(const ClothesPiece &piece) {
    for (ClothesPiece &other : wanted_) {
        if (other.slot == piece.slot) {
            other = piece;
            return;
        }
    }
    wanted_.add(piece);
}

void Dresser::undo() {
    static ClothesPiece room[mostClothesOnPerson];
    if (before_.isEmpty()) {
        showHelp("There is nothing to undo.");
        return;
    }
    for (const ClothesPiece &piece : clothes().pieces(room)) {
        takeOff(piece.slot);
    }
    for (const ClothesPiece &piece : before_) {
        putOn(piece);
    }
}

void Dresser::frame() {
    static ClothesPiece room[mostClothesOnPerson];
    static ClothesSlot emptied[mostClothesOnPerson];
    if (wanted_.isEmpty() || Clothes::isChanging()) {
        return;
    }
    before_.clear();
    for (const ClothesPiece &piece : clothes().pieces(room)) {
        before_.add(piece);
    }
    int32_t added = 0;
    int32_t emptiedCount = 0;
    for (const ClothesPiece &piece : wanted_) {
        if (piece) {
            room[added++] = piece;
        } else {
            emptied[emptiedCount++] = piece.slot;
        }
    }
    wanted_.clear();
    changes_++;
    if (!clothes().change({room, added}, {emptied, emptiedCount})) {
        showHelp("The game did not accept these clothes.");
    }
}
