#pragma once

#include "common/fixed_list.hpp"

/* Whom the aimbot may aim at, and where on the screen they are. */

/* A way to turn, in radians. */
struct Turn {
    float left = 0.0F; /* the heading grows to the left */
    float up = 0.0F;

    [[nodiscard]] float size() const { return __builtin_sqrtf((left * left) + (up * up)); }
};

/* Where the camera is and looks. */
class Gaze {
  public:
    static Gaze now();

    [[nodiscard]] const ol::Vec3 &place() const { return place_; }
    [[nodiscard]] float heading() const { return heading_; }
    [[nodiscard]] float pitch() const { return pitch_; }

    /* What to add to the heading and the pitch to look at a place. */
    [[nodiscard]] Turn turnTo(const ol::Vec3 &point) const;

    /* The same turn as it looks on the screen: up high, a turn of the heading moves the picture less. */
    [[nodiscard]] Turn onScreen(const Turn &turn) const { return {.left = turn.left * flatness_, .up = turn.up}; }

  private:
    ol::Vec3 place_;
    float heading_ = 0.0F;
    float pitch_ = 0.0F;
    float flatness_ = 1.0F;
};

struct TargetRules {
    int32_t part = 0; /* one of aimPartNames */
    bool animals = false;
    bool police = true;
    bool inVehicles = true;
    bool enemiesOnly = false;
    int32_t reach = 0; /* metres */
};
extern TargetRules targetRules;
extern const char *const aimPartNames[];

struct Target {
    static constexpr float never = 1000.0F;

    ol::Person person;
    ol::Vec3 point;          /* where to aim */
    Turn turn;               /* to look there */
    float angle = 0.0F;      /* from the crosshair */
    float distance = 0.0F;   /* metres */
    float unchecked = never; /* seconds since the last look for walls */
    float unseen = never;    /* seconds since nothing was in the way */
    float quiet = never;     /* seconds since they shot at the player */
    bool isEnemy = false;

    /* Going behind a wall for a moment does not count. */
    [[nodiscard]] bool isVisible() const { return unseen < 0.5F; }

    /* As an angle on the screen. */
    [[nodiscard]] float halfWidth() const { return 0.25F / (distance + 0.5F); }

    void aimFrom(const Gaze &gaze);

    /* The smaller, the better: near the crosshair, near the player, and rather who is dangerous. */
    [[nodiscard]] float rank() const;
};

/*
 * The people around the crosshair. Looking for them and for walls takes the game some time, so a crowd is spread over
 * several frames.
 */
class TargetList {
  public:
    void clear();

    /* Call it in every frame in which the list is used. `widest` is how far from the crosshair somebody may be. */
    void update(const Gaze &gaze, float widest, float seconds);

    /* Keeps an eye on somebody: they stay in the list wherever the crosshair goes, and walls are looked for more
     * often. An empty one ends it. */
    void follow(const ol::Person &person) { followed_ = person; }

    /* Whom it follows. nullptr when they are dead, too far away or not wanted any more. */
    [[nodiscard]] Target *followed();

    /* The best one that can be seen, or nullptr. The followed one is preferred to others that are about as good. Those
     * near the player may be further from the crosshair by half their width. */
    [[nodiscard]] Target *best(float widest);

    /* The next one besides the followed one in a direction on the screen, or nullptr. The direction is one long. */
    [[nodiscard]] Target *nextTo(const Turn &from, const Turn &direction, const Gaze &gaze);

    /* At once, for a shot. Returns nullptr when nobody can be seen. */
    [[nodiscard]] Target *findNow(const Gaze &gaze, float widest);

  private:
    static constexpr int32_t most = 16;

    void search(const Gaze &gaze, float widest);
    void move(const Gaze &gaze, float seconds);
    /* Returns nullptr when nobody has to be looked at now. */
    [[nodiscard]] Target *nextToCheck();

    FixedList<Target, most> targets_;
    float untilSearch_ = 0.0F;
    ol::Person followed_;
};
