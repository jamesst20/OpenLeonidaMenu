#include "check.hpp"

#include "ol_loader/builds.hpp"

/* Two versions of a game, in place of the generated tables. */

namespace ol::loader {

namespace {

constexpr const char *oldTitles[] = {"AAAA00001", nullptr};
constexpr const char *newTitles[] = {"AAAA00001", "BBBB00002", nullptr};

constexpr Build makeNewBuild() {
    Build build = {.version = "01.003.001", .titleIds = newTitles, .imageBase = 0x400000, .value = {}};
    build.value[natives::playerHandle.index] = 0x401000;
    build.value[addresses::playerPed.index] = unknownOffset;
    build.value[values::movieDef.index] = 0x48;
    return build;
}

constexpr Build allBuilds[] = {
    {.version = "01.002.001", .titleIds = oldTitles, .imageBase = 0, .value = {}},
    makeNewBuild(),
};

struct Entries {
    OffsetEntry list[offsetCount];
};

constexpr Entries makeEntries() {
    Entries entries = {};
    entries.list[natives::playerHandle.index] = {.name = "playerHandle", .kind = OffsetKind::Native, .uid = 0x1234};
    entries.list[values::movieDef.index] = {.name = "movieDef", .kind = OffsetKind::Value};
    return entries;
}

constexpr Entries allEntries = makeEntries();

} // namespace

const List<const OffsetEntry> offsetEntries = allEntries.list;
const List<const Build> builds = allBuilds;

} // namespace ol::loader

using namespace ol;
using namespace ol::loader;

TEST(picksTheBuildByTitleAndVersion) {
    CHECK(findBuild("AAAA00001", "01.002.001") == &builds[0]);
    CHECK(findBuild("BBBB00002", "01.003.001") == &builds[1]);
    CHECK(findBuild("BBBB00002", "01.002.001") == nullptr);
    CHECK(findBuild("AAAA00001", "01.004.000") == nullptr);
}

TEST(movesAddressesButNotValues) {
    constexpr uint64_t base = 0x10400000;
    const Build &build = builds[1];
    CHECK_EQUAL(build.entry(natives::playerHandle.index, base), 0x10401000);
    CHECK_EQUAL(build.entry(values::movieDef.index, base), 0x48);
    CHECK(build.entry(addresses::playerPed.index, base) == unknownOffset);
}

TEST(findsTheVersionInParamJson) {
    CHECK(jsonString("{\n  \"contentId\": \"x\",\n  \"contentVersion\" : \"01.003.001\",\n}", "contentVersion") ==
          "01.003.001");
    CHECK(!jsonString("{\"contentVersion\": \"01.003.001\"}", "masterVersion"));
    CHECK(!jsonString("{\"contentVersion\": 5}", "contentVersion"));
    CHECK(!jsonString("{\"contentVersion\": \"01.0", "contentVersion"));
    CHECK(!jsonString("{\"contentVersion\"", "contentVersion"));
}
