#include "spooner/peds.hpp"

#include "common/open_place.hpp"
#include "common/people.hpp"
#include "common/spawned.hpp"

using namespace ol;

namespace {

constexpr int32_t mostRain = 30;

constexpr const char *animalNames[] = {"Dogs", "Cats", "Birds", "Sea life", "Reptiles", "Farm", "Wild", nullptr};
static_assert(count(animalNames) == peopleGroup::animals + 1, "one name for each group of animals");

int32_t animal;
bool isRaining;
int32_t rainAmount;

Spawned<Person, 32> peds;
Spawned<Person, mostRain> rain;

uint64_t randomAnimal() {
    return randomModel(peopleGroups[peopleGroup::firstAnimals + animal]);
}

void appeared(const Person &person) {
    if (person) {
        peds.add(person);
    } else {
        showProblem("They did not load. Try again.");
    }
}

void frame() {
    constexpr uint32_t framesBetween = 20;
    constexpr float nearest = 3.0F; /* metres */
    constexpr float farthest = 14.0F;
    constexpr Vec3 sky = {.z = 15.0F};
    if (!isRaining || frameNumber() % framesBetween != 0) {
        return;
    }
    rain.forgetGone();
    while (rain.size() >= rainAmount) {
        rain.remove(0);
    }
    const Player player = Player::current();
    const PersonRequest request = {
        .model = randomAnimal(),
        .position = randomAround(player.position(), nearest, farthest) + sky,
        .forward = player.forward(),
    };
    requestPerson(request, [](const Person &fallen) {
        if (fallen) {
            rain.add(fallen);
        }
    });
}

void reset() {
    peds.forgetAll();
    rain.forgetAll();
}

constexpr IntRange rainRange = {.min = 4, .max = mostRain, .step = 2, .initial = 16};

LastUsed lastPeds;

constexpr Setting settings[] = {
    {"last_peds", lastPeds.numbers()},
    {"animal_rain_max", rainAmount, rainRange},
};

void openGroups(const Page & /*page*/) {
    static Catalog everybody;
    everybody = {
        .groups = peopleGroups,
        .choose =
            [](const CatalogEntry &entry) {
                lastPeds.add(entry);
                spawnPed(entry.id);
            },
        .needs = needs<personNeeds>,
        .areNames = true,
        .lastUsed = &lastPeds,
        .gameNameOf = guideNameOf,
    };
    everybody.open(pedsPage);
}

constexpr Item animalItems[] = {
    Choice("Animal", animal, animalNames).about("The kind of animal for the rows below"),
    Action("Get a random one", [] { spawnPed(randomAnimal()); })
        .foundBy("spawn")
        .needs(needs<personNeeds>)
        .about("Any animal of this kind, in front of you"),
    Toggle("Rain animals", isRaining).needs(needs<personNeeds>).about("They fall from the sky around you"),
    Number("Most animals", rainAmount, rainRange)
        .partOf(isRaining)
        .about("When there are more, the oldest ones go away"),
};

} // namespace

void spawnPed(uint64_t model) {
    constexpr float distance = 3.0F; /* metres */
    const Player player = Player::current();
    const Vec3 forward = player.forward().horizontal();
    const PersonRequest request = {
        .model = model,
        .position = openPlaceAlong(player, forward * distance),
        .forward = forward * -1.0F,
    };
    if (!requestPerson(request, appeared)) {
        showProblem("Wait for the last one to appear.");
    }
}

List<const Person> spawnedPeds() {
    peds.forgetGone();
    return peds;
}

bool deleteLastPed() {
    return peds.removeLast();
}

bool deleteAllPeds() {
    const bool any = peds.removeAll();
    return rain.removeAll() || any;
}

const Feature pedsFeature = {.settings = settings, .init = reset, .frame = frame};

Page pedsPage = {.title = "Choose who", .opened = openGroups, .keepsRows = true};

const Rows animalRows = animalItems;
