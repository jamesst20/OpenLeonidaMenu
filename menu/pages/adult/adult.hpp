#pragma once

#include "ol/ol.hpp"

/* Adult content pages for the Animations, Player Model and Bodyguard menus. */
extern ol::Page adultAnimationsPage;
extern const ol::Page playerAdultPage;
extern const ol::Page bodyguardAdultPage;
extern const ol::Feature adultFeature;

namespace adult {

/* Starts a manual strip batch, so a failure message shows only if nobody in the batch was stripped. */
void beginStripBatch();
void stripEntity(const ol::Entity &entity, bool remember = true);
void finishStripBatch();

/* Queues a ped for Strip (loop), skipping already-stripped or naked peds. */
void stripEntityForLoop(const ol::Entity &entity);
void clearLoopStripHistory();

/* Restores clothes remembered before stripping; returns false if none were saved for them. */
bool dressEntity(const ol::Entity &entity);

} // namespace adult
