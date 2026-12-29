#pragma once

#include "common/arranged.hpp"

/*
 * What stands where in the menu. Each file has one row of the main menu, with the pages behind it: change the order,
 * the headings and the names of the pages there. What a row does is in pages/, with the feature that it belongs to.
 */

extern const ol::Page mainPage;

extern ol::Page playerTree;
extern ol::Page policeTree;
extern ol::Page vehiclesTree;
extern ol::Page weaponsTree;
extern ol::Page teleportTree;
extern ol::Page worldTree;
extern ol::Page peopleTree;
extern ol::Page looksTree;
extern ol::Page animationsTree;
extern ol::Page storyTree;
extern ol::Page objectsTree;
extern ol::Page screenTree;
extern ol::Page settingsTree;

extern const ArrangedPages playerPages;
extern const ArrangedPages policePages;
extern const ArrangedPages vehiclesPages;
extern const ArrangedPages weaponsPages;
extern const ArrangedPages teleportPages;
extern const ArrangedPages worldPages;
extern const ArrangedPages peoplePages;
extern const ArrangedPages looksPages;
extern const ArrangedPages animationsPages;
extern const ArrangedPages storyPages;
extern const ArrangedPages objectsPages;
extern const ArrangedPages screenPages;
extern const ArrangedPages settingsPages;

/* Puts all of them together. */
void arrangePages();
