#pragma once

#include "common/parts.hpp"

/* Knows a body by its parts, such as the head, because the model of a person stays the same in most other bodies. */
class KnownBody {
  public:
    void remember(const ol::Person &person) { parts_ = partsOf(person); }
    void forget() { parts_.clear(); }

    /* Another body may share a few parts. */
    [[nodiscard]] bool isMostlyWornBy(const ol::Person &person) const { return countOn(person) * 2 > parts_.size(); }

    /* Also when the parts are not known. */
    [[nodiscard]] bool isWholeOn(const ol::Person &person) const { return countOn(person) == parts_.size(); }

  private:
    [[nodiscard]] int32_t countOn(const ol::Person &person) const;
    static PartList::Parts partsOf(const ol::Person &person);

    PartList::Parts parts_;
};
