#include "weapons/recoil.hpp"

#include "common/camera_shake.hpp"

using namespace ol;

bool noRecoil;
bool noSway;

namespace {

constexpr uint32_t repeatFrames = 30;

constexpr uint32_t recoilShakes[] = {
    textKeyOf("PISTOL_RECOIL_SHAKE"),
    textKeyOf("REVOLVER_RECOIL_SHAKE"),
    textKeyOf("SMG_RECOIL_SHAKE"),
    textKeyOf("RIFLE_RECOIL_SHAKE"),
    textKeyOf("RIFLE_HEAVY_RECOIL_SHAKE"),
    textKeyOf("SHOTGUN_RECOIL_SHAKE"),
    textKeyOf("SNIPER_RECOIL_SHAKE"),
    textKeyOf("RPG_RECOIL_SHAKE"),
    textKeyOf("DEFAULT_FIRST_PERSON_RECOIL_SHAKE"),
    textKeyOf("DEFAULT_THIRD_PERSON_RECOIL_SHAKE"),
    textKeyOf("FPS_PISTOL_RECOIL_SHAKE"),
    textKeyOf("FPS_RIFLE_RECOIL_SHAKE"),
    textKeyOf("FPS_SHOTGUN_RECOIL_SHAKE"),
};
constexpr uint32_t swayShakes[] = {textKeyOf("FIRST_PERSON_AIM_SHAKE"), 0xd4c691cb};

/* Some shakes that belong to a switch. */
class MutedShakes {
  public:
    constexpr MutedShakes(const bool &on, List<const uint32_t> names) : on_(on), names_(names) {}

    void update() {
        const bool isRepeat = on_ && frameNumber() % repeatFrames == 0;
        if (on_ != muted_ || isRepeat) {
            muteShakes(names_, on_);
            muted_ = on_;
        }
    }

  private:
    const bool &on_;
    List<const uint32_t> names_;
    bool muted_ = false;
};

MutedShakes muted[] = {{noRecoil, recoilShakes}, {noSway, swayShakes}};

void setKick(bool on) {
    const uintptr_t kick = menu::addresses::recoilOn.get();
    const uint8_t wanted = on ? 1 : 0;
    if (memory::read<uint8_t>(kick) != wanted) {
        memory::write<uint8_t>(kick, wanted);
    }
}

/* How a shot moves the aim. */
void applyKick() {
    constexpr uint32_t restFrames = 60;
    static uint32_t lastShot;
    if (!noRecoil) {
        lastShot = frameNumber();
        setKick(true);
        return;
    }
    if (isPlayerShooting()) {
        lastShot = frameNumber();
    }
    /* The aim would stay where the last shot moved it, so this waits until it is back. */
    if (frameNumber() - lastShot > restFrames) {
        setKick(false);
    }
}

void frame() {
    applyKick();
    for (MutedShakes &each : muted) {
        each.update();
    }
}

constexpr Setting settings[] = {
    {"no_recoil", noRecoil, false},
    {"no_sway", noSway, false},
};

} // namespace

const Feature recoilFeature = {.settings = settings, .frame = frame};
