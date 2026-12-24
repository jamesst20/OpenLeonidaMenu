#include "misc/crash_camera.hpp"

#include "common/game_table.hpp"

using namespace ol;

namespace {

/* When the game may show something from another side: three cases, each with its own switch for scripts. */
struct SceneCameras {
    struct Case {
        uint32_t name;
        uint8_t unknown[0x8];
        uint8_t flags;
        uint8_t unknown2[0x33];
    };

    uint8_t unknown[0x30];
    Case cases[3];
};

static_assert(offsetof(SceneCameras::Case, flags) == 0xc, "camera data must match the game");
static_assert(sizeof(SceneCameras::Case) == 0x40, "camera data must match the game");

struct CameraSlot {
    uint32_t key = 0;
    uintptr_t data = 0;
};

/* The address of the switches of the slow camera for crashes, or 0. */
uintptr_t crashFlags() {
    constexpr uint32_t sceneCameras = 0xbf3144a0;
    constexpr uint32_t crash = 0x8edaeadb;
    const uintptr_t data = GameTable<CameraSlot>(menu::addresses::cameraData).find(sceneCameras).data;
    if (data == 0 || !memory::isReadable(data, sizeof(SceneCameras))) {
        return 0;
    }
    for (const SceneCameras::Case &each : reinterpret_cast<const SceneCameras *>(data)->cases) {
        if (each.name == crash) {
            return reinterpret_cast<uintptr_t>(&each.flags);
        }
    }
    return 0;
}

/* Returns false while the game has no cameras. */
bool allow(bool on) {
    constexpr uint32_t off = 4;
    const uintptr_t flags = crashFlags();
    if (flags == 0) {
        return false;
    }
    const uint32_t now = memory::read<uint8_t>(flags);
    return memory::write<uint8_t>(flags, on ? now & ~off : now | off);
}

bool isAllowed;

/* Missions use the same switch, so it is left alone while the camera is allowed. */
void frame() {
    constexpr uint32_t checkFrames = 30;
    if (!noCrashCamera && isAllowed) {
        return;
    }
    if (areKnown(crashCameraNeeds) && frameNumber() % checkFrames == 0 && allow(!noCrashCamera)) {
        isAllowed = !noCrashCamera;
    }
}

constexpr Setting settings[] = {{"no_crash_camera", noCrashCamera, false}};

} // namespace

bool noCrashCamera;

const Feature crashCameraFeature = {.settings = settings, .init = [] { isAllowed = false; }, .frame = frame};
