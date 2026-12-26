#include "common/common.hpp"

void turnOff(const ol::Feature &feature) {
    for (const ol::Setting &setting : feature.settings) {
        if (bool *const on = setting.toggle(); on && !setting.isOnAtFirst()) {
            *on = false;
        }
    }
}
