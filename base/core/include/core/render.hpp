#pragma once

/* Draws the published view inside the game's HUD movie, on the render thread. */

namespace ol {

void resetRendering();
void renderMenu(const void *holder);

/* Whether the menu can be shown right now: the HUD is rendering and the menu images are loaded. */
bool isRenderReady();

} // namespace ol
