#include "self/fitting.hpp"

#include "self/dresser.hpp"
#include "self/others_dresser.hpp"

using namespace ol;

namespace fitting {

MadeFor madeFor() {
    return who::isPlayer() ? Dresser::clothes().madeFor() : fitOf(who::first());
}

List<ClothesPiece> pieces(List<ClothesPiece> room) {
    return who::first().clothes().pieces(room);
}

ClothesPiece pieceIn(ClothesSlot slot) {
    return who::isPlayer() ? dresser.pieceIn(slot) : othersDresser.pieceIn(who::first(), slot);
}

void putOn(const ClothesPiece &piece) {
    if (who::isPlayer()) {
        dresser.putOn(piece);
        return;
    }
    bool isAnyDressed = false;
    for (const Person &person : who::others()) {
        isAnyDressed |= othersDresser.putOn(person, piece);
    }
    if (!isAnyDressed) {
        showProblem(who::isNobody ? "Nobody is chosen." : "This does not fit anybody you chose.");
    }
}

void takeOff(const ClothesPiece &piece) {
    if (who::isPlayer()) {
        dresser.takeOff(piece.slot);
        return;
    }
    for (const Person &person : who::others()) {
        othersDresser.clear(person, piece);
    }
}

void undo() {
    if (who::isPlayer()) {
        dresser.undo();
        return;
    }
    bool isAnyChanged = false;
    for (const Person &person : who::others()) {
        isAnyChanged |= othersDresser.undo(person);
    }
    if (!isAnyChanged) {
        showProblem("There is nothing to undo.");
    }
}

} // namespace fitting
