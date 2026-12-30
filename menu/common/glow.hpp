#pragma once

#include "common/fixed_list.hpp"

/*
 * Lets people, vehicles and objects shine in a colour, also behind walls. The game does this while the player uses
 * Focus, with an effect for the whole picture and a mask for each entity.
 */

/* How much of each layer of the effect an entity gets. The game keeps it with what it draws the entity with. */
struct GlowMask {
    uint32_t layers = 0; /* a byte each for the four that have a colour */
    uint16_t others = 0; /* what else Focus has, which is not for us */
    uint8_t throughWalls = 0;

    friend constexpr bool operator==(const GlowMask &a, const GlowMask &b) = default;
};

/* The effect that shows the masks. It has four layers, and a layer covers the ones before it. */
class GlowPicture {
  public:
    static constexpr int32_t layerCount = 4;

    /* Call it in every frame. It rests while the game uses masks itself. */
    void update(bool isWanted);

    [[nodiscard]] bool isOn() const { return stage_ == Stage::On; }
    [[nodiscard]] bool isGone() const { return stage_ == Stage::Off; }

    /* The number of the layer with this colour, or -1 while all of them are in use for others. */
    int32_t layerFor(uint32_t color);

    /* Call it after each frame, with a bit for each layer that is still seen. The others may get a new colour. */
    void keepLayers(uint32_t seen);

  private:
    enum class Stage : uint8_t { Off, On, Ending };

    struct Look {
        uint32_t color = 0; /* as the game has it, red in the lowest byte */
        float brightness = 0.0F;
        bool isPlain = false; /* one colour, and not a change of what is there */
    };

    struct Layer {
        Look before;
        uint32_t color = 0; /* that we were asked for */
    };

    static constexpr int32_t mostParts = 16;

    [[nodiscard]] bool isFree() const;
    bool start();
    void keepOn();
    bool borrowParts();
    void giveBackParts();
    static uintptr_t layerPlace(uintptr_t effect, int32_t index);
    static Look readLook(uintptr_t place);
    static void writeLook(uintptr_t place, const Look &look);
    void paint(uintptr_t effect, int32_t index, uint32_t color);

    Stage stage_ = Stage::Off;
    bool hasMasks_ = false; /* the switch for all masks is on because of us */
    int32_t partCount_ = 0;
    float strengths_[mostParts] = {}; /* that the parts of the effect had */
    Layer layers_[layerCount] = {};
    uint32_t taken_ = 0;   /* a bit for each layer */
    uint32_t claimed_ = 0; /* those of them that were asked for in this frame */
    uint32_t exact_ = 0;   /* and those with exactly their colour */
    uint32_t wasExact_ = 0;
};

class Glow {
  public:
    /* Call it in each frame for everything that is to shine, and `update` once in every frame. */
    void show(const ol::Entity &entity, uint32_t color, bool onlyBehindWalls);

    /* Gives back what was not shown since the last time. */
    void update();

    /* Whether everything is as it was. */
    [[nodiscard]] bool isGone() const { return marks_.isEmpty() && picture_.isGone(); }

  private:
    struct Mark {
        ol::Entity entity;
        GlowMask before;
        GlowMask shown;
        bool isWanted = false;
        bool isHidden = false; /* behind a wall */
    };

    static constexpr int32_t mostMarks = 96; /* with what people hold and wear */
    static constexpr int32_t mostChanges = 24;

    Mark *markOf(const ol::Entity &entity, const GlowMask &current);
    void setMask(const ol::Entity &entity, const GlowMask *mask);
    static void giveBack(const Mark &mark);

    GlowPicture picture_;
    FixedList<Mark, mostMarks> marks_;
    int32_t changesLeft_ = 0; /* in this frame */
    bool isWanted_ = false;
};

inline constexpr auto glowNeeds =
    ol::listOf<menu::natives::pictureEffectOn, menu::natives::pictureEffectStart, menu::natives::pictureEffectStop,
               menu::natives::entityMasksOn, menu::natives::entityMasksOff, menu::natives::entityOccluded,
               menu::addresses::entityMask, menu::addresses::entityMasksUsed, menu::addresses::pictureEffects,
               menu::addresses::entityAttachment, ol::addresses::entityObject, ol::addresses::entityHandle>;
