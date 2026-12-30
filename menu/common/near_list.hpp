#pragma once

#include "common/entity_box.hpp"
#include "common/fixed_list.hpp"

/*
 * A page with the people, vehicles or objects near the player, which looks the same for all of them. The nearest comes
 * first, as "Name (12 m)", and the last row looks again. While the cursor is on one, a box in the world shows which it
 * is.
 *
 *     void openPeople(const Page &) { list.open(peoplePage, {.kind = EntityKind::Person, .itemFor = itemFor}); }
 */

inline constexpr int32_t mostNear = 32;
using NearEntities = FixedList<ol::Entity, mostNear>;

/* Takes the address, as the game has few handles, see eachObjectNear. */
using IsWanted = bool (*)(uintptr_t object);

/* The nearest first. When there are too many, the ones that are far away are left out. */
NearEntities findNear(ol::EntityKind kind, float radius, IsWanted isWanted);

class NearList {
  public:
    struct Row {
        ol::Entity entity;
        bool isOn = false; /* for a page with switches */
        char label[48] = {};
    };

    struct Rules {
        ol::EntityKind kind = ol::EntityKind::None;
        float radius = 0.0F; /* metres */
        IsWanted isWanted = nullptr;

        /* What the row does. It gets its `with` from the list. */
        ol::Item (*itemFor)(Row &row) = nullptr;
        const ol::OffsetId *needs = nullptr;
    };

    /* Call it when the page opens. */
    void open(ol::Page &page, const Rules &rules);

    /* Whether the cursor is on this page. Call it every frame to mark the one under it. */
    bool markSelected() const;

  private:
    void collect();

    ol::Page *page_ = nullptr;
    Rules rules_;
    FixedList<Row, mostNear> rows_;
    ol::Item items_[mostNear + 2];
};

inline constexpr uint32_t nearColor = 0xFFC83C;

/* Whole metres from the player. */
int32_t metresTo(const ol::Entity &entity);

/* "Name (12 m)" */
void writeNear(ol::TextWriter &out, const ol::Entity &entity);

/* A box around it, with how far away it is. */
void markNear(const ol::Entity &entity);
