#include "ol/person.hpp"

#include "core/spawn.hpp"
#include "ol/game.hpp"
#include "ol/memory.hpp"

namespace ol {

namespace {

constexpr uint32_t waitFrames = 300;
constexpr uint32_t noModel = 0x3fffff;

struct PersonOptions {
    uint16_t unknown1; /* 1 */
    uint32_t origin;   /* 7 for scripts */
    uint16_t unknown2; /* 6 */
    uint32_t model;    /* its place in the list of models */
    float right[4];
    float forward[4];
    float up[4];
    float position[4];
    uint8_t unknown3[4];
    uint32_t outfit[3];
    uint8_t unknown4[4];
    uint8_t unknown5[4]; /* 1 */
    uint8_t unknown6;
    uint8_t unknown7[3]; /* 1 */
    uint8_t unknown8[0xc];
    uint64_t unknown9; /* 0xdffffffff */
    uint8_t unknown10[0x24];
    uint32_t unknown11; /* 16 */
    uint8_t unknown12[0x64];
    uint32_t unknown13; /* 0x1ffff */
    uint8_t unknown14[0x18];
    uint64_t unknown15; /* 0xffffffff0001ffff */
    uint8_t unknown16[0x2c];
    uint32_t unknown17[4]; /* 0x1ffff, 0, 0x1ffff, -1 */
    uint8_t unknown18[0x294];
};

static_assert(offsetof(PersonOptions, model) == 0xc, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, position) == 0x40, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, outfit) == 0x54, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, unknown5) == 0x64, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, unknown7) == 0x69, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, unknown9) == 0x78, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, unknown11) == 0xa4, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, unknown13) == 0x10c, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, unknown15) == 0x128, "person options must match the game ABI");
static_assert(offsetof(PersonOptions, unknown17) == 0x15c, "person options must match the game ABI");
static_assert(sizeof(PersonOptions) == 0x400, "person options must match the game ABI");

/* The list of models is a hash table. */
struct ModelBucket {
    uint32_t unknown1;
    uint32_t count;
    uintptr_t models;
    uint8_t unknown2[8];
    uintptr_t places;
    uint32_t unknown3;
    uint32_t removedCount;
    uintptr_t removed;
    uint8_t unknown4[0x28];
};

static_assert(offsetof(ModelBucket, places) == 0x18, "the list of models must match the game");
static_assert(sizeof(ModelBucket) == 0x58, "the list of models must match the game");

using CreatePerson = uintptr_t(const PersonOptions *options);
using AddPerson = void(uintptr_t object, uint32_t room, bool, uintptr_t parent, int32_t, int32_t slot, bool, bool,
                       bool);

/* Whether a list of places has this one. */
bool isListed(uintptr_t places, uint32_t count, uint32_t place) {
    for (uint32_t i = 0; places && i < count; i++) {
        if ((memory::read<uint32_t>(places + (i * sizeof place)) & noModel) == place) {
            return true;
        }
    }
    return false;
}

/* The place of a model in the game's list, or 0. */
uint32_t findModel(uint64_t model) {
    const uintptr_t table = addresses::modelTable.get();
    const auto buckets = memory::read<uint32_t>(table);
    if (buckets == 0) {
        return 0;
    }
    const auto bucket = memory::read<ModelBucket>(table + 4 + ((model % buckets) * sizeof(ModelBucket)));
    for (uint32_t i = 0; i < bucket.count; i++) {
        if (memory::read<uint64_t>(bucket.models + (i * sizeof model)) != model) {
            continue;
        }
        const uint32_t place = memory::read<uint32_t>(bucket.places + (i * sizeof place)) & noModel;
        if (place != noModel) {
            return isListed(bucket.removed, bucket.removedCount, place) ? 0 : place;
        }
    }
    return 0;
}

/* Makes one person at a time. */
class PersonSpawner {
  public:
    bool start(const PersonRequest &request, PersonReady ready) {
        if (step_ != Step::Idle) {
            return false;
        }
        request_ = request;
        ready_ = ready;
        step_ = Step::LoadingModel;
        started_ = frameNumber();
        requestModel(request.model);
        return true;
    }

    void update() {
        if (step_ == Step::Idle) {
            return;
        }
        if (frameNumber() - started_ > waitFrames) {
            finish(Person());
        } else if (step_ == Step::LoadingModel && isModelLoaded(request_.model)) {
            outfit_ = Outfit::startLoading(request_.model, 0);
            if (outfit_) {
                step_ = Step::LoadingOutfit;
            } else {
                finish(Person());
            }
        } else if (step_ == Step::LoadingOutfit && outfit_.isLoaded()) {
            finish(create());
        }
    }

    void reset() { step_ = Step::Idle; }

  private:
    enum class Step : uint8_t { Idle, LoadingModel, LoadingOutfit };

    [[nodiscard]] Person create() const;

    void finish(const Person &person) {
        if (step_ == Step::LoadingOutfit) {
            outfit_.release();
        }
        releaseModel(request_.model);
        step_ = Step::Idle;
        rememberMade(person);
        ready_(person);
    }

    Step step_ = Step::Idle;
    uint32_t started_ = 0;
    PersonRequest request_ = {};
    Outfit outfit_;
    PersonReady ready_ = nullptr;
};

Person PersonSpawner::create() const {
    alignas(32) static PersonOptions options;
    auto *const make = addresses::personCreate.function<CreatePerson>();
    auto *const add = addresses::personAdd.function<AddPerson>();
    const uint32_t model = findModel(request_.model);
    if (!make || !add || model == 0) {
        return {};
    }
    const Vec3 &forward = request_.forward;
    const Vec3 &position = request_.position;
    options = {
        .unknown1 = 1,
        .origin = 7,
        .unknown2 = 6,
        .model = model,
        .right = {forward.y, -forward.x},
        .forward = {forward.x, forward.y},
        .up = {0.0F, 0.0F, 1.0F},
        .position = {position.x, position.y, position.z},
        .outfit = {static_cast<uint32_t>(outfit_.id), static_cast<uint32_t>(outfit_.id >> 32U), outfit_.variant},
        .unknown5 = {1},
        .unknown7 = {1},
        .unknown9 = 0xdffffffff,
        .unknown11 = 16,
        .unknown13 = 0x1ffff,
        .unknown15 = 0xffffffff0001ffff,
        .unknown17 = {0x1ffff, 0, 0x1ffff, 0xffffffff},
    };
    const uintptr_t object = make(&options);
    if (!object) {
        return {};
    }
    add(object, memory::read<uint32_t>(addresses::outside.get()), false, 0, 0, -1, false, false, false);
    return Person(Entity::of(object).handle());
}

PersonSpawner spawner;

} // namespace

bool requestPerson(const PersonRequest &request, PersonReady ready) {
    return spawner.start(request, ready);
}

void updatePersonSpawning() {
    spawner.update();
}

void resetPersonSpawning() {
    spawner.reset();
}

} // namespace ol
