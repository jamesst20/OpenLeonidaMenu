#pragma once

#include "self/wardrobe.hpp"

/* Dresses a body that the game just made: it may come in underwear and with other hair. First come the clothes that
 * belong to its model, and then the pieces from before. An outfit from before would not do, as the game forgets its
 * pieces together with the old body. */
class BodyDresser {
  public:
    /* Without pieces it stays with the clothes of the model. */
    void start(const ol::Person &body, const WornClothes &before);

    /* Call it every frame. */
    void update();

    [[nodiscard]] bool isBusy() const { return step_ != Step::None; }

    /* Whether nothing was lost since the end, such as when the game dressed them again. */
    [[nodiscard]] bool isRight() const;

    void forget();

    [[nodiscard]] static bool isInUnderwear(const ol::Person &person);

    static constexpr auto needs = ol::listOf<ol::outfitNeeds, ol::Clothes::needs>;

  private:
    enum class Step : uint8_t { None, Loading, Wearing, Changing };

    void go(Step step);
    [[nodiscard]] uint32_t waited() const { return ol::frameNumber() - since_; }
    void load();
    void change();
    void finish();
    [[nodiscard]] int32_t missing() const;
    [[nodiscard]] int32_t countWorn(bool isExact) const;

    ol::Person body_;
    ol::Outfit loading_;
    WornClothes wanted_;
    bool isFromBefore_ = false; /* or else a few pieces may be others in the same slot */
    int32_t refused_ = 0;       /* what the game did not put on */
    Step step_ = Step::None;
    uint32_t since_ = 0;
};
