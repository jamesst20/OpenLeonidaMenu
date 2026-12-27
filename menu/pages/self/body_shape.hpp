#pragma once

#include "common/parts.hpp"
#include "common/shapes.hpp"

/* The body of the story's two characters. The game builds it from parts like clothes, and saves them. */
extern ol::Page bodyShapePage;
extern const ol::Feature bodyShapeFeature;

/* A body as numbers for the settings. The parts are kept by id, as their places can differ between game versions. */
class SavedBody {
  public:
    static constexpr int32_t size = 79;

    constexpr ol::List<uint32_t> numbers() { return numbers_; }

    [[nodiscard]] bool isEmpty() const;

    /* Whose body it is. */
    [[nodiscard]] int32_t character() const;

    void clear();

    /* The body that the player has now, or puts this one on. They tell the player when the game does not allow it, and
     * return false. */
    bool save();
    bool use() const; // NOLINT(modernize-use-nodiscard): it tells the player itself

  private:
    uint32_t numbers_[size] = {};
};

/* A new body still loads. The clothes have to wait until then. */
bool isBodyChanging();

inline constexpr auto bodyNeeds = ol::listOf<ol::outfitNeeds, partListNeeds, shapeNeeds>;
