#pragma once

#include "core/search.hpp"
#include "ol/input.hpp"
#include "ol/quick_wheel.hpp"

/* What the core does with the quick wheel. Without quickWheelFeature in the menu, none of it does anything. */

namespace ol {

/* What decides whether the wheel can be on the screen. */
struct WheelConditions {
    bool canShow = false; /* the game is on, and draws the HUD */
    bool isMenuOpen = false;
    uint32_t openCombo = 0; /* of the menu, which goes first */
    uint32_t claimed = 0;   /* the buttons that a feature uses together with R3 */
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

/* Puts the selected row on the wheel, or 0 for a menu without it. */
uint32_t wheelRowButton();

/* Puts a row on the wheel or takes it off, and tells the player so. */
void changeWheel(const PageRow &row);

/* What wheelRowButton does with a row, for the hint, or nullptr. */
const char *wheelActionOf(const PageRow &row);

} // namespace ol
