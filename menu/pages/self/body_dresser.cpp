#include "self/body_dresser.hpp"

using namespace ol;

namespace {

constexpr uint32_t settleFrames = 31; /* until new clothes are on somebody */
constexpr uint32_t mostFrames = 300;

void logLine(const char *what, int32_t pieces, int32_t wanted) {
    char line[160];
    TextWriter(line).append("[dresser] ", what, ": ", pieces, " of ", wanted, " pieces");
    log(line);
}

bool isWorn(const WornClothes &worn, const ClothesPiece &wanted, bool isExact) {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &piece : worn) {
        if (isExact ? piece.id == wanted.id : piece.slot == wanted.slot) {
            return true;
        }
    }
    return false;
}

} // namespace

void BodyDresser::start(const Person &body, const WornClothes &before) {
    forget();
    body_ = body;
    wanted_ = before;
    isFromBefore_ = !before.isEmpty();
    refused_ = 0;
    loading_ = Outfit::startLoading(body.model(), 0);
    go(Step::Loading);
}

void BodyDresser::go(Step step) {
    step_ = step;
    since_ = frameNumber();
}

void BodyDresser::forget() {
    if (loading_) {
        loading_.release();
        loading_ = {};
    }
    step_ = Step::None;
}

void BodyDresser::update() {
    if (step_ != Step::None && !body_) {
        forget();
    }
    switch (step_) {
    case Step::None:
        break;
    case Step::Loading:
        load();
        break;
    case Step::Wearing:
        if (waited() >= settleFrames) {
            change();
        }
        break;
    case Step::Changing:
        if (Clothes::isChanging()) {
            since_ = frameNumber();
        } else if (waited() >= settleFrames) {
            finish();
        }
        break;
    }
}

void BodyDresser::load() {
    if (loading_) {
        if (!loading_.isLoaded() && waited() < mostFrames) {
            return;
        }
        if (loading_.isLoaded()) {
            body_.wear(loading_);
        } else {
            log("[dresser] the clothes of the model did not load");
        }
        loading_.release();
        loading_ = {};
    }
    go(Step::Wearing);
}

void BodyDresser::change() {
    static ClothesPiece putOn[mostClothesOnPerson];
    static ClothesSlot takeOff[mostClothesOnPerson];
    if (Clothes::isChanging() && waited() < mostFrames) {
        return;
    }
    if (!isFromBefore_) {
        wanted_ = wardrobePiecesOf(body_);
        finish();
        return;
    }
    const WornClothes worn = wardrobePiecesOf(body_);
    int32_t added = 0;
    int32_t emptied = 0;
    for (const ClothesPiece &piece : wanted_) {
        if (!isWorn(worn, piece, true)) {
            putOn[added++] = piece;
        }
    }
    for (const ClothesPiece &piece : worn) {
        if (!isWorn(wanted_, piece, false)) {
            takeOff[emptied++] = piece.slot;
        }
    }
    logLine("not on yet", added, wanted_.size());
    if (added + emptied == 0 || !body_.clothes().change({putOn, added}, {takeOff, emptied})) {
        finish();
        return;
    }
    go(Step::Changing);
}

void BodyDresser::finish() {
    refused_ = missing();
    logLine("done, missing", refused_, wanted_.size());
    if (body_ == Player::current()) {
        allowNewOutfit();
    }
    step_ = Step::None;
}

int32_t BodyDresser::countWorn(bool isExact) const {
    const WornClothes worn = wardrobePiecesOf(body_);
    int32_t found = 0;
    for (const ClothesPiece &piece : wanted_) {
        found += isWorn(worn, piece, isExact) ? 1 : 0;
    }
    return found;
}

int32_t BodyDresser::missing() const {
    return wanted_.size() - countWorn(isFromBefore_);
}

bool BodyDresser::isRight() const {
    if (wanted_.isEmpty()) {
        return true; /* an animal */
    }
    const int32_t now = missing();
    const bool isSameLook = countWorn(true) * 2 >= wanted_.size(); /* the game may bring the saved look back */
    return now <= refused_ && now * 2 <= wanted_.size() && isSameLook && !isInUnderwear(body_);
}

bool BodyDresser::isInUnderwear(const Person &person) {
    static ClothesPiece room[mostClothesOnPerson];
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &piece : person.clothes().garments(room)) {
        if (piece.slot != ClothesSlot::BaseBottoms && piece.slot != ClothesSlot::Undies &&
            piece.slot != ClothesSlot::Underwear) {
            return false;
        }
    }
    return true;
}
