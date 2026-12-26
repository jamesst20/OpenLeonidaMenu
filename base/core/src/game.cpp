#include "ol/game.hpp"

#include "core/host.hpp"
#include "ol/log.hpp"
#include "ol/memory.hpp"
#include "ol/native.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr uint64_t helpTime = 10'000'000; /* microseconds: about how long the game shows a text */
constexpr float defaultFrame = 1.0F / 30.0F;
constexpr float longestFrame = 0.1F;

char lastHelp[160];
uint64_t lastHelpTime;

/* The game shows every text it gets, one after the other. */
bool isOnScreen(const char *text) {
    return sameText(lastHelp, text) && clockMicroseconds() - lastHelpTime < helpTime;
}

} // namespace

bool OffsetId::isKnown() const {
    return host() && index > 0 && index < offsetCount && host()->offsets[index] != unknownOffset;
}

uint64_t OffsetId::raw() const {
    return isKnown() ? host()->offsets[index] : 0;
}

bool areKnown(const OffsetId *list) {
    for (; list && list->index != 0; list++) {
        if (!list->isKnown()) {
            return false;
        }
    }
    return true;
}

const char *gameVersion() {
    return host() && host()->gameVersion ? host()->gameVersion : "unknown";
}

const char *gameTitle() {
    return host() && host()->gameTitle ? host()->gameTitle : "unknown";
}

uint64_t clockMicroseconds() {
    return host() && host()->clock ? host()->clock() : 0;
}

int32_t cpuTemperature() {
    return host() && host()->shared ? host()->shared->cpuTemperature : 0;
}

int32_t chipTemperature() {
    return host() && host()->shared ? host()->shared->chipTemperature : 0;
}

int32_t fanSpeed() {
    return host() && host()->shared ? host()->shared->fanSpeed : 0;
}

float frameSeconds() {
    const auto seconds = natives::frameTime.call<float>();
    return seconds > 0.0F && seconds <= longestFrame ? seconds : defaultFrame;
}

void resetHelp() {
    lastHelp[0] = '\0';
}

bool showHelp(const char *text) {
    auto *const show = addresses::showHelp.function<void(uintptr_t manager, const char *text)>();
    const uintptr_t manager = memory::readPointer(addresses::helpManager.get());
    if (!show || !manager || memory::read<uint8_t>(addresses::helpEnabled.get()) == 0) {
        return false;
    }
    if (!isOnScreen(text)) {
        show(manager, text);
        TextWriter(lastHelp).append(text);
        lastHelpTime = clockMicroseconds();
    }
    return true;
}

void log(const char *message) {
    if (host()) {
        host()->shared->log(message);
    }
}

} // namespace ol
