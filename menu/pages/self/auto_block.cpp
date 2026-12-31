#include "self/self.hpp"

#include "common/fixed_list.hpp"
#include "common/melee.hpp"

using namespace ol;
using melee::Move;
using melee::moveOf;
using melee::strike;

namespace {

bool autoBlock;
bool hitBack;

/* --- What a fighter does --------------------------------------------------------------------- */

/* What somebody does because they were hit has hits of its own, such as the one with the ground. */
bool isReaction(const Move &move) {
    constexpr uint64_t reaction = 0x100'01000000;
    return move.has(reaction);
}

/* A strike that the other one already blocks. The two move together then. */
bool isBlocked(const Move &move) {
    constexpr uint64_t block = 0x20;
    return move.has(strike) && move.has(block);
}

/* What somebody does together with the one who strikes or grabs them. */
bool isPartOfAPair(const Move &move) {
    constexpr uint64_t pair = 0x1000000;
    return move.has(pair);
}

bool hasBlocked(const Move &move) {
    constexpr uint64_t blocking = 0x40;
    return isPartOfAPair(move) && move.has(blocking);
}

/* --- The buttons ----------------------------------------------------------------------------- */

constexpr uint32_t blockInput = textKeyOf("input_melee_block");
constexpr uint32_t attackInput = textKeyOf("input_melee_attack");

bool isPressed(uint32_t input) {
    constexpr float half = 0.5F;
    return menu::natives::controlValue.call<float>(0, input) > half;
}

/* Something that neither a block nor a blow should spoil. */
bool isGrabbingOrAiming() {
    return isPressed(textKeyOf("input_melee_grapple")) || isPressed(textKeyOf("input_aim"));
}

bool isMoving() {
    constexpr int32_t still = 40;
    const Stick stick = padInput().leftStick;
    return (stick.x * stick.x) + (stick.y * stick.y) > still * still;
}

/* Presses a button of the fight for a while, whichever one it is on the controller. */
class Press {
  public:
    static constexpr float tap = 0.1F; /* seconds */

    explicit constexpr Press(uint32_t input) : input_(input) {}

    /* Goes on for at least that long. */
    void start(float seconds = tap) { left_ = left_ > seconds ? left_ : seconds; }
    void shorten() { left_ = left_ < tap ? left_ : tap; }

    void update() {
        if (isDown()) {
            menu::natives::controlPress.call(0, input_, 1.0F);
            left_ -= frameSeconds();
        }
    }

    void end() { left_ = 0.0F; }
    [[nodiscard]] bool isDown() const { return left_ > 0.0F; }

  private:
    uint32_t input_;
    float left_ = 0.0F;
};

/* --- Blocking -------------------------------------------------------------------------------- */

/* Turns the player towards somebody, fast but not at once. */
void face(const Player &player, const Entity &other) {
    constexpr float speed = 3.0F * fullTurn; /* in a second */
    constexpr float closeEnough = 5.0F * degree;
    const Vec3 way = other.position() - player.position();
    const Vec3 front = player.forward();
    const float heading = headingOf(front.x, front.y);
    const float turn = withinTurn(headingOf(way.x, way.y) - heading);
    const float left = turn > pi ? turn - fullTurn : turn;
    if (left > -closeEnough && left < closeEnough) {
        return;
    }
    const float step = speed * frameSeconds();
    const float next = heading + clamp(left, -step, step);
    player.turnTo({.x = -sin(next), .y = cos(next)}, {.x = cos(next), .y = sin(next)});
}

/* A move of somebody near the player. */
struct Blow {
    uintptr_t attacker = 0;
    Move move;
    float hitPhase = 0.0F;
    float left = 0.0F; /* seconds until it hits */
    bool isAtPlayer = false;
    bool isUndone = false;
    bool isAnswered = false; /* or needs no answer */
    bool isSeen = false;     /* in this frame */
};

class Blocker {
  public:
    void update(const Player &player) {
        undoHarm(player);
        if (!canBlock(player)) {
            stop();
            return;
        }
        watchBlows();
        const bool isBusy = isGrabbingOrAiming();
        const bool isActing = isBusy || isPressed(attackInput);
        const bool isStill = !isMoving();
        if (isActing) {
            block_.end();
        } else if (!isStill) {
            block_.shorten(); /* together with the stick, the button is for running */
        }
        for (Blow &blow : blows_) {
            if (!blow.isAnswered && !isActing) {
                blow.isAnswered = block(blow, isStill);
            }
        }
        if (isStill && !isActing) {
            faceNextBlow(player);
        }
        if (hitBack && !isBusy) {
            answer(player);
        } else {
            attack_.end();
        }
        sinceBlock_ = block_.isDown() ? 0.0F : sinceBlock_ + frameSeconds();
        block_.update();
        attack_.update();
    }

    /* Somebody near the player makes a move. The clip has to be searched for a hit only once. */
    void see(uintptr_t person, const Move &move) {
        for (Blow &blow : blows_) {
            if (blow.attacker == person && move.goesOnFrom(blow.move)) {
                blow.move = move;
                blow.isSeen = true;
                return;
            }
        }
        const float hitPhase = isReaction(move) || isBlocked(move) ? -1.0F : melee::hitsOf(move.clip).start;
        blows_.add({
            .attacker = person,
            .move = move,
            .hitPhase = hitPhase,
            .isAnswered = hitPhase < 0.0F || hitPhase < move.phase,
            .isSeen = true,
        });
    }

    void stop() {
        blows_.clear();
        block_.end();
        attack_.end();
        sinceBlock_ = longAgo;
        health_ = 0;
    }

  private:
    static constexpr float longAgo = 100.0F; /* seconds */

