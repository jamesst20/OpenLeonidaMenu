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

    /* Plays two independent clips synchronized to a shared world anchor and heading (radians). */
    void playSynced(const ol::Person &person, const ol::Vec3 &anchor, float yawRadians, float blendSeconds,
                    bool loop = false) const;

    /* Plays synchronized to a world anchor and heading (radians), as used by two-person scenes. */
    void playAnchored(const ol::Person &person, const ol::Vec3 &anchor, float yawRadians, float blendIn,
                      bool hasNextStage) const;

    /* How far somebody is with it, from 0 to 1. 0 when they do not play it. */
    [[nodiscard]] float progress(const ol::Person &person) const;
};

/* Loads the file of one or two clips, which takes some frames. */
class ClipLoader {
  public:
    using Ready = void (*)();

    explicit constexpr ClipLoader(Ready ready) : ready_(ready) {}

    void load(const Clip &clip);
    void loadPair(const Clip &first, const Clip &second);
    void cancel() {
        wanted_ = {};
        second_ = {};
    }
    [[nodiscard]] bool isLoading() const { return static_cast<bool>(wanted_); }

    /* Call it in every frame. */
    void update();

  private:
    Ready ready_;
    Clip wanted_; /* the one that still loads, or none */
    Clip second_; /* optional second dictionary to load alongside wanted_ */
    uint32_t askedAt_ = 0;
};

inline constexpr auto clipNeeds =
    ol::listOf<menu::natives::animationLoaded, menu::natives::animationLoad, menu::natives::pedAnimate>;
