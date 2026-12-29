#include "settings/settings.hpp"

using namespace ol;

namespace {

constexpr const char *firstQuickAccess[] = {
    "player/god_mode",
    "player/full_heal",
    "teleport/teleport_to_waypoint",
};

} // namespace

const Feature firstShortcutsFeature = {.init = [] { startQuickAccessWith(firstQuickAccess); }};
