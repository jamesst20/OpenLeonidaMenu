#include "tree/tree.hpp"

#include "self/self.hpp"
#include "vehicle/vehicle.hpp"
#include "wanted/other_clothes.hpp"
#include "wanted/wanted.hpp"

using namespace ol;

namespace {

constexpr Part policeParts[] = {
    wantedRows,       Section("Not seen, not heard"), invisibleRows, flashInvisibleRows, stepNoiseRows,
    otherClothesRows, Section("Stealing vehicles"),   stealRows,     Section("Police"),  policeRows,
};

} // namespace

Page policeTree = {.title = "Police & stealth"};

namespace {

constexpr ArrangedPage pages[] = {
    {policeTree, policeParts},
};

} // namespace

const ArrangedPages policePages = pages;
