#include "fake_process.hpp"

#include "ol_loader/log.hpp"

#include <algorithm>
#include <cstring>

/* The game is this program. */

using namespace ol::loader;

FakeProcess fakeProcess;

bool Process::readBytes(uint64_t address, std::span<uint8_t> out) const {
    constexpr int executable = 4;
    const bool isCode = std::ranges::any_of(fakeProcess.mappings, [&](const Mapping &mapping) {
        return address >= mapping.start && address < mapping.end && (mapping.protection & executable) != 0;
    });
    if (!isCode) { /* the console reports success then, but copies nothing */
        std::memcpy(out.data(), reinterpret_cast<const void *>(address), out.size());
    }
    return true;
}

void Process::lookAtCode(uint64_t /*address*/) {
    hidesCode_ = !fakeProcess.mappings.empty();
}

bool Process::write(uint64_t address, Bytes bytes) const {
    std::memcpy(reinterpret_cast<void *>(address), bytes.data(), bytes.size());
    return true;
}

bool Process::writeVerified(uint64_t address, Bytes bytes) const {
    return write(address, bytes);
}

bool Process::patch(uint64_t address, Bytes bytes) const {
    return write(address, bytes);
}

bool Process::replacePointer(uint64_t address, uint64_t before, uint64_t after) const {
    fakeProcess.writes++;
    return fakeProcess.writes != fakeProcess.failAtWrite && read<uint64_t>(address) == before &&
           write(address, bytesOf(after));
}

std::vector<Process::Mapping> Process::mappings() const {
    return fakeProcess.mappings;
}

uint64_t Process::base() const {
    return fakeProcess.base;
}

uint64_t Process::libraryFunction(const char * /*library*/, const char * /*name*/, const char * /*nid*/) const {
    return 1;
}

bool ol::loader::gainDebuggerRights() {
    return true;
}

std::optional<RunningTitle> ol::loader::findRunningTitle(const char *const * /*titleIds*/) {
    return RunningTitle{.process = Process(1), .title = fakeProcess.title};
}

std::optional<std::string> ol::loader::installedVersion(const std::string & /*title*/) {
    return fakeProcess.version.empty() ? std::nullopt : std::optional(fakeProcess.version);
}

void ol::loader::detail::logLine(const char *line) {
    fakeProcess.log.emplace_back(line);
}
