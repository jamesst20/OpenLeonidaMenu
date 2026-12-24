#include "weapon/weapon.hpp"

#include "common/people.hpp"
#include "common/spawned.hpp"
#include "vehicle/vehicle.hpp"

using namespace ol;

namespace {

/* The names begin with "Off" and "Person". */
constexpr uint64_t animals[] = {
    0xed4418e4994e2a59, 0x9f0f8bc9aa7474b5, 0x63cd79fa8e9a2350, 0xd824844d21a18524,
    0xf54fe917bd4c3602, 0xba88840521297b20, 0x46d06c3afd2299e8,
};
constexpr int32_t anyPerson = 1;

/* One push is not enough: it takes some frames until a new person falls. */
class Thrown {
  public:
    void start(const Person &person) {
        people_.add(person);
        flying_ = person;
        framesLeft_ = 8;
    }

    void setVelocity(const Vec3 &velocity) { velocity_ = velocity; }

    void update() {
        if (framesLeft_ > 0 && flying_) {
            flying_.setVelocity(velocity_);
            framesLeft_--;
        }
    }

  private:
    Spawned<Person, 10> people_;
    Vec3 velocity_;
    Person flying_; /* the last one */
    int32_t framesLeft_ = 0;
};

Thrown thrown;

/* A small vehicle on wheels. */
VehicleModel randomCar() {
    constexpr auto carKinds = static_cast<int32_t>(VehicleKind::Motorcycle);
    const List<const VehicleInfo> cars = vehiclesOf(static_cast<VehicleKind>(randomBelow(carKinds)));
    return cars[randomBelow(cars.size())].model;
}

uint64_t nextPerson() {
    return shootPeople == anyPerson ? randomModel(peopleGroups[randomBelow(peopleGroup::firstAnimals)])
                                    : animals[shootPeople - anyPerson - 1];
}

void frame() {
    constexpr Vec3 eyes = {.z = 0.7F}; /* above the middle of the player */
    constexpr float speed = 40.0F;
    constexpr float vehicleDistance = 8.0F; /* metres */
    constexpr float personDistance = 3.0F;
    thrown.update();
    if ((!shootVehicles && shootPeople == 0) || !isPlayerShooting()) {
        return;
    }
    const Vec3 forward = cameraForward();
    const Vec3 from = Player::current().position() + eyes;
    const Vec3 velocity = forward * speed;
    if (shootVehicles) {
        shootVehicle(randomCar(), from + (forward * vehicleDistance), velocity);
    }
    if (shootPeople != 0) {
        const PersonRequest request = {
            .model = nextPerson(),
            .position = from + (forward * personDistance),
            .forward = forward,
        };
        const bool isAccepted = requestPerson(request, [](const Person &person) {
            if (person) {
                thrown.start(person);
            }
        });
        if (isAccepted) {
            thrown.setVelocity(velocity);
        }
    }
}

const Setting settings[] = {
    {"shoot_vehicles", shootVehicles, false},
    {"shoot_people", shootPeople, shootPeopleNames, 0},
};

} // namespace

const char *const shootPeopleNames[] = {
    "Off", "Person", "Dog", "Cat", "Wild boar", "Alligator", "Flamingo", "Pelican", "Deer", nullptr,
};
static_assert(count(shootPeopleNames) == count(animals) + 3, "one name for each animal");

bool shootVehicles;
int32_t shootPeople;

const Feature shootFeature = {.settings = settings, .frame = frame};
