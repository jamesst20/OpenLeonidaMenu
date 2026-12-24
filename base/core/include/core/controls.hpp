#pragma once

#include "ol/settings.hpp"
#include "ol/text.hpp"
#include "ol/theme.hpp"

namespace ol {

/* The settings behind `config`. */
extern const List<const Setting> baseSettings;

uint32_t openComboButtons();

/* Searches on the page while the menu is open. 0 when it is switched off or cannot work. */
uint32_t searchButton();

/* Appends the open combo as help text, with the game's button icons. */
void writeOpenComboHelp(TextWriter &out);

} // namespace ol
