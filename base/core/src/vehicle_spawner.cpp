#include "core/objects.hpp"
#include "core/spawn.hpp"
#include "ol/angle.hpp"
#include "ol/game.hpp"
#include "ol/nearby.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr uint32_t waitFrames = 300;
constexpr float shapeDistance = 3.0F;
constexpr uint32_t mostSlots = mostVehicles;

struct VehicleOptions {
    uint64_t model;
    uint8_t unknown1[0x14];
    int32_t unknown2; /* -1 */
    float position[3];
    uint32_t unknown3;
    float heading;
    uint8_t unknown4[6];
    uint8_t unknown5; /* 1 */
    uint8_t unknown6[10];
    uint8_t unknown7;    /* 1 */
    bool isWholeVariant; /* the model is a variant then, for this one and the next */
    bool isVariant;
    uint8_t unknown8[12];
    float shapeDistance;
    uint8_t unknown9[4];
    int32_t detailCount;
    const uint32_t *details;
    uint8_t unknown10[0x48];
};

static_assert(offsetof(VehicleOptions, position) == 0x20, "vehicle options must match the game ABI");
static_assert(offsetof(VehicleOptions, unknown5) == 0x3a, "vehicle options must match the game ABI");
static_assert(offsetof(VehicleOptions, unknown7) == 0x45, "vehicle options must match the game ABI");
static_assert(offsetof(VehicleOptions, isWholeVariant) == 0x46, "vehicle options must match the game ABI");
static_assert(offsetof(VehicleOptions, shapeDistance) == 0x54, "vehicle options must match the game ABI");
static_assert(offsetof(VehicleOptions, detailCount) == 0x5c, "vehicle options must match the game ABI");
static_assert(sizeof(VehicleOptions) == 0xb0, "vehicle options must match the game ABI");

/* What the game answers. */
enum class Answer : int32_t { None = 0, Busy = 1, Queued = 5 };

using CreateVehicle = int32_t(const VehicleOptions *options, const void *extras, Answer *answer);

/* Makes one vehicle at a time. The game does not say which one it made, so this looks for a new one of the model. */
class VehicleSpawner {
  public:
    bool start(const VehicleRequest &request, VehicleReady ready) {
        if (step_ != Step::Idle) {
            return false;
        }
        request_ = request;
        ready_ = ready;
        requestModel(model());
        goTo(Step::LoadingModel);
        return true;
    }

    void update() {
        if (step_ == Step::Idle) {
            return;
        }
        if (frameNumber() - started_ > waitFrames) {
            fail(step_ == Step::LoadingModel ? VehicleResult::NotLoaded : VehicleResult::Refused);
        } else if (step_ == Step::LoadingModel && isModelLoaded(model())) {
            goTo(Step::Creating);
        } else if (step_ == Step::Creating) {
            create();
        } else if (step_ == Step::WaitingForVehicle) {
            if (const Vehicle vehicle = findNew(); vehicle.handle()) {
                settle(vehicle);
                finish(vehicle, VehicleResult::Made);
            }
        }
    }

    void reset() { step_ = Step::Idle; }

  private:
    enum class Step : uint8_t { Idle, LoadingModel, Creating, WaitingForVehicle };

    [[nodiscard]] uint64_t model() const { return static_cast<uint64_t>(request_.model); }

    void goTo(Step step) {
        step_ = step;
        started_ = frameNumber();
    }

    void finish(const Vehicle &vehicle, VehicleResult result) {
        releaseModel(model());
        step_ = Step::Idle;
        rememberMade(vehicle);
        ready_(vehicle, result);
    }

    void fail(VehicleResult result) { finish({}, result); }

    void create();

    void settle(const Vehicle &vehicle) const {
        natives::entityKeep.call(vehicle, true, 0);
        if (!request_.inTheAir) {
            vehicle.putOnGround();
        }
    }

    void rememberAll() {
        const EntityList vehicles(EntityKind::Vehicle);
        for (uint32_t slot = 0; slot < mostSlots; slot++) {
            before_[slot] = slot < vehicles.size() ? numberOf(vehicles.at(slot)) : 0;
        }
    }

    [[nodiscard]] Vehicle findNew() const {
        const EntityList vehicles(EntityKind::Vehicle);
        for (uint32_t slot = 0; slot < vehicles.size() && slot < mostSlots; slot++) {
            const uintptr_t object = vehicles.at(slot);
            if (object && numberOf(object) != before_[slot] && modelOf(object) == model()) {
                return Vehicle(Entity::of(object).handle());
            }
        }
        return {};
    }

    Step step_ = Step::Idle;
    uint32_t started_ = 0;
    VehicleRequest request_;
    VehicleReady ready_ = nullptr;
    uint32_t before_[mostSlots] = {}; /* the number of the vehicle in each slot, or 0 */
};

void useLook(VehicleOptions &options, const VehicleVariant &look) {
    if (look.variant == 0) {
        return;
    }
    options.model = look.variant;
    options.isWholeVariant = look.detail == VehicleVariant::whole;
    options.isVariant = !options.isWholeVariant;
    if (options.isVariant && look.detail != 0) {
        options.detailCount = 1;
        options.details = &look.detail;
    }
}

void VehicleSpawner::create() {
    alignas(32) static VehicleOptions options;
    alignas(32) static uint8_t extras[0x60];
    auto *const make = addresses::vehicleCreate.function<CreateVehicle>();
    if (!make) {
        fail(VehicleResult::Refused);
        return;
    }
    __builtin_memset(extras, 0, sizeof extras);
    options = {
        .model = model(),
        .unknown2 = -1,
        .position = {request_.position.x, request_.position.y, request_.position.z},
        .heading = headingOf(request_.forward.x, request_.forward.y),
        .unknown5 = 1,
        .unknown7 = 1,
        .shapeDistance = shapeDistance,
    };
    useLook(options, request_.look);
    rememberAll();
    Answer answer = Answer::None;
    const int32_t number = make(&options, extras, &answer);
    if (answer == Answer::Busy) {
        return; /* again in the next frame */
    }
    if (number != -1 && answer == Answer::Queued) {
        goTo(Step::WaitingForVehicle);
    } else {
        fail(VehicleResult::Refused);
    }
}

VehicleSpawner spawner;

} // namespace

bool requestVehicle(const VehicleRequest &request, VehicleReady ready) {
    return spawner.start(request, ready);
}

void updateVehicleSpawning() {
    spawner.update();
}

void resetVehicleSpawning() {
    spawner.reset();
}

} // namespace ol
