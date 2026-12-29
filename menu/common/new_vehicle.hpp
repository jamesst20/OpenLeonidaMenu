#pragma once

#include "ol/ol.hpp"

/* Runs a function when a vehicle that was just made is finished. One whose parts change before that has no lights. */
template <typename Work> ol::Task onceFinished(Work work) {
    return ol::Scheduler::later({.frames = 20}, work);
}
