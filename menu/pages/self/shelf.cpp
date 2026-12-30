#include "self/shelf.hpp"

#include "common/natural_order.hpp"
#include "self/fitting.hpp"

using namespace ol;

Shelf shelf;

const char *Shelf::keep(const char *text) {
    const auto size = static_cast<int32_t>(textLength(text)) + 1;
    if (size > textRoom - textSize_) {
        return nullptr;
    }
    char *const copy = &texts_[textSize_];
    __builtin_memcpy(copy, text, static_cast<size_t>(size));
    textSize_ += size;
    return copy;
}

/* The same name has the same copy. */
const char *Shelf::keepOnce(const char *name) {
    for (int32_t at = 0; at < textSize_; at += static_cast<int32_t>(textLength(&texts_[at])) + 1) {
        if (sameText(&texts_[at], name)) {
            return &texts_[at];
        }
    }
    return keep(name);
}

void Shelf::fill(Pieces pieces) {
    const char **const names = colours_; /* until the colours get there */
    int32_t size = 0;
    textSize_ = 0;
    for (const ClothesPiece &found : pieces) {
        const ClothesPiece piece = found;
        const char *text = nameOf(piece);
        const char *name = text ? keepOnce(text) : nullptr;
        if (!name) {
            continue;
        }
        int32_t place = size++;
        for (; place > 0 && names[place - 1] != name && comesBefore(name, names[place - 1]); place--) {
            pieces_[place] = pieces_[place - 1];
            names[place] = names[place - 1];
        }
        pieces_[place] = piece;
        names[place] = name;
    }

    garments_.clear();
    for (int32_t i = 0; i < size; i++) {
        if (i > 0 && names[i] == names[i - 1]) {
            if (garments_.size() > 0) {
                garments_[garments_.size() - 1].count++;
            }
        } else if (!garments_.add({.name = names[i], .first = i, .count = 1, .chosen = 0})) {
            break;
        }
    }
    nameColours();
}

void Shelf::nameColours() {
    int32_t place = 0;
    for (const Garment &garment : garments_) {
        for (int32_t i = 0; i < garment.count; i++) {
            const char *colour = colourOf(pieces_[garment.first + i]);
            const char *copy = colour ? keepOnce(colour) : nullptr;
            colours_[place++] = copy ? copy : "";
        }
        colours_[place++] = nullptr;
    }
}

/* The colours can be picked in place, and Cross puts it on. */
Item Shelf::rowOf(Garment &garment) const {
    const auto index = static_cast<int32_t>(&garment - garments_.begin());
    const char *const *colours = &colours_[garment.first + index];
    const Item row = garment.count > 1
                         ? Item(Choice(Name{garment.name}, garment.chosen, Names::asTheyAre(colours)).onConfirm(choose))
                         : Item(Action(Name{garment.name}, choose));
    return row.with(&garment).onChange(changeColour).needs(needs<Clothes::needs>);
}

List<const Item> Shelf::rows(ClothesSlot emptied) {
    emptied_ = emptied;
    writeRows(true);
    return {items_, garments_.size() + (emptied != ClothesSlot::None ? 1 : 0)};
}

/* Marks what is worn, and shows its colour first. */
void Shelf::writeRows(bool showsWorn) {
    int32_t used = 0;
    if (emptied_ != ClothesSlot::None) {
        const Item none = Action("None", [] {
                              fitting::takeOff({.slot = shelf.emptied_});
                              shelf.writeRows(false);
                          }).needs(needs<Clothes::needs>);
        items_[used++] = fitting::pieceIn(emptied_) ? none : none.icon(icons::check, colors::green);
    }
    ClothesPiece worn;
    for (Garment &garment : garments_) {
        bool isWorn = false;
        for (int32_t i = 0; i < garment.count; i++) {
            const ClothesPiece &piece = pieces_[garment.first + i];
            if (piece.slot != worn.slot) {
                worn = fitting::pieceIn(piece.slot);
                worn.slot = piece.slot;
            }
            if (piece == worn) {
                isWorn = true;
                garment.chosen = showsWorn ? i : garment.chosen;
            }
        }
        Item row = rowOf(garment);
        if (isWorn) {
            row = row.icon(icons::check, colors::green);
        }
        if (isWorn && canBeTakenOff(worn)) {
            row = row.about("Cross takes it off again");
        }
        items_[used++] = row;
    }
}

bool Shelf::canBeTakenOff(const ClothesPiece &piece) const {
    return piece.slot == emptied_ || tattooAreaOf(piece) != TattooArea::None;
}

/* Puts it on, or takes it off when it is worn already. */
void Shelf::choose(const Item &item) {
    const auto &garment = item.context<Garment>();
    const ClothesPiece &chosen = shelf.chosenOf(garment);
    if (fitting::pieceIn(chosen.slot) == chosen && shelf.canBeTakenOff(chosen)) {
        fitting::takeOff(chosen);
        shelf.writeRows(false);
    } else {
        putOn(garment);
    }
}

void Shelf::putOn(const Garment &garment) {
    const ClothesPiece &chosen = shelf.chosenOf(garment);
    fitting::putOn(chosen);
    if (const char *colour = colourOf(chosen)) {
        showHelp(Name{colour});
    }
    shelf.writeRows(false);
}

/* What is worn changes at once. For the others, this only tells the colour. */
void Shelf::changeColour(const Item &item) {
    const auto &garment = item.context<Garment>();
    const ClothesPiece &chosen = shelf.chosenOf(garment);
    const ClothesPiece worn = fitting::pieceIn(chosen.slot);
    for (int32_t i = 0; i < garment.count; i++) {
        if (worn && shelf.pieces_[garment.first + i] == worn) {
            putOn(garment);
            return;
        }
    }
    if (const char *colour = colourOf(chosen)) {
        showHelp(Name{colour});
    }
}

List<const Item> Shelf::rowsToTakeOff() {
    int32_t used = 0;
    for (const Garment &garment : garments_) {
        items_[used++] = Action(Name{garment.name}, takeOff).with(&garment).needs(needs<Clothes::needs>);
    }
    return {items_, used};
}

Texture Shelf::pictureOf(const Item &item) {
    return item.hasContext() ? ol::pictureOf(shelf.chosenOf(item.context<Garment>())) : Texture{};
}

void Shelf::takeOff(const Item &item) {
    const auto &garment = item.context<Garment>();
    for (int32_t i = 0; i < garment.count; i++) {
        fitting::takeOff(shelf.pieces_[garment.first + i]);
    }
}
