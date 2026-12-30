#include "about/about.hpp"

#include "ol_build.hpp"

using namespace ol;

namespace {

void writeNewest(TextWriter &out) {
    constexpr int32_t own = versionNumber(version::menu);
    const int32_t found = newestVersion();
    switch (found) {
    case newest::notKnownYet:
        out.append("Looking...");
        return;
    case newest::notReached:
        out.append("GitHub can't be reached");
        return;
    case newest::noAnswer:
        out.append("No answer");
        return;
    case newest::noVersion:
        out.append("No version found");
        return;
    default:
        break;
    }
    appendVersion(out, found);
    if (isNewer(found, own)) {
        out.append(", newer than yours");
    } else if (found == own) {
        out.append(", you have it");
    }
}

constexpr Item items[] = {
    Info(version::menuName, [](TextWriter &out) { out.append(version::menu); }),
    Info("Newest version", writeNewest).shownWhile([] { return newestVersion() != newest::notAsked; }),
    Info("Build ID", [](TextWriter &out) { out.append(version::build); }),
    Info("Base", [](TextWriter &out) { out.append(version::base); }),
    Info("Game", [](TextWriter &out) { out.append(gameVersion()); }),
    Info("License", [](TextWriter &out) { out.append("MIT"); }),
};

} // namespace

void writeMenuVersion(TextWriter &out) {
    out.append("v", version::menu);
}

const Page aboutPage = {
    .title = "About",
    .items = items,
    .note = writeMenuVersion,
};
