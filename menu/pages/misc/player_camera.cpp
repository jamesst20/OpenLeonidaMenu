#include "common/lowest_is.hpp"
#include "misc/crash_camera.hpp"
#include "misc/idle_camera.hpp"
#include "misc/misc.hpp"

using namespace ol;

namespace {

constexpr int32_t normalFieldOfView = 100;

int32_t fieldOfView; /* percent of the game's own */
int32_t drivingView;
bool firstPersonOnFoot;
bool firstPersonInVehicles;

/* --- Field of view and driving camera -------------------------------------------------------- */

/* The part of the game's camera that says what it shows. */
struct GameView {
    Vec3 right;
    Vec3 forward;
    Vec3 up;
    Vec3 position;
    uint8_t unknown[0x10] = {};
    float fieldOfView = 0.0F; /* degrees */
};

static_assert(offsetof(GameView, fieldOfView) == 0x50, "it must match the game");

/* How far the camera moves from its normal place, in metres. */
struct Shift {
    float forward;
    float up;
};

constexpr const char *drivingViewNames[] = {"Normal", "Close", "Far", "Very far", "High", nullptr};
constexpr Shift drivingShifts[] = {
    {.forward = 0.0F, .up = 0.0F},  {.forward = 1.5F, .up = -0.2F}, {.forward = -3.0F, .up = 0.5F},
    {.forward = -7.0F, .up = 1.2F}, {.forward = -2.0F, .up = 1.8F},
};
static_assert(count(drivingViewNames) == count(drivingShifts) + 1, "one name for each view");

/* Changes what the camera shows, right after the game has worked it out. The camera is an object of the game, and gets
 * a copy of its table of functions with one of ours in it. */
class CameraHook {
  public:
    /* The view is the index of a driving view. */
    static void update(int32_t percent, int32_t view) {
        __atomic_store_n(&percent_, percent, __ATOMIC_RELEASE);
        __atomic_store_n(&view_, view, __ATOMIC_RELEASE);
        const uintptr_t camera = memory::readPointer(menu::addresses::gameCamera.get());
        const uintptr_t normal = menu::addresses::gameCameraClass.get();
        if (camera == 0 || normal == 0) {
            return;
        }
        const auto now = memory::read<uintptr_t>(camera);
        const bool isWanted = percent != normalFieldOfView || view != 0;
        if (now != normal && !isCopy(now)) {
            return;
        }
        if (isWanted && now != own() && copy(normal)) {
            memory::write<uintptr_t>(camera, own());
        } else if (!isWanted && now != normal) {
            memory::write<uintptr_t>(camera, normal);
        }
    }

  private:
    using Finish = void(void *camera);

    static constexpr int32_t finishSlot = 14; /* the last step of each frame */

    struct Table {
        uint64_t mark;
        uint64_t header[2];
        uintptr_t functions[24];
    };

    static constexpr uint64_t mark = 0x6d61632d6c6f; /* anything that the game has not there */

    static uintptr_t own() { return reinterpret_cast<uintptr_t>(table_.functions); }

    /* Also true for one from when the menu was loaded before. */
    static bool isCopy(uintptr_t functions) {
        return memory::read<uint64_t>(functions - offsetof(Table, functions)) == mark;
    }

    static bool copy(uintptr_t normal) {
        constexpr size_t headerSize = sizeof table_.header;
        if (!memory::readBytes(normal - headerSize, table_.header, headerSize + sizeof table_.functions)) {
            return false;
        }
        table_.mark = mark;
        normalFinish_ = reinterpret_cast<Finish *>(table_.functions[finishSlot]);
        table_.functions[finishSlot] = reinterpret_cast<uintptr_t>(finish);
        return true;
    }

    /* Runs in the game's camera update, possibly on another thread. */
    static void finish(void *camera) {
        normalFinish_(camera);
        auto &view = *reinterpret_cast<GameView *>(static_cast<uint8_t *>(camera) + menu::values::gameCameraView.get());
        widen(view);
        move(view);
    }

    static void widen(GameView &view) {
        constexpr float narrowest = 1.0F;
        constexpr float widest = 130.0F;
        const auto percent = static_cast<float>(__atomic_load_n(&percent_, __ATOMIC_ACQUIRE));
        const float change = ((percent / 100.0F) - 1.0F) * shareWithoutScope(view.fieldOfView);
        view.fieldOfView = clamp(view.fieldOfView * (1.0F + change), narrowest, widest);
    }

