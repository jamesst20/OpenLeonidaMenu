#include "self/kept_look.hpp"

using namespace ol;

namespace {

bool isSame(const WornClothes &a, const WornClothes &b) {
    int32_t shared = 0;
    for (const ClothesPiece &piece : a) {
        shared += b.has(piece) ? 1 : 0;
    }
    return a.size() == b.size() && shared == a.size();
}

} // namespace

WornClothes traitsOf(const Person &person) {
    static ClothesPiece room[mostClothesOnPerson];
    WornClothes garments;
    for (const ClothesPiece &piece : person.clothes().garments(room)) {
        garments.add(piece);
    }
    WornClothes traits;
    for (const ClothesPiece &piece : wardrobePiecesOf(person)) {
        if (!garments.has(piece)) {
            traits.add(piece);
        }
    }
    return traits;
}

void KeptLook::start(const Person &body, const WornClothes &usualTraits) {
    forget();
    body_.remember(body);
    usualTraits_ = usualTraits;
    look_ = wardrobePiecesOf(body);
    outfit_ = Outfit::startLoading(body.model(), 0);
}

void KeptLook::forget() {
    dresser_.forget();
    if (outfit_) {
        outfit_.release();
    }
    *this = {};
}

void KeptLook::update(const Person &body) {
    constexpr uint32_t framesBetween = 5;
    constexpr int32_t mostTimes = 8;
    dresser_.update();
    if (look_.isEmpty() || dresser_.isBusy() || frameNumber() % framesBetween != 0 || !body) {
        return;
    }
    const WornClothes worn = wardrobePiecesOf(body);
    if (!isUsual(body, worn)) {
        learn(body, worn);
    } else if (dressedAgain_ < mostTimes) {
        sameChecks_ = 0;
        dressedAgain_++;
        dresser_.start(body, look_);
    }
}

bool KeptLook::isUsual(const Person &body, const WornClothes &worn) const {
    if (!body_.isWholeOn(body)) {
        return true;
    }
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &piece : usualTraits_) {
        if (worn.has(piece) && !look_.has(piece)) {
            return true;
        }
    }
    return false;
}

/* Only what stays for a while: there are fewer pieces in the middle of a change. */
void KeptLook::learn(const Person &body, const WornClothes &worn) {
    constexpr int32_t checksToTrust = 24;
    if (!isSame(worn, seen_)) {
        seen_ = worn;
        sameChecks_ = 0;
    } else if (++sameChecks_ == checksToTrust && !BodyDresser::isInUnderwear(body)) {
        look_ = worn;
        dressedAgain_ = 0;
    }
}
