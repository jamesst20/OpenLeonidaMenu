#pragma once

#include "self/belongings.hpp"
#include "self/body_dresser.hpp"
#include "self/story_character.hpp"

/* Has the game make the body of a story character anew from another model, and gives it to the player. The player is
 * somebody else meanwhile, as the old body has to go first. */
class CharacterRemake {
  public:
    struct Order {
        uint32_t name = 0;
        StoryCharacter::Source source;
        WornClothes clothes; /* for the usual body, if they are known */
    };

    /* Returns nullptr, or why nothing was changed. The rest takes some seconds, and tells how it went. */
    [[nodiscard]] const char *start(const Order &order);
    void update();
    void forget() { *this = {}; }

    [[nodiscard]] bool isBusy() const { return step_ != Step::None && step_ < Step::Checking; }

    /* Also while it still watches over the clothes of the new body. */
    [[nodiscard]] bool isWorking() const { return step_ != Step::None && step_ <= Step::Checking; }

    /* The last one ended without a new body, and the game goes on with the model from before. */
    [[nodiscard]] bool hasFailed() const { return hasFailed_; }

    static constexpr auto needs = ol::listOf<StoryCharacter::needs, ol::Entity::removeNeeds, BodyDresser::needs>;

  private:
    enum class Step : uint8_t {
        None,
        Leaving, /* the player becomes somebody else */
        Making,  /* the game makes the new body */
        Settling,
        Dressing, /* before anybody sees it */
        Checking, /* the game may dress the player once more */
        Late,     /* it failed, but the game may still make a body */
    };

    void go(Step step);
    [[nodiscard]] bool setSource(const StoryCharacter &character) const;
    [[nodiscard]] uint32_t waited() const { return ol::frameNumber() - since_; }
    [[nodiscard]] const char *removeOldBody();
    void leave();
    void make();
    void settle();
    void dress();
    void check();
    void finish();
    void lookForLateBody();
    [[nodiscard]] ol::Person newBody() const;
    void startDressing(const ol::Person &body);
    void fail(const char *why);
    void undo();

    Order order_;
    Step step_ = Step::None;
    uint32_t since_ = 0;
    uint32_t oldBody_ = 0;
    bool hasAsked_ = false;
    bool hasFailed_ = false;
    StoryCharacter::Source before_;
    BodyDresser dresser_;
    int32_t dressedAgain_ = 0;
    Belongings belongings_;
    ol::Person late_;
    uint32_t lateSince_ = 0;
};
