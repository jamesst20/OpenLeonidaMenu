#pragma once

#include "ol/ol.hpp"

/* The values that shape the body of a person, such as the size of the biceps. Most go from 0 to 1. A person only has
 * some of them, and they go back to normal when the person is made again. Use it within the same frame only. */
class BodyShapes {
  public:
    explicit BodyShapes(const ol::Person &person);

    explicit operator bool() const { return address_ != 0; }

    /* Returns false when the person does not have this one. */
    bool get(uint32_t name, float &out) const;
    void set(uint32_t name, float value) const;

  private:
    uintptr_t address_ = 0;
};

inline constexpr auto shapeNeeds = ol::listOf<menu::addresses::personShapes, menu::addresses::shapeSet>;
