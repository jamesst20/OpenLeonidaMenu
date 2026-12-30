#pragma once

#include "ol/ol.hpp"

/* An animation file and one of the clips in it. */
struct Clip {
    uint32_t file = 0;
    uint32_t name = 0;

    static constexpr Clip of(const ol::CatalogEntry &entry) {
        return {.file = static_cast<uint32_t>(entry.id >> 32U), .name = static_cast<uint32_t>(entry.id)};
    }

    /* As in the lists. */
    [[nodiscard]] constexpr uint64_t id() const { return (static_cast<uint64_t>(file) << 32U) | name; }

    explicit constexpr operator bool() const { return file != 0; }
    friend constexpr bool operator==(const Clip &, const Clip &) = default;

    /* The file must be loaded. */
    void play(const ol::Person &person, float blendSeconds, bool loop = false) const;

    /* How far somebody is with it, from 0 to 1. 0 when they do not play it. */
    [[nodiscard]] float progress(const ol::Person &person) const;
};

/* Loads the file of a clip, which takes some frames. */
class ClipLoader {
  public:
    using Ready = void (*)();

    explicit constexpr ClipLoader(Ready ready) : ready_(ready) {}

    void load(const Clip &clip);
    void cancel() { wanted_ = {}; }
    [[nodiscard]] bool isLoading() const { return static_cast<bool>(wanted_); }

    /* Call it in every frame. */
    void update();

  private:
    Ready ready_;
    Clip wanted_; /* the one that still loads, or none */
    uint32_t askedAt_ = 0;
};

inline constexpr auto clipNeeds =
    ol::listOf<menu::natives::animationLoaded, menu::natives::animationLoad, menu::natives::pedAnimate>;
