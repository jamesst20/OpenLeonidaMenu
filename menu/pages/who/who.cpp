#include "who/who.hpp"

#include "bodyguard/bodyguard.hpp"
#include "common/entity_box.hpp"
#include "common/entity_name.hpp"
#include "common/fight.hpp"
#include "self/body_sliders.hpp"
#include "self/self.hpp"

using namespace ol;

namespace {

/* In the order of the row. */
enum class Whom : int32_t { Jason, Lucia, People, Bodyguards };
constexpr const char *whomNames[] = {"Jason", "Lucia", "NPCs", "Bodyguards", nullptr};
constexpr const char *howManyNames[] = {"Nearest", "3 nearest", "5 nearest", "All nearby", "Pick from a list", nullptr};

constexpr float reach = 40.0F;     /* metres */
constexpr float anywhere = 1.0e5F; /* the same, for the other character */

int32_t whomIndex;
int32_t howManyIndex;

const Page *shownPage;
bool (*isWelcome)(const Person &person); /* on this page */

bool isAboutPlayer = true;
LockedChoice choice;

Whom whom() {
    return static_cast<Whom>(whomIndex);
}

HowMany howMany() {
    return static_cast<HowMany>(howManyIndex);
}

bool isCrowd() {
    return whom() == Whom::People || whom() == Whom::Bodyguards;
}

bool isPicking() {
    return isCrowd() && howMany() == HowMany::Picked;
}

/* --- Who is there ---------------------------------------------------------------------------- */

Whom whomOf(int32_t character) {
    constexpr Whom characters[characterCount] = {Whom::Lucia, Whom::Jason};
    return List<const Whom>(characters)[character];
}

/* Whose story it is now, also while they are in another body. A model that neither of the two has changes nothing. */
Whom played() {
    static Whom last = Whom::Jason;
    const int32_t character = characterOf(ownBody().model());
    if (character != noCharacter) {
        last = whomOf(character);
    }
    return last;
}

bool isGuard(const Person &person) {
    static Person wanted;
    static bool isFound;
    wanted = person;
    isFound = false;
    eachGuard([](const Person &guard) { isFound = isFound || guard == wanted; });
    return isFound;
}

/* The nearest first. When there are too many, those who are far away are left out. */
class Candidates {
  public:
    static LockedChoice::Entities find() {
        Candidates &all = list();
        all.found_.clear();
        if (whom() == Whom::Bodyguards) {
            eachGuard([](const Person &guard) { list().add(guard); });
        } else {
            eachNear(EntityKind::Person, isCrowd() ? reach : anywhere, [](const Entity &entity) {
                const Person person = entity.asPerson();
                if (isWanted(person)) {
                    list().add(person);
                }
            });
        }
        LockedChoice::Entities entities;
        for (const Found &each : all.found_) {
            entities.add(each.person);
        }
        return entities;
    }

  private:
    struct Found {
        Person person;
        float distance = 0.0F;
    };

    static Candidates &list() {
        static Candidates list;
        return list;
    }

    /* Clones have the model of a character too, but they are bodyguards or friends. */
    static bool isWanted(const Person &person) {
        if (!person.isOut() || person == ownBody()) {
            return false;
        }
        const int32_t character = characterOf(person.model());
        if (isCrowd()) {
            return character == noCharacter && groupOf(person) != PersonGroup::Player;
        }
        return character != noCharacter && whomOf(character) == whom() && !isGuard(person);
    }

    void add(const Person &person) {
        if (!person.isAlive() || !isWelcome || !isWelcome(person)) {
            return;
        }
        const float distance = person.distanceTo(Player::current());
        int32_t place = found_.size();
        while (place > 0 && found_[place - 1].distance > distance) {
            place--;
        }
        if (found_.isFull()) {
            if (place == found_.size()) {
                return;
            }
            found_.remove(found_.size() - 1);
        }
        found_.insert(place, {.person = person, .distance = distance});
    }

