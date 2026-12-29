#include "bodyguard/lookalike.hpp"

using namespace ol;

void Lookalike::update() {
    constexpr uint32_t mostFrames = 300;
    if (waiting_.isEmpty()) {
        return;
    }
    if (!look_) {
        load();
    } else if (look_.isLoaded()) {
        for (const Person &person : waiting_) {
            if (person && person.isAlive()) {
                person.wear(look_);
            }
        }
        finish();
    } else if (frameNumber() - since_ > mostFrames) {
        showProblem("Your look did not load. Try again.");
        finish();
    }
}

void Lookalike::load() {
    list_ = PartList::open();
    if (list_) {
        list_.copyWorn(Player::current());
        look_ = list_.startLoading();
        since_ = frameNumber();
    }
    if (!look_) {
        showProblem("Your look cannot be copied now.");
        finish();
    }
}

void Lookalike::finish() {
    if (list_) {
        list_.close();
    }
    forget();
}
