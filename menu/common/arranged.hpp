#pragma once

#include "ol/ol.hpp"

/*
 * Pages whose rows come from several features. A feature has its rows in groups, and a file in tree/ puts the groups on
 * pages:
 *
 *     constexpr Part jumpParts[] = {superJumpRows, Section("In the air"), airDashRows, Submenu("Flying", flyingPage)};
 *     Page jumpPage = {.title = "Jump"};
 *     constexpr ArrangedPage pages[] = {{jumpPage, jumpParts}};
 *     const ArrangedPages jumpPages = pages;
 */

using Rows = ol::List<const ol::Item>;

/* A group of rows, or one row. */
class Part {
  public:
    explicit(false) constexpr Part(const Rows &rows) : rows_(&rows) {}
    explicit(false) constexpr Part(const ol::Item &row) : row_(row) {}

    [[nodiscard]] Rows rows() const { return rows_ ? *rows_ : Rows{&row_, 1}; }

  private:
    const Rows *rows_ = nullptr;
    ol::Item row_;
};

struct ArrangedPage {
    constexpr ArrangedPage(ol::Page &page, ol::List<const Part> parts) : page(page), parts(parts) {}

    ol::Page &page;
    ol::List<const Part> parts;
};

using ArrangedPages = ol::List<const ArrangedPage>;

/* Gives all these pages their rows. Call it once, with everything. */
void arrange(ol::List<const ArrangedPages *const> all);

/* Whether a row on a page is one of the group. */
bool isOneOf(const ol::Item &row, const Rows &rows);
