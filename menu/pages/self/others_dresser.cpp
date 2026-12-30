#include "self/others_dresser.hpp"

#include "common/people.hpp"
#include "self/wardrobe.hpp"

using namespace ol;

OthersDresser othersDresser;

namespace {

/* What somebody can go without, next to tattoos. */
constexpr ClothesSlot freeSlots[] = {
    ClothesSlot::Beard,      ClothesSlot::Moustache,  ClothesSlot::ChinBeard,  ClothesSlot::Chops,
    ClothesSlot::Stubble,    ClothesSlot::FullMakeup, ClothesSlot::Blush,      ClothesSlot::Eyeliner,
    ClothesSlot::Eyeshadow,  ClothesSlot::Lipstick,   ClothesSlot::BrowMakeup, ClothesSlot::Hats,
    ClothesSlot::Sunglasses, ClothesSlot::Masks,      ClothesSlot::FaceCloths,
};

bool canGoWithout(const ClothesPiece &piece) {
    for (const ClothesSlot slot : freeSlots) {
        if (slot == piece.slot) {
            return true;
        }
    }
    return tattooAreaOf(piece) != TattooArea::None;
}

} // namespace

MadeFor fitOf(const Person &person) {
    const MadeFor worn = person.clothes().madeFor();
    if (worn != MadeFor::Anyone) {
        return worn;
    }
    switch (sexOf(person)) {
    case Sex::Female:
        return MadeFor::Women;
    case Sex::Male:
        return MadeFor::Men;
    case Sex::Unknown:
        break;
    }
    return MadeFor::Anyone;
}

bool mayBeDressed(const Person &person) {
    return !person.isAnimal() && mayChangeClothesOf(person.model()) && fitOf(person) != MadeFor::Anyone;
}

/* --- The people ------------------------------------------------------------------------------- */

const OthersDresser::Customer *OthersDresser::find(const Person &person) const {
    for (const Customer &customer : customers_) {
        if (customer.isStill(person)) {
            return &customer;
        }
    }
    return nullptr;
}

OthersDresser::Customer *OthersDresser::open(const Person &person) {
    closeGone();
    for (Customer &customer : customers_) {
        if (customer.person == person) {
            return &customer;
        }
    }
    Customer *const customer = person != Player::current() && mayBeDressed(person) ? makeRoom() : nullptr;
    if (customer) {
        customer->person = person;
        customer->model = person.model();
        customer->own = person.outfit();
        if (customer->own) {
            customer->own.load();
        }
    }
    return customer;
}

/* The one who was dressed first is forgotten first. */
OthersDresser::Customer *OthersDresser::makeRoom() {
    for (int32_t i = 0; customers_.isFull() && i < customers_.size(); i++) {
        if (customers_[i].wishes.isEmpty()) {
            close(i);
        }
    }
    if (customers_.isFull()) {
        return nullptr;
    }
    static constexpr Customer nobody;
    customers_.add(nobody);
    return &customers_[customers_.size() - 1];
}

void OthersDresser::close(int32_t index) {
    if (customers_[index].own) {
        customers_[index].own.release();
    }
    customers_.remove(index);
}

void OthersDresser::closeGone() {
    for (int32_t i = customers_.size() - 1; i >= 0; i--) {
        const Customer &customer = customers_[i];
        if (!customer.person || !customer.isStill(customer.person) || customer.person == Player::current()) {
            close(i);
        }
    }
}

/* --- What they want -------------------------------------------------------------------------- */

void OthersDresser::wish(Customer &customer, const ClothesPiece &piece) {
    for (ClothesPiece &other : customer.wishes) {
        if (other.slot == piece.slot) {
            other = piece;
            return;
        }
    }
    customer.wishes.add(piece);
}

ClothesPiece OthersDresser::pieceIn(const Person &person, ClothesSlot slot) const {
    if (const Customer *const customer = find(person)) {
        for (const ClothesPiece &piece : customer->wishes) {
            if (piece.slot == slot) {
                return piece;
            }
        }
    }
    return person.clothes().pieceIn(slot);
}

bool OthersDresser::putOn(const Person &person, const ClothesPiece &piece) {
    const bool fits = piece.madeFor == MadeFor::Anyone || piece.madeFor == fitOf(person);
    Customer *const customer = fits ? open(person) : nullptr;
    if (customer) {
        wish(*customer, piece);
    }
    return customer != nullptr;
}

