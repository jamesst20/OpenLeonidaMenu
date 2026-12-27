#include "game.hpp"

#include "fake_gfx.hpp"
#include "fake_natives.hpp"

#include "core/play.hpp"
#include "core/view.hpp"
#include "ol/game.hpp"

#include <cstring>

namespace ol::test {

State game;

namespace {

SharedBlock shared;

uint64_t readClock() {
    return game.clock;
}

void showHelpBox(uintptr_t manager, const char *text) {
    if (manager == reinterpret_cast<uintptr_t>(game.helpManager)) {
        game.help = text;
        game.helpCalls++;
    }
    if (game.onHelp) {
        game.onHelp();
    }
}

/* Whether the cursor is on the row with this label. */
bool isSelected(const char *label) {
    static View view;
    if (!copyView(view) || !view.menuOpen) {
        return false;
    }
    for (int32_t i = 0; i < view.rowCount; i++) {
        if (view.rows[i].selected) {
            return std::strcmp(view.rows[i].label, label) == 0;
        }
    }
    return false;
}

void putOffsets() {
    for (uint64_t &offset : game.host.offsets) {
        offset = unknownOffset;
    }
    put(natives::playerHandle, fake::playerHandle);
    put(natives::entityPosition, fake::entityPosition);
    put(addresses::entityObject, fake::entityObject);
    put(values::entityKind, fake::kindField);
    put(values::entityForward, fake::forwardField);
    put(natives::textureLoaded, fake::textureLoaded);
    put(natives::drawTexture, fake::drawTexture);
    put(addresses::textureRequest, fake::requestTexture);
    put(addresses::textureRelease, fake::releaseTexture);
    put(
        natives::frameCount,
        +[](NativeContext *context) { context->result[0].u = static_cast<uint32_t>(game.frameIndex); });
    put(addresses::frameIndex, &game.frameIndex);
    put(addresses::frameDrawn, &game.frameIndex);
    put(addresses::drawLists, fake::drawLists);
    put(addresses::playerPed, &game.player);
    put(addresses::loading, &game.loading);
    put(addresses::focus, &game.focus);
    put(addresses::warp, &game.warp);
    put(addresses::showHelp, showHelpBox);
    put(addresses::helpManager, &game.helpManager);
    put(addresses::helpEnabled, &game.helpEnabled);
    put(addresses::blurRequests, &game.blurRequests);
    put(addresses::blurSize, game.blurSize);
}

} // namespace

void putRest(const OffsetId *needs) {
    for (; needs->index != 0; needs++) {
        if (!needs->isKnown()) {
            put(*needs, +[](NativeContext * /*context*/) {});
        }
    }
}

void startWithoutHud(const char *settings) {
    delete game.hud;
    game = {};
    game.player = &game;
    game.helpManager = &game;
    fake::reset();
    shared = {};
    shared.magic = SharedBlock::expectedMagic;

    Host &host = game.host;
    putOffsets();
    host.clock = readClock;
    host.gameVersion = "01.003.001";
    host.gameTitle = "PPSA01547";
    static std::string file; /* it stays in memory, as the loader puts it next to the core */
    file = settings ? settings : "";
    host.settings = settings ? file.c_str() : nullptr;
    host.settingsLength = file.size();
    host.shared = &shared;
    installFakeGfx(host);

    startCore(&host);
    while (!isInPlay()) {
        updatePlay();
    }
}

void start(const char *settings) {
    startWithoutHud(settings);
    game.hud = new FakeMovie(FakeMovie::hudPath, 10);
    game.isHudVisible = true;
    game.hud->render(FakeMovie::readyRenders);
}

uint32_t frame(uint32_t buttons) {
    const uint32_t saves = shared.settingsSequence;
    const PadAnswer answer = ol_core_pad(buttons, 0, 0, game.rightStick.x, game.rightStick.y);
    game.seenStick = {
        .x = static_cast<int8_t>(answer.rightX - 128),
        .y = static_cast<int8_t>(answer.rightY - 128),
    };
    game.frameIndex++;
    shared.cpuTemperature = game.cpuTemperature;
    shared.chipTemperature = game.chipTemperature;
    shared.fanSpeed = game.fanSpeed;
    fake::drawList().count = 0;
    ol_core_tick();
    if (game.isHudVisible) {
        game.hud->render(1);
    }
    if (shared.settingsSequence != saves) {
        game.saved.assign(shared.settings, shared.settingsLength);
        game.saves++;
    }
    return answer.hidden;
}

uint32_t frame(uint32_t buttons, const Stick &rightStick) {
    const Stick before = game.rightStick;
    game.rightStick = rightStick;
    const uint32_t hidden = frame(buttons);
    game.rightStick = before;
    return hidden;
}

void frames(int32_t count) {
    for (int32_t i = 0; i < count; i++) {
        frame();
    }
}

void press(uint32_t buttons) {
    frame(buttons);
    frame();
}

void openMenu() {
    frame();
    press(openCombo);
}

bool select(const char *label) {
    constexpr int32_t mostRowsOnAPage = 500;
    for (int32_t i = 0; i < mostRowsOnAPage; i++) {
        if (isSelected(label)) {
            return true;
        }
        press(buttons::padDown);
    }
    return false;
}

bool choose(const char *label) {
    if (!select(label)) {
        return false;
    }
    press(buttons::cross);
    return true;
}

bool shows(const char *text) {
    return fakeGfx.text.find(text) != std::string::npos;
}

} // namespace ol::test