    static bool canBlock(const Player &player) {
        return player && player.isAlive() && !player.vehicle() && menu::natives::playerHasControl.call<bool>(0) &&
               !menu::natives::pedIsDown.call<bool>(player) && !menu::natives::pedSwimming.call<bool>(player);
    }

    static bool fightsPlayer(uintptr_t person) {
        return menu::natives::pedMeleeTarget.call<Person>(Entity::of(person)) == Player::current();
    }

    /*
     * Returns whether the blow needs nothing more. The game decides early whether a strike is blocked, so the player
     * has to stand there blocking by then. For a grab it wants a new press shortly before.
     */
    bool block(const Blow &blow, bool isStill) {
        constexpr float beforeStrike = 0.8F; /* seconds */
        constexpr float beforeGrab = 0.25F;
        if (blow.left < 0.0F) {
            return true;
        }
        const bool isGuarded = isStill && blow.move.has(strike);
        if (blow.left > (isGuarded ? beforeStrike : beforeGrab)) {
            return false;
        }
        const bool isHeldByPlayer = !block_.isDown() && isPressed(blockInput);
        if (blow.isAtPlayer && !isHeldByPlayer) {
            block_.start(isGuarded ? blow.left + Press::tap : Press::tap);
            return true;
        }
        return blow.left <= beforeGrab;
    }

    /* Gives back what a blow has cost that landed in spite of all. The player has to lose it while they reel from one,
     * so that a fall or a shot at another time still hurts. */
    void undoHarm(const Player &player) {
        constexpr float early = 0.1F; /* seconds */
        constexpr float late = 0.6F;  /* a fist can be on its way for a while */
        constexpr int32_t mostHarm = 40;
        const int32_t before = health_;
        health_ = player ? player.health() : 0;
        const int32_t harm = before - health_;
        if (health_ <= 0 || harm <= 0 || harm > mostHarm) {
            return;
        }
        const Move own = moveOf(player.object());
        if (!(own && isReaction(own)) && !menu::natives::pedIsDown.call<bool>(player)) {
            return;
        }
        for (Blow &blow : blows_) {
            if (blow.isAtPlayer && !blow.isUndone && blow.hitPhase >= 0.0F && blow.left < early && blow.left > -late) {
                blow.isUndone = true;
                player.setHealth(before);
                health_ = before;
                return;
            }
        }
    }

    /* The game only lets somebody block what comes from the front. */
    void faceNextBlow(const Player &player) {
        const Blow *next = nullptr;
        float soonest = 1.0F; /* seconds */
        for (const Blow &blow : blows_) {
            if (blow.isAtPlayer && blow.move.has(strike) && blow.left > 0.0F && blow.left < soonest) {
                next = &blow;
                soonest = blow.left;
            }
        }
        const Move own = next != nullptr ? moveOf(player.object()) : Move{};
        if (next != nullptr && (!own || (isReaction(own) && !isPartOfAPair(own)))) {
            face(player, Entity::of(next->attacker));
        }
    }

    void watchBlows() {
        constexpr float reach = 4.0F; /* metres; some blows begin with a step or a jump */
        for (Blow &blow : blows_) {
            blow.isSeen = false;
        }
        eachObjectNear(EntityKind::Person, reach, lookAt);
        for (int32_t i = blows_.size() - 1; i >= 0; i--) {
            Blow &blow = blows_[i];
            if (!blow.isSeen) {
                blows_.remove(i);
                continue;
            }
            blow.left = blow.move.secondsTo(blow.hitPhase);
            blow.isAtPlayer = blow.hitPhase >= 0.0F && fightsPlayer(blow.attacker);
        }
    }

    static void lookAt(uintptr_t object);

    /* After a block the game waits for an attack, so this presses until the player does something else. */
    void answer(const Player &player) {
        constexpr float longest = 1.0F; /* seconds from the last press to the end of the block */
        constexpr float between = 0.1F;
        const Move own = sinceBlock_ < longest ? moveOf(player.object()) : Move{};
        if (!own || !hasBlocked(own)) {
            attack_.end();
            sinceAttack_ = between;
            return;
        }
        if (attack_.isDown()) {
            sinceAttack_ = 0.0F;
            return;
        }
        sinceAttack_ += frameSeconds();
        if (sinceAttack_ >= between) {
            attack_.start();
        }
    }

    FixedList<Blow, 16> blows_;
    Press block_{blockInput};
    Press attack_{attackInput};
    float sinceBlock_ = longAgo;
    float sinceAttack_ = 0.0F;
    int32_t health_ = 0;
};

Blocker blocker;

void Blocker::lookAt(uintptr_t object) {
    if (const Move move = moveOf(object)) {
        blocker.see(object, move);
    }
}

void frame() {
    if (autoBlock) {
        blocker.update(Player::current());
    } else {
        blocker.stop();
    }
}

constexpr Setting settings[] = {
    {"auto_block", autoBlock, false},
    {"auto_block_hit_back", hitBack, false},
};

constexpr Item items[] = {
    Toggle("Auto block", autoBlock)
        .foundBy("fight punch kick dodge parry")
        .needs(needs<nearbyNeeds, Entity::turnNeeds, Person::healthNeeds, taskNeeds, menu::natives::pedMeleeTarget,
                     menu::natives::controlPress, menu::natives::controlValue, menu::natives::playerHasControl,
                     menu::natives::pedIsDown, menu::natives::pedSwimming>)
        .about("You block fists by yourself, and blows cost you no health"),
    Toggle("Hit back", hitBack).partOf([] { return autoBlock; }).about("You strike right after each block"),
};

} // namespace

const Feature blockFeature = {.settings = settings, .frame = frame};
const Rows blockRows = items;
