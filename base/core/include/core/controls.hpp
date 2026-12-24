#pragma once

#include "ol/settings.hpp"
#include "ol/text.hpp"
#include "ol/theme.hpp"

namespace ol {

/* The settings behind `config`. */
extern const List<const Setting> baseSettings;

uint32_t openComboButtons();

/* Appends the open combo as help text, with the game's button icons. */
void writeOpenComboHelp(TextWriter &out);

} // namespace ol
