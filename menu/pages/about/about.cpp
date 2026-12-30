#include "about/about.hpp"

#include "ol_build.hpp"

using namespace ol;

namespace {

void writeNewest(TextWriter &out) {
    constexpr int32_t own = versionNumber(version::menu);
    const int32_t found = newestVersion();
    switch (found) {
    case newest::notKnownYet:
        out.write("Looking...");
        return;
    case newest::notReached:
        out.write("GitHub can't be reached");
        return;
    case newest::noAnswer:
        out.write("No answer");
        return;
    case newest::noVersion:
        out.write("No version found");
        return;
    default:
        break;
    }
    char number[16];
    TextWriter newest(number);
    appendVersion(newest, found);
    if (isNewer(found, own)) {
        out.write("{1}, newer than yours", newest.text());
    } else if (found == own) {
        out.write("{1}, you have it", newest.text());
    } else {
        out.append(newest.text());
    }
}

constexpr Item items[] = {
    Info(Name{version::menuName}, [](TextWriter &out) { out.append(version::menu); }),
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
