#include "bodyguard/convoy_models.hpp"

#include "bodyguard/bodyguard.hpp"
#include "common/game_lists.hpp"
#include "common/saved_model.hpp"
#include "vehicle/garage.hpp"

using namespace ol;

namespace {

enum class Source : int32_t { LikeMine, Mixed, Saved, Chosen };
constexpr const char *sourceNames[] = {"Same as mine", "All different", "My saved vehicles", "One model", nullptr};

int32_t source;
uint32_t savedModel[2];
LastUsed lastModels;

Source chosenSource() {
    return static_cast<Source>(source);
}

VehicleModel chosenModel() {
    return static_cast<VehicleModel>(modelAt(savedModel, 0));
}

/* Neither boats, aircraft, trains and trailers, nor bicycles, which are too slow. */
bool isForRoads(VehicleKind kind) {
    return kind <= VehicleKind::Military && kind != VehicleKind::Bicycle;
}

bool isForRoads(VehicleModel model) {
    const VehicleInfo *const info = infoOf(model);
    return info && isForRoads(info->kind);
}

VehicleModel modelLike(const Vehicle &ofPlayer) {
    const auto same = static_cast<VehicleModel>(ofPlayer.model());
    return isForRoads(same) ? same : VehicleModel::Granger;
}

/* Any car, but no motorcycle or truck, which could not keep up or carry everybody. */
VehicleModel randomCar(bool (*isUsed)(VehicleModel model)) {
    constexpr int32_t mostTries = 20;
    const List<const VehicleInfo> all = allVehicles(); /* sorted by kind, the cars first */
    int32_t cars = 0;
    while (cars < all.size() && all[cars].kind <= VehicleKind::Van) {
        cars++;
    }
    VehicleModel model = VehicleModel::Granger;
    for (int32_t i = 0; i < mostTries; i++) {
        model = all[randomBelow(cars)].model;
        if (!isUsed(model)) {
            break;
        }
    }
    return model;
}

/* --- The page -------------------------------------------------------------------------------- */

void use(Source next) {
    source = static_cast<int32_t>(next);
    showHelp([](TextWriter &out) {
        out.write("They drive: ");
        convoyModels::write(out);
    });
    renewConvoy();
}

void chooseModel(const CatalogEntry &entry) {
    lastModels.add(entry);
    putModel(savedModel, 0, entry.id);
    use(Source::Chosen);
}

constexpr Item sourceItems[] = {
    Action("Same as mine", [] { use(Source::LikeMine); })
        .about("The model that you drive, or a Granger when yours is not for roads"),
    Action("All different", [] { use(Source::Mixed); }).foundBy("mixed random").about("Each one is another car"),
    Action("My saved vehicles", [] { use(Source::Saved); })
        .foundBy("garage")
        .about("Those that you saved, one after the other, with their parts and paint"),
};

void openGroups(const Page & /*page*/) {
    static CatalogGroup groups[vehicleKinds];
    static Catalog models;
    const List<const CatalogGroup> all = vehicleGroups();
    int32_t used = 0;
    for (int32_t i = 0; i < all.size(); i++) {
        if (isForRoads(static_cast<VehicleKind>(i))) {
            groups[used++] = all[i];
        }
    }
    models = {
        .groups = {groups, used},
        .choose = chooseModel,
        .needs = needs<vehicleNeeds>,
        .extra = sourceItems,
        .areNames = true,
        .lastUsed = &lastModels,
    };
    models.open(convoyModels::page);
}

const Setting settings[] = {
    {"convoy_vehicles", source, sourceNames, 0},
    {"convoy_model", savedModel},
    {"last_convoy_models", lastModels.numbers()},
};

void init() {
    if (chosenSource() == Source::Chosen && !isForRoads(chosenModel())) {
        source = static_cast<int32_t>(Source::LikeMine);
    }
}

} // namespace

namespace convoyModels {

Pick pick(const Vehicle &ofPlayer, int32_t number, bool (*isUsed)(VehicleModel model)) {
    switch (chosenSource()) {
    case Source::LikeMine:
        break;
    case Source::Mixed:
        return {.model = randomCar(isUsed), .parts = {}, .plateText = {}};
    case Source::Saved:
        if (const GarageVehicle saved = garageVehicle(number); isForRoads(saved.model)) {
            return {.model = saved.model, .parts = saved.parts, .plateText = saved.plateText};
        }
        break;
    case Source::Chosen:
        return {.model = chosenModel(), .parts = {}, .plateText = {}};
    }
    return {.model = modelLike(ofPlayer), .parts = {}, .plateText = {}};
}

bool areSeveral() {
    return chosenSource() == Source::Mixed || chosenSource() == Source::Saved;
}

bool areSaved() {
    return chosenSource() == Source::Saved;
}

Page page = {.title = "What they drive", .opened = openGroups, .keepsRows = true};

void write(TextWriter &out) {
    const VehicleInfo *const info = chosenSource() == Source::Chosen ? infoOf(chosenModel()) : nullptr;
    out.append(info ? RowText(Name{nameOf(*info)}) : RowText(sourceNames[source]));
}

const Feature feature = {.settings = settings, .init = init};

} // namespace convoyModels
