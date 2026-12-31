#include "self/character_remake.hpp"

#include "self/self.hpp"

using namespace ol;

namespace {

void logLine(const char *what, const char *more = "") {
    char line[200];
    TextWriter(line).append("[remake] ", what, more);
    log(line);
}

} // namespace

const char *CharacterRemake::start(const Order &order) {
    const StoryCharacter character = StoryCharacter::named(order.name);
    if (isBusy()) {
        return "Wait until your character is made.";
    }
    if (const char *const reason = reasonToStay()) {
        return reason;
    }
    if (!character || !character.isBody(ownBody())) {
        return "The game is not as expected. Nothing was changed.";
    }
    if (!isPlayingAsWhole() && !playAsWhole(Player::current().model())) {
        return "You cannot leave your body now. Nothing was changed.";
    }
    if (step_ == Step::Checking) {
        finish();
    }
    dresser_.forget();
    order_ = order;
    before_ = character.source();
    hasAsked_ = false;
    hasFailed_ = false;
    go(Step::Leaving);
    return nullptr;
}

void CharacterRemake::update() {
    dresser_.update();
    switch (step_) {
    case Step::None:
        break;
    case Step::Leaving:
        leave();
        break;
    case Step::Making:
        make();
        break;
    case Step::Settling:
        settle();
        break;
    case Step::Dressing:
        dress();
        break;
    case Step::Checking:
        check();
        break;
    case Step::Late:
        lookForLateBody();
        break;
    }
}

void CharacterRemake::go(Step step) {
    step_ = step;
    since_ = frameNumber();
}

/* The game checks a model of its own, but not the usual set of them. */
bool CharacterRemake::setSource(const StoryCharacter &character) const {
    return order_.source.model != 0 ? character.setModel(order_.source.model) : character.setSource(order_.source);
}

void CharacterRemake::leave() {
    constexpr uint32_t settleFrames = 30;
    if (isBodyLoading()) {
        since_ = frameNumber();
    } else if (!isPlayingAsWhole()) {
        fail("the player did not get another body");
    } else if (waited() >= settleFrames) {
        if (const char *const problem = removeOldBody()) {
            fail(problem);
        } else {
            go(Step::Making);
        }
    }
}

/* The next body is as the last one. */
void CharacterRemake::undo() {
    const StoryCharacter character = StoryCharacter::named(order_.name);
    static_cast<void>(character.setSource(before_) && character.useNextModel());
}

/* Returns nullptr, or why everything is as before. */
const char *CharacterRemake::removeOldBody() {
    const StoryCharacter character = StoryCharacter::named(order_.name);
    const Person old = ownBody();
    if (!character || !character.isBody(old)) {
        return "the own body is not the character";
    }
    if (!setSource(character)) {
        return "the record did not take the model";
    }
    if (!character.useNextModel()) {
        undo();
        return "the game did not take the model";
    }
    oldBody_ = character.making().body;
    belongings_ = Belongings::of(old);
    if (!old.remove()) {
        undo();
        return "the old body did not go";
    }
    return nullptr;
}

void CharacterRemake::make() {
    constexpr uint32_t patientFrames = 90;
    constexpr uint32_t mostFrames = 900;
    const StoryCharacter character = StoryCharacter::named(order_.name);
    if (!character) {
        fail("the record is gone");
    } else if (!isPlayingAsWhole()) {
        fail("the game gave the player another body");
    } else if (character.hasBody() && character.making().body != oldBody_) {
        go(Step::Settling);
    } else if (waited() > mostFrames) {
        fail("the game made no new body");
    } else if (waited() > patientFrames && !hasAsked_ && !character.hasBody()) {
        logLine("no body yet, asking for it as the switch does");
        hasAsked_ = true;
        character.askForBody();
    }
}

Person CharacterRemake::newBody() const {
    return StoryCharacter::named(order_.name).body();
}

void CharacterRemake::settle() {
    constexpr uint32_t settleFrames = 30;
    const Person body = newBody();
    if (!body || !isPlayingAsWhole()) {
        fail("the new body is gone");
    } else if (waited() >= settleFrames) {
        startDressing(body);
        go(Step::Dressing);
    }
}

/* The usual body has the clothes of the save, unless it knows better ones. */
void CharacterRemake::startDressing(const Person &body) {
    const bool isUsual = body.model() != order_.source.model;
    if (isUsual && order_.clothes.isEmpty() && !BodyDresser::isInUnderwear(body)) {
        return;
    }
    dresser_.start(body, isUsual ? order_.clothes : WornClothes());
}

void CharacterRemake::dress() {
    const Person body = newBody();
    if (!body || !isPlayingAsWhole()) {
        fail("the new body is gone");
        return;
    }
    if (dresser_.isBusy() || reasonToStay()) {
        return;
    }
    replaceOwnBody(body);
    if (!returnToOwnBody()) {
        fail("the player did not get the new body");
        return;
    }
    belongings_.giveHealthTo(body);
    logLine(StoryCharacter::named(order_.name).isBody(body) ? "done" : "done, but the links do not agree");
    dressedAgain_ = 0;
    go(Step::Checking);
}

void CharacterRemake::check() {
    constexpr uint32_t framesBetween = 15;
    constexpr uint32_t mostFrames = 180;
    constexpr int32_t mostTimes = 2;
    const Player player = Player::current();
    if (dresser_.isBusy()) {
        since_ = frameNumber();
        return;
    }
    if (player != newBody() || !player.isAlive() || !menu::natives::playerHasControl.call<bool>(0)) {
        finish(); /* a scene has clothes of its own */
        return;
    }
    if (waited() == 0 || waited() % framesBetween != 0) {
        return;
    }
    if (dresser_.isRight()) {
        if (waited() >= mostFrames) {
            finish();
        }
    } else if (dressedAgain_ < mostTimes) {
        logLine("the clothes are gone, once more");
        dressedAgain_++;
        startDressing(player);
    } else {
        logLine("the clothes do not stay on");
        if (order_.source.model == 0) {
            showProblem("Your clothes did not stay on. Choose \"Reset my outfit\".");
        }
        finish();
    }
}

void CharacterRemake::finish() {
    const Player player = Player::current();
    if (player == newBody()) {
        belongings_.giveArmourTo(player);
    }
    go(Step::None);
}

/* The player may be in it already, without clothes. */
void CharacterRemake::lookForLateBody() {
    constexpr uint32_t mostFrames = 1800;
    constexpr uint32_t settleFrames = 60;
    const Person body = newBody();
    if (waited() > mostFrames) {
        go(Step::None);
        return;
    }
    if (!body || StoryCharacter::named(order_.name).making().body == oldBody_) {
        late_ = {};
        return;
    }
    if (body != late_) {
        late_ = body;
        lateSince_ = frameNumber();
    }
    if (frameNumber() - lateSince_ < settleFrames) {
        return;
    }
    if (isPlayingAsWhole() && !ownBody()) {
        replaceOwnBody(body);
    }
    if (BodyDresser::isInUnderwear(body)) {
        startDressing(body);
    }
    go(Step::None);
}

void CharacterRemake::fail(const char *why) {
    logLine("stopped: ", why);
    const bool isEarly = step_ == Step::Leaving || step_ == Step::Making;
    if (isEarly) {
        hasFailed_ = true;
        if (order_.source.model != 0) {
            undo();
        }
    }
    const bool isOwnGone = isPlayingAsWhole() && !ownBody();
    showProblem(isOwnGone ? "Your character was not made. Load a save." : "The game did not make your character anew.");
    late_ = {};
    go(step_ == Step::Leaving ? Step::None : Step::Late);
}
