#include "about/about.hpp"

#include "ol_build.hpp"

using namespace ol;

namespace {

/* A version as it is written, such as 1.2.0. */
class VersionText {
  public:
    explicit VersionText(int32_t version) {
        TextWriter out(text_);
        appendVersion(out, version);
    }

    [[nodiscard]] Name name() const { return Name{text_}; }

  private:
    char text_[16];
};

/* Beside the row that leads here. */
void writeNews(TextWriter &out) {
    if (hasNewerVersion()) {
        out.write("{1} is out", VersionText(newestVersion()).name());
    } else {
        writeMenuVersion(out);
    }
}

void writeNewest(TextWriter &out) {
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
    const VersionText number(found);
    if (found == versionNumber(version::menu)) {
        out.write("{1}, you have it", number.name());
    } else {
        out.append(number.name());
    }
}

constexpr Item items[] = {
    Info(Name{version::menuName}, [](TextWriter &out) { out.append(version::menu); }),
    Info("Newest version", writeNewest)
        .shownWhile([] { return newestVersion() != newest::notAsked; })
        .dotWhile(hasUpdate),
    Info("Build ID", [](TextWriter &out) { out.append(version::build); }),
    Info("Base", [](TextWriter &out) { out.append(version::base); }),
    Info("Game", [](TextWriter &out) { out.append(gameVersion()); }),
    Info("License", [](TextWriter &out) { out.append("MIT"); }),
};

} // namespace

void writeMenuVersion(TextWriter &out) {
    out.append("v", version::menu);
}

bool hasUpdate(const Item & /*item*/) {
    return hasNewerVersion();
}

const Page aboutPage = {
    .title = "About",
    .items = items,
    .note = writeNews,
};
