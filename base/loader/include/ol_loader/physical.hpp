#pragma once

#include "ol_loader/process.hpp"

namespace ol::loader {

/* Writes a process's data through its physical address, as the debugger's own write fails on newer firmware. Never
 * writes code, see page_tables.hpp. */
bool writePhysical(const Process &process, uint64_t address, Bytes bytes);

} // namespace ol::loader
