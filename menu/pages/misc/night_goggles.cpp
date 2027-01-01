#include "misc/night_goggles.hpp"

#include "self/dresser.hpp"
#include "self/others_dresser.hpp"

using namespace ol;

namespace {

/* What cannot be worn together with goggles, and the goggles themselves. */
constexpr ClothesSlot faceSlots[] = {
    ClothesSlot::Goggles, ClothesSlot::Sunglasses, ClothesSlot::Glasses, ClothesSlot::Masks, ClothesSlot::Hats,
};

class NightGoggles {
  public:
    void update(bool on) {
        constexpr uint32_t checkFrames = 30;
        if (frameNumber() % checkFrames != 0 || Clothes::isChanging()) {
            return;
        }
        const Player player = Player::current();
        if (!player || (!on && player == checked_)) {
            return;
        }
        const uint32_t goggles = gogglesFor(fitOf(player));
        if (goggles == 0) {
            return;
        }
        const bool isWorn = dresser.pieceIn(ClothesSlot::Goggles).id == goggles;
        if (on && !isWorn && wearer_ != player) {
            putOn(goggles);
        } else if (!on && isWorn) {
            takeOff();
        }
        /* While it is on, the player may still choose something else in the wardrobe. */
        wearer_ = on ? player : Player();
        checked_ = on ? Player() : player;
    }

  private:
    /* The game has the same ones for men and for women, and does not sell them. */
    static uint32_t gogglesFor(MadeFor wearer) {
        switch (wearer) {
        case MadeFor::Men:
            return 0x94cb20e2;
        case MadeFor::Women:
            return 0xa6e45ac6;
        default:
            return 0;
        }
    }

    void putOn(uint32_t goggles) {
        for (int32_t i = 0; i < count(faceSlots); i++) {
            before_[i] = dresser.pieceIn(faceSlots[i]);
        }
        dresser.putOn({.id = goggles, .slot = ClothesSlot::Goggles});
    }

    void takeOff() {
        dresser.takeOff(ClothesSlot::Goggles);
        for (ClothesPiece &piece : before_) {
            if (piece && (piece.slot == ClothesSlot::Goggles || !dresser.pieceIn(piece.slot))) {
                dresser.putOn(piece);
            }
            piece = {};
        }
    }

    ClothesPiece before_[count(faceSlots)];
    Player wearer_;  /* who got them */
    Player checked_; /* who has none, also not from when the menu was loaded before */
};

NightGoggles goggles;

void frame() {
    if (areKnown(needs<Clothes::needs>)) {
        goggles.update(nightGoggles);
    }
}

} // namespace

bool nightGoggles;

const Feature nightGogglesFeature = {.init = [] { goggles = {}; }, .frame = frame};