    /* 0 while the player looks through a scope, which the game only shows in a narrow view, and 1 for all other views.
     * In between while the gun goes up. */
    static float shareWithoutScope(float degrees) {
        constexpr float scope = 20.0F;
        constexpr float aimedRifle = 35.0F;
        return clamp((degrees - scope) / (aimedRifle - scope), 0.0F, 1.0F);
    }

    static void move(GameView &view) {
        constexpr float smoothness = 0.1F; /* of the way in each frame */
        const int32_t index = __atomic_load_n(&view_, __ATOMIC_ACQUIRE);
        if (index == 0) {
            shift_ = {};
            return;
        }
        const Shift &wanted = drivingShifts[index];
        shift_.forward += (wanted.forward - shift_.forward) * smoothness;
        shift_.up += (wanted.up - shift_.up) * smoothness;
        view.position += (view.forward * shift_.forward) + Vec3{.z = shift_.up};
    }

    static inline Table table_;
    static inline Finish *normalFinish_;
    static inline int32_t percent_ = normalFieldOfView;
    static inline int32_t view_;
    static inline Shift shift_;
};

/* --- First person ---------------------------------------------------------------------------- */

bool isFirstPerson() {
    return menu::natives::firstPersonOn.call<bool>();
}

/* Goes to first person and back like the button does. The game leaves it at times, such as in another vehicle. */
void keepFirstPerson(bool wanted) {
    constexpr uint32_t applyFrames = 10;
    static bool isOurs;
    if (frameNumber() % applyFrames != 0 || !menu::natives::gameCameraShown.call<bool>()) {
        return;
    }
    const bool isOn = isFirstPerson();
    if (wanted != isOn && (wanted || isOurs)) {
        menu::natives::firstPersonSet.call(wanted);
    }
    isOurs = wanted || (isOurs && isOn);
}

void frame() {
    const Player player = Player::current();
    const bool isDriving = player && player.vehicle();
    CameraHook::update(fieldOfView, isDriving && !isFirstPerson() ? drivingView : 0);
    if (player) {
        keepFirstPerson(isDriving ? firstPersonInVehicles : firstPersonOnFoot);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr IntRange fieldRange = {.min = 60, .max = 200, .step = 5, .initial = normalFieldOfView};

constexpr Setting settings[] = {
    {"field_of_view", fieldOfView, fieldRange},
    {"driving_view", drivingView, drivingViewNames, 0},
    {"first_person_on_foot", firstPersonOnFoot, false},
    {"first_person_in_vehicles", firstPersonInVehicles, false},
};

constexpr auto hookNeeds =
    listOf<menu::addresses::gameCamera, menu::addresses::gameCameraClass, menu::values::gameCameraView>;
constexpr const OffsetId *firstPersonNeeds =
    needs<menu::natives::firstPersonOn, menu::natives::firstPersonSet, menu::natives::gameCameraShown>;

constexpr Item myViewItems[] = {
    Number("Field of view", fieldOfView, fieldRange, "%")
        .shows(percentOfNormal)
        .needs(needs<hookNeeds>)
        .about("More shows you more of what is around you; 100% is normal"),
    Action("Reset field of view", [] { fieldOfView = normalFieldOfView; }).about("Back to 100%"),
    Choice("Driving camera", drivingView, drivingViewNames)
        .needs(needs<hookNeeds, menu::natives::firstPersonOn, natives::pedVehicle>)
        .about("Where the camera is while you drive"),
    Toggle("First person on foot", firstPersonOnFoot)
        .needs(firstPersonNeeds)
        .about("The game may leave it, but this brings it back"),
    Toggle("First person in vehicles", firstPersonInVehicles)
        .needs(firstPersonNeeds)
        .about("The game may leave it, but this brings it back"),
    Toggle("No slow motion camera in crashes", noCrashCamera)
        .needs(crashCameraNeeds)
        .about("The camera stays behind your vehicle in a hard crash"),
    Toggle("No idle camera", noIdleCamera)
        .needs(idleCameraNeeds)
        .about("The camera stays behind you when you do nothing for a while"),
};

} // namespace

const Feature playerCameraFeature = {.settings = settings, .frame = frame};

const Rows myViewRows = myViewItems;
