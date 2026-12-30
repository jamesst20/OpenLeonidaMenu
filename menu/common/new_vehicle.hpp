#pragma once

#include "ol/ol.hpp"

/* What a new vehicle needs until it is finished. One whose parts change before that has no lights. */
inline constexpr int32_t framesToFinish = 20;

/* Runs a function when a vehicle that was just made is finished. */
template <typename Work> ol::Task onceFinished(Work work) {
    return ol::Scheduler::later({.frames = framesToFinish}, work);
}
