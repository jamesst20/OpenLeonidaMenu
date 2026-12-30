#pragma once

#include "vehicle/plate.hpp"

#include "ol/ol.hpp"

/* What the guards of the convoy drive. */
namespace convoyModels {

struct Pick {
    ol::VehicleModel model = ol::VehicleModel::None;
    ol::List<const ol::VehiclePart> parts; /* until the next one is asked for */
    plate::Text plateText;
};

/* For the vehicle with this number, from 0. `isUsed` says which models the convoy has, for one that is mixed. */
Pick pick(const ol::Vehicle &ofPlayer, int32_t number, bool (*isUsed)(ol::VehicleModel model));

/* Whether the next pick may be another model than this one. */
bool areSeveral();

/* Whether they come from the garage. */
bool areSaved();

extern ol::Page page;
void write(ol::TextWriter &out);
extern const ol::Feature feature;

} // namespace convoyModels
