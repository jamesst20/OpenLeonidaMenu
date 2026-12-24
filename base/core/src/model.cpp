#include "ol/model.hpp"

namespace ol {

void requestModel(uint64_t model) {
    natives::modelRequest.call(model, 0);
}

bool isModelLoaded(uint64_t model) {
    return natives::modelLoaded.call<bool>(model);
}

void releaseModel(uint64_t model) {
    natives::modelRelease.call(model, 0);
}

} // namespace ol
