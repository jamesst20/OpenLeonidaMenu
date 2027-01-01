#pragma once

#include "core/row_path.hpp"
#include "ol/input.hpp"
#include "ol/quick_wheel.hpp"

/* What the core does with the quick wheel. Without quickWheelFeature in the menu, none of it does anything. */

namespace ol {

/* What decides whether the wheel can be on the screen. */
struct WheelConditions {
    bool canShow = false; /* the game is on, and draws the HUD */
    bool isMenuOpen = false;
    uint32_t openCombo = 0;   /* of the menu, which goes first */
    uint32_t hotkeyGuard = 0; /* while all of these are held, neither the wheel nor the menu opens */
    uint32_t claimed = 0;     /* the buttons that a feature uses together with R3 */
};

/* What came of one frame. */
struct WheelFrame {
    Input input;               /* what is left of the controller for the features and the menu */
    bool used = false;         /* a row, so settings may have changed */
    List<const int32_t> steps; /* the rows that lead to a page to open the menu at, or none */
};

void resetWheel();

/* Applies one frame of the controller, before the features run. */
WheelFrame updateWheel(const Input &controller, const WheelConditions &conditions);

/* What opens the wheel when it is all held, or 0. */
uint32_t wheelCombo();

/* What the game does not see right now. */
uint32_t wheelButtonsToHide();
bool wheelTakesRightStick();

/* Its rows may only be changed while it is not: see wheel_rows.hpp. */
bool isWheelShown();

/* Shows the wheel in place of the open menu, for the player to move its rows and take them off. It gets this row first,
 * unless the path is empty or the row is on it already: on the page that was shown last, or on the next one with
 * room. */
void arrangeWheel(const RowPath &path);
bool isArrangingWheel();

} // namespace ol
