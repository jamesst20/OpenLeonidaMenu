#pragma once

#include "self/body_dresser.hpp"
#include "self/known_body.hpp"

/* When a mission goes back to a checkpoint or ends early, the game puts the saved look of the usual character on the
 * body, and their head does not fit. This puts the look of the new model on again. */
class KeptLook {
  public:
    /* The body as it should look, and what only the usual character has: their hair, beard and tattoos. */
    void start(const ol::Person &body, const WornClothes &usualTraits);

    /* Call it every frame. */
    void update(const ol::Person &body);

    void forget();

  private:
    [[nodiscard]] bool isUsual(const ol::Person &body, const WornClothes &worn) const;
    void learn(const ol::Person &body, const WornClothes &worn);

    KnownBody body_;
    WornClothes usualTraits_;
    WornClothes look_;
    WornClothes seen_; /* a change that the player or a mission may have made */
    int32_t sameChecks_ = 0;
    int32_t dressedAgain_ = 0;
    BodyDresser dresser_;
    ol::Outfit outfit_; /* stays loaded, so that the head is back at once */
};

/* Their hair, beard, tattoos and so on. */
WornClothes traitsOf(const ol::Person &person);
