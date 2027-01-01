#include "self/dresser.hpp"

#include "self/wardrobe.hpp"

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

Dresser::Wearer Dresser::wearer() {
    const Player player = Player::current();
    return {.handle = player.handle(), .model = player.model()};
}

/* The last wish for a slot counts. */
void Dresser::want(const ClothesPiece &piece) {
    if (wanted_.isEmpty()) {
        wantedFor_ = wearer();
    }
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
    if (before_.isEmpty() || Player::current() != wornBy_) {
        showProblem("There is nothing to undo.");
        return;
    }
    for (const ClothesPiece &piece : clothes().pieces(room)) {
        takeOff(piece.slot);
    }
    for (const ClothesPiece &piece : before_) {
        putOn(piece);
    }
    isUndoing_ = true;
}

/* The clothes are on the player some frames after the game is done with them. */
bool Dresser::isBusy() const {
    constexpr uint32_t settleFrames = 60;
    const bool isSettling = busyAt_ != 0 && frameNumber() - busyAt_ < settleFrames;
    return isWaiting() || Clothes::isChanging() || isSettling;
}

void Dresser::takeBackTies() {
    if (!isBusy() && lentTies.takeBack()) {
        busyAt_ = frameNumber();
    }
}

/* The one that the player wears after the changes. Clothes::change takes it off for a shirt that comes without one. */
ClothesPiece Dresser::nextJacket() const {
    constexpr ClothesSlot insteadOfJackets[] = {ClothesSlot::Shirts, ClothesSlot::Sweatshirts, ClothesSlot::Hoodies};
    bool isReplaced = false;
    for (const ClothesPiece &piece : wanted_) {
        if (piece.slot == ClothesSlot::Jackets) {
            return piece;
        }
        for (const ClothesSlot slot : insteadOfJackets) {
            isReplaced = isReplaced || (piece && piece.slot == slot);
        }
    }
    return isReplaced ? ClothesPiece() : clothes().pieceIn(ClothesSlot::Jackets);
}

void Dresser::fitTie() {
    const ClothesPiece tie = pieceIn(ClothesSlot::Neckwear);
    if (LentTies::numberOf(tie) == 0) {
        return;
    }
    const ClothesPiece fitted = LentTies::fitted(tie, nextJacket());
    if (fitted.style != tie.style) {
        want(fitted);
    }
}

LentTies::Answer Dresser::borrowTie() const {
    for (const ClothesPiece &piece : wanted_) {
        if (LentTies::numberOf(piece) > 0) {
            return lentTies.borrow(piece);
        }
    }
    return LentTies::Answer::Ready;
}

void Dresser::frame() {
    static ClothesPiece room[mostClothesOnPerson];
    static ClothesSlot emptied[mostClothesOnPerson];
    if (isWaiting() && wearer() != wantedFor_) {
        forget();
    }
    if (isWaiting() || Clothes::isChanging()) {
        busyAt_ = frameNumber();
    }
    if (!isWaiting() || Clothes::isChanging()) {
        return;
    }
    fitTie();
    const LentTies::Answer answer = borrowTie();
    if (answer == LentTies::Answer::Failed) {
        forget();
        changes_++; /* so that nobody tries it again and again */
    }
    if (answer != LentTies::Answer::Ready) {
        return;
    }
    /* Who had nothing on gets nothing else with an undo. */
    const bool keepDressed = !allowPartialNudity && (!isUndoing_ || wasDressed_);
    wasDressed_ = clothes().isDressed();
    before_.clear();
    wornBy_ = Player::current();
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
    forget();
    changes_++;
    if (!clothes().change({room, added}, {emptied, emptiedCount}, keepDressed)) {
        showProblem("The game did not accept these clothes.");
    }
}
