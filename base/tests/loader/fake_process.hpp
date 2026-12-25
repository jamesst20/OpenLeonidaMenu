#pragma once

#include "ol_loader/process.hpp"

#include <string>
#include <vector>

/* What the fake process says about itself. Without mappings, all of this program can be read. */
struct FakeProcess {
    std::vector<ol::loader::Process::Mapping> mappings;
    std::vector<std::string> log;
    std::string title;
    std::string version;
    uint64_t base = 0;
    int writes = 0;
    int failAtWrite = 0; /* counts from 1 */
};
extern FakeProcess fakeProcess;
