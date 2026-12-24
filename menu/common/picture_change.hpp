#pragma once

#include "ol/ol.hpp"

/* The game has thousands of them by name, for the weather, aiming and so on. Each sets some numbers of the picture. */
struct PictureChange {
    struct Number {
        uint32_t id;
        float value;
        float unknown;
    };

    uint32_t capacity;
    uint32_t count;
    Number *numbers;
    uint8_t unknown[0x40];
    int32_t priority; /* of the changes that are shown, the one with the highest sets a number */
};

static_assert(offsetof(PictureChange, priority) == 0x50);

/* The one with this name, or nullptr. */
const PictureChange *findPictureChange(uint32_t name);

/* Shows one of the changes for as long as it is on. */
class ShownChange {
  public:
    explicit constexpr ShownChange(uint32_t name) : name_(name) {}

    /* It may still be there from when the menu was loaded before. */
    void reset() { isShown_ = true; }

    /* Call it in every frame. */
    void update(bool on);

  private:
    uint64_t show() const;

    uint32_t name_;
    bool isShown_ = false;
};

inline constexpr auto shownChangeNeeds =
    ol::listOf<menu::addresses::pictureChangeAdd, menu::addresses::pictureChangesShown>;

/* Shows numbers that none of the changes has. One that the game can spare gets them meanwhile. */
class BorrowedChange {
  public:
    using Number = PictureChange::Number;

    /* `size` is how many numbers it has. */
    constexpr BorrowedChange(uint32_t name, uint32_t size) : shown_(name), name_(name), size_(size) {}

    /* It may still be there from when the menu was loaded before. */
    void reset();

    /* Call one of the two in every frame. The first number tells that they are ours, so it always has the same id. */
    template <uint32_t Count> void show(const Number (&numbers)[Count]) { show(numbers, Count); }
    /* `normal` is the first number with a value that changes nothing. It gets that when its own numbers are not known,
     * because they were lent before the menu was loaded again. */
    void hide(Number normal);

  private:
    static constexpr uint32_t most = 24;

    Number *find() const;
    void show(const Number *numbers, uint32_t count);

    ShownChange shown_;
    uint32_t name_;
    uint32_t size_;
    Number kept_[most] = {};
    bool isKept_ = false;
    bool isLent_ = false;
};

inline constexpr auto borrowedChangeNeeds = ol::listOf<shownChangeNeeds, menu::addresses::pictureChanges>;
