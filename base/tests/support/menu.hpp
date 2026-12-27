#pragma once

#include "ol/ol.hpp"

/* The menu the base is tested with. */

namespace ol::test {

extern bool flag;
extern int32_t speed;
extern int32_t color;
extern float size;
extern uint32_t numbers[4];
extern char name[8];

/* How often its feature's hooks ran. */
extern int32_t inits;
extern int32_t frameCalls;
extern int32_t backgroundCalls;

/* What its feature hears about. A test sets what it needs. */
extern Events events;

/* Called by the feature's frame hook, if set. */
extern void (*onFrame)();

/* The same for the hooks on the render thread. */
extern void (*onRender)();
extern void (*onHudGone)();

/* Whether the menu has the quick wheel. Set it before test::start. */
void useQuickWheel(bool on);

} // namespace ol::test
