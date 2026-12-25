#include "common/entity_name.hpp"

#include "common/catalog_name.hpp"
#include "common/people.hpp"
#include "spooner/objects.hpp"

using namespace ol;

const char *listedName(const Entity &entity) {
    const uint64_t model = entity.model();
    switch (entity.kind()) {
    case EntityKind::Vehicle: {
        const VehicleInfo *const info = infoOf(static_cast<VehicleModel>(model));
        return info ? nameOf(*info) : nullptr;
    }
    case EntityKind::Person: {
        const char *const guideName = guideNameOf({.id = model});
        return guideName ? guideName : nameIn(peopleGroups, model);
    }
    default:
        return nameIn(objectGroups, model);
    }
}

const char *kindOf(const Entity &entity) {
    switch (entity.kind()) {
    case EntityKind::Vehicle:
        return "Vehicle";
    case EntityKind::Person:
        return entity.asPerson().isAnimal() ? "Animal" : "Person";
    default:
        return "Object";
    }
}

void writeEntityName(TextWriter &out, const Entity &entity) {
    if (const char *const name = listedName(entity)) {
        out.append(name);
    } else if (entity.kind() != EntityKind::Object || !writeModelName(out, entity.object())) {
        out.append(kindOf(entity));
    }
}