    FixedList<Found, LockedChoice::most> found_;
};

/* --- Choosing -------------------------------------------------------------------------------- */

const char *whyNobody() {
    switch (whom()) {
    case Whom::Jason:
        return "Jason is not here.";
    case Whom::Lucia:
        return "Lucia is not here.";
    case Whom::Bodyguards:
        return "You have no bodyguards for this.";
    case Whom::People:
        break;
    }
    return "There is nobody near you for this.";
}

void choose() {
    isAboutPlayer = whom() == played();
    choice.clear();
    if (!isAboutPlayer) {
        choice.choose(isCrowd() ? howMany() : HowMany::Nearest, Candidates::find());
    }
    who::isNobody = !isAboutPlayer && choice.isEmpty();
    if (who::isNobody && !isPicking()) {
        showProblem(whyNobody());
    }
}

void chooseAgain() {
    if (isPicking()) {
        showProblem("Pick them on the page below.");
    } else {
        choose();
    }
}

void goBackToPlayer() {
    isAboutPlayer = true;
    choice.clear();
    who::isNobody = false;
    whomIndex = static_cast<int32_t>(played());
    howManyIndex = 0;
}

bool isThere(const Entity &entity) {
    return entity && entity.asPerson().isAlive();
}

/* The chosen ones stay the same, except for those who are gone. */
void keepChoice() {
    if (choice.isEmpty() && !isPicking()) {
        choice.choose(isCrowd() ? howMany() : HowMany::Nearest, Candidates::find()); /* somebody may have come */
        return;
    }
    switch (choice.update(isThere, Candidates::find)) {
    case LockedChoice::Change::Replaced:
        showHelp("Somebody you chose is gone. Look who has the mark now.");
        break;
    case LockedChoice::Change::Nobody:
        showHelp("Nobody you chose is here any more. Choose again.");
        break;
    case LockedChoice::Change::Fewer:
        if (howMany() != HowMany::All) {
            showHelp("Somebody you chose is gone.");
        }
        break;
    case LockedChoice::Change::None:
        break;
    }
}

/* --- The list to pick from ------------------------------------------------------------------- */

struct Listed {
    Person person;
    bool isChosen = false;
    char label[72] = {};
};

Listed listed[LockedChoice::most];
Item listItems[count(listed)];

constexpr Item emptyList[] = {Info("Nobody is near", nullptr)};

void pick(const Item &item) {
    auto &entry = listed[&item.context<Listed>() - listed];
    if (!isThere(entry.person)) {
        entry.isChosen = false;
        showProblem("They are gone.");
    } else if (choice.has(entry.person) != entry.isChosen) {
        choice.toggle(entry.person);
    }
    who::isNobody = choice.isEmpty();
}

extern Page listPage;

/* It stays as it is while it is open, so that nobody moves away under the cursor. */
void openList(const Page & /*page*/) {
    LockedChoice::Entities people = choice.entities();
    for (const Entity &entity : Candidates::find()) {
        if (!people.has(entity)) {
            people.add(entity);
        }
    }
    int32_t size = 0;
    for (const Entity &entity : people) {
        Listed &entry = listed[size];
        entry.person = entity.asPerson();
        entry.isChosen = choice.has(entity);
        TextWriter label(entry.label);
        writeEntityName(label, entity);
        label.append(", ", static_cast<int32_t>(entity.distanceTo(Player::current())), " m");
        listItems[size++] = Toggle(entry.label, entry.isChosen).with(&entry).onChange(pick);
    }
    listPage.items = size > 0 ? List<const Item>(listItems, size) : List<const Item>(emptyList);
}

Page listPage = {.title = "Pick people", .items = emptyList, .opened = openList};

void writePicked(TextWriter &out) {
    const LockedChoice::Entities &people = choice.entities();
    if (people.size() == 1) {
        writeEntityName(out, people[0]);
    } else if (!people.isEmpty()) {
        out.append(people.size(), " people");
    }
}

/* --- Marks ----------------------------------------------------------------------------------- */

void mark(const Entity &entity, uint32_t color) {
    constexpr float line = 6.0F;
    ScreenBox box;
    if (entity && findOnScreen(entity, box)) {
        drawOutline(box, color, line);
    }
}

void markChosen() {
    constexpr uint32_t chosenColor = 0xFFC83C;
    constexpr uint32_t selectedColor = 0xFFFFFF;
    for (const Entity &entity : choice.entities()) {
        mark(entity, chosenColor);
    }
    const Item *const selected = selectedItem();
    if (selected >= listItems && selected < listItems + count(listItems)) {
        const auto &entry = selected->context<Listed>();
        if (!entry.isChosen) {
            mark(entry.person, selectedColor);
        }
    }
}

/* --- The rows -------------------------------------------------------------------------------- */

constexpr Item items[] = {
    Choice("Who", whomIndex, whomNames)
        .withoutPosition()
        .icon(icons::people)
        .onChange(choose)
        .needs(needs<who::needed>)
        .about("Whom this page is about. It is about you again when you leave it"),
    Choice("Which ones", howManyIndex, howManyNames)
        .withoutPosition()
        .onChange(choose)
        .onConfirm(chooseAgain)
        .needs(needs<who::needed>)
        .partOf(isCrowd)
        .about("They stay chosen and have a mark; Cross chooses again"),
    Submenu("Pick people", listPage)
        .shows(writePicked)
        .needs(needs<who::needed>)
        .partOf(isPicking)
        .about("Those around you, with a white mark for the one in the list"),
};

void frame() {
    constexpr uint32_t framesBetween = 15;
    if (!shownPage || !isPageOpen(*shownPage)) {
        if (isMenuOpen() || isAboutPlayer) {
            goBackToPlayer();
        }
        who::isNobody = false; /* a hotkey is about the player, whoever stays chosen while the menu is closed */
        return;
    }
    if (isAboutPlayer || whom() == played()) {
        goBackToPlayer();
        return;
    }
    if (frameNumber() % framesBetween == 0) {
        keepChoice();
    }
    who::isNobody = choice.isEmpty();
    markChosen();
}

void init() {
    shownPage = nullptr;
    goBackToPlayer();
}

} // namespace

namespace who {

bool isNobody;

/* A search or a pinned row also opens pages that are not on the screen. */
void open(const Page &page, bool (*mayBeChosen)(const Person &person)) {
    if (isPageOpen(page)) {
        shownPage = &page;
        isWelcome = mayBeChosen;
    }
}

bool isPlayer() {
    return isAboutPlayer || !shownPage || !isPageOpen(*shownPage);
}

bool isOthers() {
    return !isPlayer();
}

People others() {
    People people;
    if (isOthers()) {
        for (const Entity &entity : choice.entities()) {
            people.add(entity.asPerson());
        }
    }
    return people;
}

Person first() {
    if (isPlayer()) {
        return Player::current();
    }
    return choice.isEmpty() ? Person() : choice.entities()[0].asPerson();
}

} // namespace who

const Rows whoRows = items;
const Feature whoFeature = {.init = init, .frame = frame};