void OthersDresser::clear(const Person &person, const ClothesPiece &piece) {
    Customer *const customer = (allowPartialNudity || canGoWithout(piece)) ? open(person) : nullptr;
    if (customer) {
        wish(*customer, {.id = 0, .slot = piece.slot});
    }
}

bool OthersDresser::wear(const Person &person, uint32_t variant) {
    if (!Outfit::exists(person.model(), variant)) {
        return false;
    }
    rememberOwn(person);
    outfits_.add(person, variant);
    return true;
}

void OthersDresser::rememberOwn(const Person &person) {
    if (Customer *const customer = open(person)) {
        customer->wishes.clear();
        customer->before.clear();
        customer->changedAt = 0;
        customer->mayHaveOtherModel = true;
    }
}

/* Takes off only what they did not have before. */
bool OthersDresser::wishBefore(Customer &customer) {
    static ClothesPiece room[mostClothesOnPerson];
    if (customer.before.isEmpty()) {
        return false;
    }
    customer.wishes.clear();
    const Clothes clothes = customer.person.clothes();
    for (const ClothesPiece &piece : customer.before) {
        if (piece.slot != ClothesSlot::None && clothes.pieceIn(piece.slot) != piece) {
            wish(customer, piece);
        }
    }
    for (const ClothesPiece &piece : clothes.pieces(room)) {
        bool wasThere = piece.slot == ClothesSlot::None;
        for (const ClothesPiece &worn : customer.before) {
            wasThere = wasThere || worn.slot == piece.slot;
        }
        if (!wasThere) {
            wish(customer, {.id = 0, .slot = piece.slot});
        }
    }
    return true;
}

bool OthersDresser::undo(const Person &person) {
    Customer *const customer = find(person) ? open(person) : nullptr;
    return customer && wishBefore(*customer);
}

bool OthersDresser::giveBackOwn(const Person &person) {
    const Customer *const customer = find(person);
    if (!customer || !customer->own) {
        return false;
    }
    const Outfit own = customer->own;
    rememberOwn(person);
    outfits_.add(person, own);
    return true;
}

/* --- Changes --------------------------------------------------------------------------------- */

void OthersDresser::change(Customer &customer) {
    static ClothesPiece room[mostClothesOnPerson];
    static ClothesSlot emptied[mostWishes];
    const Clothes clothes = customer.person.clothes();
    customer.before.clear();
    for (const ClothesPiece &piece : clothes.pieces(room)) {
        customer.before.add(piece);
    }
    int32_t added = 0;
    int32_t emptiedCount = 0;
    for (const ClothesPiece &piece : customer.wishes) {
        if (piece) {
            room[added++] = piece;
        } else {
            emptied[emptiedCount++] = piece.slot;
        }
    }
    customer.wishes.clear();
    const bool isDressed = clothes.isDressed();
    customer.lostClothes = customer.changedAt != 0 && !isDressed && (customer.wasDressed || customer.lostClothes);
    customer.wasDressed = isDressed;
    customer.changedAt = frameNumber();
    if (!clothes.change({room, added}, {emptied, emptiedCount}, !allowPartialNudity)) {
        customer.changedAt = 0;
        showProblem("The game did not accept these clothes.");
    }
}

/* The game drops what does not go together only when it puts the clothes on. */
void OthersDresser::check(Customer &customer) {
    constexpr uint32_t settleFrames = 60;
    if (customer.changedAt == 0 || frameNumber() - customer.changedAt < settleFrames) {
        return;
    }
    customer.changedAt = 0;
    if (allowPartialNudity || (!customer.wasDressed && !customer.lostClothes) ||
        customer.person.clothes().isDressed()) {
        return;
    }
    if (customer.lostClothes ? giveBackOwn(customer.person) : wishBefore(customer)) {
        showProblem("These clothes do not go on them. They keep the old ones.");
    }
}

void OthersDresser::frame() {
    if (customers_.isEmpty() || Clothes::isChanging()) {
        return;
    }
    closeGone();
    if (outfits_.isBusy()) {
        outfits_.update();
        return;
    }
    for (Customer &customer : customers_) {
        check(customer);
        if (!customer.wishes.isEmpty()) {
            change(customer);
            return;
        }
    }
}

bool OthersDresser::stop() {
    outfits_.clear();
    if (outfits_.isBusy() || Clothes::isChanging()) {
        return false;
    }
    while (!customers_.isEmpty()) {
        close(customers_.size() - 1);
    }
    return true;
}
