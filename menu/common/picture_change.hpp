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
};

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
