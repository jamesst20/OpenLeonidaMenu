#include "teleport/unlock.hpp"

#include "common/second_press.hpp"
#include "teleport/finds.hpp"
#include "teleport/place_list.hpp"

using namespace ol;

namespace {

/* --- The lists that the game keeps a record of ------------------------------------------------- */

constexpr int32_t mostLists = 128;
const CatalogGroup *lists[mostLists];
const char *listNames[mostLists + 1] = {"-", nullptr};
int32_t listCount;
int32_t chosenList;
bool showsEach;

FindCount countIn(const CatalogGroup &group) {
    FindCount count;
    for (const CatalogEntry &entry : group.entries) {
        if (hasFind(entry)) {
            count.all++;
            count.found += isFound(entry) ? 1 : 0;
        }
    }
    return count;
}

void readLists() {
    if (listCount != 0) {
        return;
    }
    for (const PlaceSection &section : placeSections) {
        for (const CatalogGroup &group : section.groups) {
            bool isKept = false;
            for (const CatalogEntry &entry : group.entries) {
                isKept = isKept || hasFind(entry);
            }
            if (isKept && listCount < mostLists) {
                lists[listCount] = &group;
                listNames[listCount++] = group.name;
            }
        }
    }
    listNames[listCount == 0 ? 1 : listCount] = nullptr;
}

/* --- Unlocking --------------------------------------------------------------------------------- */

class Unlocker {
  public:
    [[nodiscard]] bool isOn() const { return static_cast<bool>(task_); }

    /* From one list up to another, at most so many finds. */
    void start(int32_t first, int32_t end, int32_t most) {
        list_ = first;
        end_ = end;
        most_ = most;
        entry_ = done_ = skipped_ = 0;
        task_ = Scheduler::every({.seconds = showsEach ? 1.5F : 0.25F}, [] { unlocker.step(); });
        step();
    }

    void stop(const char *why) {
        static char text[128];
        task_.cancel();
        TextWriter out(text);
        out.append(why, " Unlocked: ", done_, ".");
        if (skipped_ > 0) {
            out.append(" Left out, because the game hides them now: ", skipped_, ".");
        }
        showHelp(out.text());
    }

    static Unlocker &one() { return unlocker; }

  private:
    void step() {
        while (list_ < end_) {
            const List<const CatalogEntry> entries = lists[list_]->entries;
            while (entry_ < entries.size()) {
                const CatalogEntry &entry = entries[entry_++];
                const Unlock result = unlockFind(entry, showsEach);
                if (result == Unlock::Done) {
                    if (++done_ >= most_) {
                        stop("Done.");
                    }
                    return;
                }
                if (result == Unlock::Failed) {
                    stop("The game did not accept one, so this stops here.");
                    return;
                }
                skipped_ += result == Unlock::Hidden ? 1 : 0;
            }
            list_++;
            entry_ = 0;
        }
        stop("Nothing is left here.");
    }

    static Unlocker unlocker;
    Task task_;
    int32_t list_ = 0;
    int32_t end_ = 0;
    int32_t entry_ = 0;
    int32_t most_ = 0;
    int32_t done_ = 0;
    int32_t skipped_ = 0;
};

constinit Unlocker Unlocker::unlocker;

/* False when there is nothing to work with. A press while it runs only stops it. */
bool isReady() {
    if (Unlocker::one().isOn()) {
        Unlocker::one().stop("Stopped.");
        return false;
    }
    if (listCount == 0 || countFinds().all == 0) {
        showHelp("The game has no list of finds now. Try again when your save is loaded.");
        return false;
    }
    return true;
}

constexpr int32_t noLimit = 1'000'000;

void unlockNext() {
    if (isReady()) {
        Unlocker::one().start(chosenList, chosenList + 1, 1);
    }
}

void unlockList() {
    static SecondPress second;
    if (Unlocker::one().isOn() || second.confirms("This cannot be undone. Press again to unlock the whole list.")) {
        if (isReady()) {
            Unlocker::one().start(chosenList, chosenList + 1, noLimit);
        }
    }
}

void unlockAll() {
    static SecondPress second;
    if (Unlocker::one().isOn() || second.confirms("This cannot be undone. Press again to unlock every list.")) {
        if (isReady()) {
            Unlocker::one().start(0, listCount, noLimit);
        }
    }
}

void writeCount(TextWriter &out) {
    if (listCount == 0) {
        out.append("-");
        return;
    }
    const FindCount count = countIn(*lists[chosenList]);
    out.append(count.found, " of ", count.all);
}

constexpr Setting settings[] = {{"unlock_shows_each", showsEach, true}};

constexpr Item items[] = {
    Section("Test: save your game in another slot first"),
    Choice("List", chosenList, listNames),
    Info("Found", writeCount).needs(needs<menu::addresses::discoverables>),
    Action("Unlock the next one", unlockNext)
        .icon(icons::lock)
        .about("Start with this. The game should show its own message.")
        .needs(needs<unlockNeeds>),
    Action("Unlock this whole list", unlockList)
        .about("One after the other. Press again to stop. May give trophies.")
        .needs(needs<unlockNeeds>),
    Action("Unlock every list", unlockAll)
        .about("All lists above, one after the other. Press again to stop. May give trophies.")
        .needs(needs<unlockNeeds>),
    Toggle("Show the game's message for each", showsEach).about("Off is six times as fast."),
};

} // namespace

const Feature unlockFeature = {
    .settings = settings,
    .init =
        [] {
            listCount = 0;
            chosenList = 0;
        },
};

const Page unlockPage = {
    .title = "Unlock what can be found",
    .items = items,
    .opened = [](const Page & /*page*/) { readLists(); },
    .hasFixedRows = true,
};
