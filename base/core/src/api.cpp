#include "core/api.hpp"

#include "core/api_pages.hpp"
#include "core/api_shortcuts.hpp"
#include "core/feedback.hpp"
#include "core/host.hpp"
#include "core/keyboard.hpp"
#include "core/notice.hpp"
#include "core/picture_data.hpp"
#include "core/preview.hpp"
#include "core/question.hpp"
#include "core/search.hpp"
#include "core/shared.hpp"
#include "core/store.hpp"
#include "core/texture_abi.hpp"
#include "core/wheel.hpp"
#include "ol/feature.hpp"
#include "ol/game.hpp"
#include "ol/memory.hpp"
#include "ol/player.hpp"
#include "ol/theme.hpp"

namespace ol {

namespace {

using Request = ApiBox::Request;

ApiBox &box() {
    return host()->shared->api;
}

/* --- Messages -------------------------------------------------------------------------------- */

struct Message {
    char text[400] = {};
    uint32_t count = 0;    /* so many so far */
    uint32_t newCount = 0; /* and so many of them were new */
};

Message lastMessage;

/* Without the codes of the game for colors and pictures, which stand between two of these: ~ */
void writePlain(TextWriter &out, const char *text) {
    while (*text != '\0') {
        const char *end = text + 1;
        while (*text == '~' && *end != '\0' && *end != '~' && *end != ' ') {
            end++;
        }
        if (*text == '~' && *end == '~') {
            const bool isLineBreak = text[1] == 'n' && text[2] == '~';
            text = end + 1;
            if (isLineBreak) {
                out.append(' ');
            }
        } else {
            out.append(*text++);
        }
    }
}

/* --- Requests -------------------------------------------------------------------------------- */

struct Refusal {
    uint32_t status = 0; /* 0 for none */
    const char *error = "";
    const char *message = "";

    constexpr Refusal() = default;
    constexpr Refusal(uint32_t status, const char *error, const char *message)
        : status(status), error(error), message(message) {}
};

/* The texts here are the same in every language. */
constexpr Refusal pageGone = {404, "page_gone", "This page is not there any more."};
constexpr Refusal rowGone = {404, "row_gone", "This row is not there any more."};
constexpr Refusal notInGame = {409, "not_in_game", "The player is not in the game now."};
constexpr Refusal notAvailable = {409, "not_available", "This does not work in this version of the game."};
constexpr Refusal pictureGone = {404, "picture_gone", "The game does not have this picture."};
constexpr Refusal menuClosed = {409, "not_now", "The menu is closed."};
constexpr Refusal buttonUnused = {409, "not_now", "The menu does not use this button now."};
constexpr Refusal typing = {409, "not_now", "The player is typing on the TV."};
constexpr Refusal wheelShown = {409, "not_now", "The player is using the wheel."};
constexpr Refusal listFull = {409, "full", "There is no room for more rows."};
constexpr Refusal notAddable = {409, "not_addable",
                                "This row does not fit there, or its page has other rows each time."};
constexpr Refusal notListed = {404, "row_gone", "This row is not in the list."};
constexpr Refusal unknownList = {400, "bad_request", "The menu does not have this list."};
constexpr Refusal teleporting = {409, "not_now", "The player cannot be moved now."};
constexpr Refusal unknownButton = {400, "bad_request", "There is no such button."};
constexpr Refusal buttonInUse = {409, "disabled", "This button does something else now, so it cannot be a hotkey."};
constexpr Refusal unknownWheelPage = {400, "bad_request", "The wheel does not have this page."};
constexpr Refusal wrongValue = {400, "bad_request", "This row does not take this value."};
constexpr Refusal nothingToPress = {400, "bad_request", "Pressing does nothing on this row."};

uint32_t pressedButtons;
bool wasClosed;

/* Whether a value of this kind fits the row, and gives it that. */
bool setValue(const Item &item, const Request &request) {
    const uint32_t before = hashOfValue(item);
    const bool isSwitch = request.kind == ApiBox::Value::Switch;
    if (!item.isSwitch() && isSwitch) {
        return false;
    }
    if ((item.kind() == ItemKind::Color) != (request.kind == ApiBox::Value::Color)) {
        return false;
    }
    switch (item.kind()) {
    case ItemKind::Toggle:
    case ItemKind::ToggleGroup:
        if (!isSwitch) {
            return false;
        }
        item.switchTo(request.value != 0.0);
        break;
    case ItemKind::Number: {
        const auto &[value, range, unit] = item.number();
        const double rounded = request.value + (request.value < 0.0 ? -0.5 : 0.5);
        *value = static_cast<int32_t>(clamp(rounded, double{1} * range->min, double{1} * range->max));
        break;
    }
    case ItemKind::Decimal: {
        const auto &[value, range, unit] = item.decimal();
        *value = clamp(static_cast<float>(request.value), range->min, range->max);
        break;
    }
    case ItemKind::Choice: {
        const auto &[index, names, icons] = item.choice();
        const auto chosen = static_cast<int32_t>(clamp(request.value, -1.0, 1.0e6));
        if (!names.contains(chosen)) {
            return false;
        }
        *index = chosen;
        break;
    }
    case ItemKind::Color: {
        const auto color = static_cast<uint32_t>(request.value);
        const Setting *const setting = settingFor(item);
        if (color == noColor && !(setting && setting->canBeNoColor())) {
            return false;
        }
        item.pickedColor() = color;
        break;
    }
    default:
        return false;
    }
    if (hashOfValue(item) != before) {
        item.changeFunction()(item);
    }
    return true;
}

Refusal useRow(JsonWriter &json, const Navigation &navigation, const Request &request) {
    const FoundPage found = openApiPage(navigation, request.path);
    if (!found.page) {
        return pageGone;
    }
    const Item *item = findRowById(*found.page, request.row);
    if (!item) {
        return rowGone;
    }
    item = openOriginOf(*found.page, *item).item;
    if (!item->isAvailable()) {
        return notAvailable;
    }
    if (item->isDisabled()) {
        return {409, "disabled", whyDisabled(*item)};
    }
    const uint32_t messages = lastMessage.count;
    const ProgramInUse program(request.saysYes != 0);
    if (request.call == ApiBox::Call::Set) {
        if (!setValue(*item, request)) {
            return wrongValue;
        }
    } else if (useItem(*item) == ItemUse::Nothing) {
        return nothingToPress;
    }
    if (const char *const question = ProgramInUse::question()) {
        return {409, "asks", question};
    }
    json.object([&] {
        json.field("ok", true);
        json.field("message", lastMessage.count != messages ? lastMessage.text : "");
        item = findRowById(*found.page, request.row); /* what it did may have changed the page */
        if (item) {
            json.object("row", [&] { writeRow(json, *found.page, *item, request.row, request.path); });
        }
    });
    return {};
}

Refusal showPage(JsonWriter &json, const Navigation &navigation, const Request &request) {
    const FoundPage found = openApiPage(navigation, request.path);
    if (!found.page) {
        return pageGone;
    }
    json.object([&] { writePage(json, *found.page, request.path); });
    return {};
}

Refusal openMenu(Navigation &navigation, const Request &request) {
    if (request.path[0] == '\0') {
        if (!navigation.isOpen()) {
            navigation.open();
        }
        return {};
    }
    FoundPage found;
    {
        const ShownRows shown(navigation);
        found = openPage(request.path);
    }
    if (!found.page) {
        return pageGone;
    }
    navigation.openAt({found.steps, found.stepCount});
    return navigation.top().page == found.page ? Refusal{} : pageGone;
}

Refusal refusalFor(ShortcutResult result) {
    switch (result) {
    case ShortcutResult::Done:
        return {};
    case ShortcutResult::UnknownList:
        return unknownList;
    case ShortcutResult::UnknownButton:
        return unknownButton;
    case ShortcutResult::UnknownWheelPage:
        return unknownWheelPage;
    case ShortcutResult::RowGone:
        return rowGone;
    case ShortcutResult::NotAddable:
        return notAddable;
    case ShortcutResult::NotListed:
        return notListed;
    case ShortcutResult::Full:
        return listFull;
    case ShortcutResult::Busy:
        return wheelShown;
    case ShortcutResult::ButtonInUse:
        return buttonInUse;
    }
    return wrongValue;
}

/* Answers with all lists, as adding a row to one may move others. */
Refusal changeShortcuts(JsonWriter &json, Navigation &navigation, const Request &request) {
    {
        const ShownRows shown(navigation);
        const bool adds = request.call == ApiBox::Call::Add;
        if (const Refusal refusal = refusalFor(adds ? addShortcut(request) : removeShortcut(request));
            refusal.status != 0) {
            return refusal;
        }
        json.object([&] { writeShortcuts(json); });
    }
    navigation.reload(); /* it may show one of the lists */
    return {};
}

Refusal pressButton(const Navigation &navigation, const Request &request) {
    const uint32_t button = buttonCalled(request.button);
    if (button == 0) {
        return unknownButton;
    }
    if (!navigation.isOpen()) {
        return menuClosed;
    }
    if (((navigation.usedButtons() | wheelButtonsToHide()) & button) == 0) {
        return buttonUnused;
    }
    pressedButtons |= button;
    return {};
}

Refusal teleport(const Request &request) {
    const Vec3 place = {.x = request.x, .y = request.y, .z = request.z};
    const Arrival arrival = request.hasHeight != 0 ? Arrival::Exact : Arrival::Ground;
    return Player::teleport(place, arrival) ? Refusal{} : teleporting;
}

Refusal answer(JsonWriter &json, Navigation &navigation, const Request &request, bool canShow) {
    using Call = ApiBox::Call;
    if (request.call == Call::Menu) {
        json.object([&] { writeMenu(json, navigation); });
        return {};
    }
    if (!isInPlay() || (request.call == Call::Open && !canShow)) {
        return notInGame;
    }
    const bool isForScreen = request.call == Call::Open || request.call == Call::Close || request.call == Call::Button;
    if (isForScreen && isTyping()) {
        return typing;
    }
    switch (request.call) {
    case Call::Page: {
        const ShownRows shown(navigation);
        return showPage(json, navigation, request);
    }
    case Call::Set:
    case Call::Press: {
        const ShownRows shown(navigation);
        return useRow(json, navigation, request);
    }
    case Call::Shortcuts: {
        const ShownRows shown(navigation);
        json.object([&] { writeShortcuts(json); });
        return {};
    }
    case Call::Add:
    case Call::Remove:
        return changeShortcuts(json, navigation, request);
    case Call::Open:
        return openMenu(navigation, request);
    case Call::Close:
        wasClosed = wasClosed || navigation.isOpen();
        navigation.close();
        return {};
    case Call::Button:
        return pressButton(navigation, request);
    case Call::Teleport:
        return teleport(request);
    default:
        return wrongValue;
    }
}

void finishRequest(uint32_t status, size_t length) {
    box().status = status;
    box().length = static_cast<uint32_t>(length);
    __atomic_store_n(&box().answered, box().asked, __ATOMIC_RELEASE);
}

void finishRequest(const Refusal &refusal, TextWriter &out) {
    if (refusal.status != 0) {
        out = TextWriter(box().answer);
        JsonWriter json(out);
        json.object([&] {
            json.field("ok", false);
            json.field("error", refusal.error);
            json.field("message", refusal.message);
        });
    } else if (out.length() == 0) {
        out.append("{\"ok\":true}");
    }
    finishRequest(refusal.status != 0 ? refusal.status : 200, out.length());
}

/* Returns its size, or 0 when it cannot be sent. */
size_t copyPicture(uint64_t name) {
    const auto texture = memory::read<detail::GameTexture>(textureOf(name));
    const PictureData picture = {
        .width = texture.width,
        .height = texture.height,
        .format = static_cast<PictureData::Format>(texture.format),
        .tiles = static_cast<PictureData::Tiles>(texture.tiles),
    };
    if (!picture.isKnown() || sizeof picture + picture.size() > sizeof box().answer) {
        return 0;
    }
    __builtin_memcpy(box().answer, &picture, sizeof picture);
    return memory::readBytes(texture.data, box().answer + sizeof picture, picture.size())
               ? sizeof picture + picture.size()
               : 0;
}

/* It takes the game a few frames to load one, in which this does not answer yet. */
void answerPicture(uint64_t name) {
    TextWriter out(box().answer);
    const PictureState state = isInPlay() ? loadPicture(name) : PictureState::Missing;
    if (state == PictureState::Loading) {
        return;
    }
    const size_t length = state == PictureState::Loaded ? copyPicture(name) : 0;
    if (length > 0) {
        finishRequest(200, length);
    } else {
        finishRequest(isInPlay() ? pictureGone : notInGame, out);
    }
}

void answerRequest(Navigation &navigation, bool canShow) {
    const uint32_t asked = __atomic_load_n(&box().asked, __ATOMIC_ACQUIRE);
    if (asked == box().answered) {
        return;
    }
    const Request request = box().request;
    if (request.number != asked) {
        return;
    }
    if (request.call == ApiBox::Call::Picture) {
        answerPicture(request.picture);
        return;
    }
    TextWriter out(box().answer);
    JsonWriter json(out);
    Refusal refusal = answer(json, navigation, request, canShow);
    if (out.isFull()) {
        refusal = {500, "too_long", "This page is too long to send."};
    }
    finishRequest(refusal, out);
}

/* --- Events ---------------------------------------------------------------------------------- */

bool hasRoomForEvent() {
    return box().eventsWritten - box().eventsRead < ApiBox::eventCount;
}

/* `write` adds the fields. Returns false when the loader is too far behind. */
template <typename Write> bool sendEvent(const char *name, Write write) {
    if (!hasRoomForEvent()) {
        return false;
    }
    const uint32_t number = box().eventsWritten;
    ApiBox::Event &event = box().events[number % ApiBox::eventCount];
    TextWriter(event.name).append(name);
    TextWriter out(event.json);
    JsonWriter json(out);
    write(json);
    __atomic_store_n(&box().eventsWritten, number + 1, __ATOMIC_RELEASE);
    return true;
}

/* The values of all rows as they were, to see which changed. Those that found no room to be sent wait for the next
 * time, as their old value stays here. */
template <int32_t most> class SeenValues {
  public:
    void restart(bool forget) {
        next_ = 0;
        known_ = forget ? 0 : known_;
    }

    template <typename Send> void compare(const Item &item, Send send) {
        if (next_ == most) {
            return;
        }
        const uint32_t now = hashOfValue(item);
        uint32_t &before = values_[next_++];
        if (next_ > known_) {
            before = now;
            known_ = next_;
        } else if (before != now && send()) {
            before = now;
        }
    }

  private:
    uint32_t values_[most] = {};
    int32_t next_ = 0;
    int32_t known_ = 0;
};

SeenValues<8192> menuValues;  /* of the pages with the same rows each time */
SeenValues<1024> shownValues; /* of the one on the screen, when it is not one of them */

ShortcutWatch shortcuts;

uint32_t listenersBefore;
bool isListening;
bool wasInGame;
uint32_t shownMenu; /* a hash of what is on the screen, without the values */
uint32_t shownCursor;
uint32_t messagesSent;
uint32_t framesToValues;

bool sendValue(const char *path, const Page &page, const Item &item) {
    return sendEvent("value", [&](JsonWriter &json) {
        json.object([&] {
            char id[rowIdCapacity];
            TextWriter out(id);
            writeRowId(out, page, item);
            json.field("path", path);
            json.field("row", out.text());
            json.field("label", item.label());
            writeValue(json, item);
        });
    });
}

/* Goes through all pages that have the same rows each time. */
class ValueScan {
  public:
    // NOLINTNEXTLINE(misc-no-recursion): never deeper than mostSteps
    void visit(const Page &page) {
        for (const Item &item : page.items) {
            menuValues.compare(item, [&] {
                char path[Request::pathSize];
                TextWriter out(path);
                writePath(out);
                return sendValue(path, page, item);
            });
        }
        if (depth_ == FoundPage::mostSteps) {
            return;
        }
        pages_[depth_] = &page;
        for (const Item &item : page.items) {
            if (item.kind() == ItemKind::Submenu && item.isAvailable() && hasSameRows(item.page()) &&
                !isOnPath(item.page())) {
                rows_[depth_++] = &item;
                visit(item.page());
                depth_--;
            }
        }
    }

  private:
    /* Some pages lead back to others. */
    [[nodiscard]] bool isOnPath(const Page &page) const {
        for (int32_t i = 0; i <= depth_; i++) {
            if (pages_[i] == &page) {
                return true;
            }
        }
        return false;
    }

    void writePath(TextWriter &out) const {
        for (int32_t i = 0; i < depth_; i++) {
            if (i > 0) {
                out.append(pathDivider);
            }
            writeRowId(out, *pages_[i], *rows_[i]);
        }
    }

    const Page *pages_[FoundPage::mostSteps + 1] = {};
    const Item *rows_[FoundPage::mostSteps] = {};
    int32_t depth_ = 0;
};

uint32_t hashOfMenu(const Navigation &navigation) {
    if (!navigation.isOpen()) {
        return 0;
    }
    const auto depth = static_cast<uint32_t>(navigation.levels().size());
    const uint32_t shape = (depth * 2) + (navigation.categories() ? 1 : 0);
    return (hashOfRows(*navigation.top().page) * 31) + shape;
}

/* `isFirst` when the programs have not been told anything yet. */
void sendValues(const Navigation &navigation, bool isOtherPage, bool isFirst) {
    constexpr uint32_t framesBetween = 5;
    framesToValues = isFirst || framesToValues == 0 ? framesBetween : framesToValues - 1;
    if (framesToValues == framesBetween) {
        menuValues.restart(isFirst);
        ValueScan().visit(menuDefinition.firstPage);
    }
    const Page &page = *navigation.top().page;
    char path[Request::pathSize];
    TextWriter out(path);
    if (!navigation.isOpen() || hasSameRows(page) || !writePathOf(out, navigation)) {
        return;
    }
    shownValues.restart(isFirst || isOtherPage);
    for (const Item &item : page.items) {
        shownValues.compare(item, [&] { return sendValue(path, page, item); });
    }
}

void sendMessage() {
    messagesSent = lastMessage.newCount;
    sendEvent("message", [](JsonWriter &json) { json.object([&] { json.field("text", lastMessage.text); }); });
}

void sendEvents(const Navigation &navigation) {
    const bool isFirst = !isListening;
    isListening = box().listeners > 0;
    if (!isListening) {
        return;
    }
    const uint32_t menu = hashOfMenu(navigation);
    const bool isOtherPage = menu != shownMenu;
    const auto cursor = static_cast<uint32_t>(navigation.top().cursor);
    if (isFirst) { /* the loader tells new programs about the menu by itself */
        messagesSent = lastMessage.newCount;
        wasInGame = isInPlay();
        shortcuts.restart();
    }
    if (isInPlay() != wasInGame) {
        wasInGame = isInPlay();
        sendEvent("game", [](JsonWriter &json) { json.object([&] { json.field("inGame", wasInGame); }); });
    }
    if (isOtherPage && !isFirst) {
        sendEvent("menu", [](JsonWriter & /*json*/) {});
    } else if (cursor != shownCursor && navigation.isOpen()) {
        sendEvent("selected", [&](JsonWriter &json) { json.object([&] { writeSelected(json, navigation); }); });
    }
    shownMenu = menu;
    shownCursor = cursor;
    if (isInPlay()) {
        sendValues(navigation, isOtherPage, isFirst);
    }
    shortcuts.compare([](const char *list) {
        return sendEvent("shortcuts", [&](JsonWriter &json) { json.object([&] { json.field("list", list); }); });
    });
    if (messagesSent != lastMessage.newCount) {
        sendMessage();
    }
}

void greetListeners() {
    const uint32_t listeners = box().listeners;
    if (listeners > listenersBefore) {
        showNotice("An external app is connected");
    }
    listenersBefore = listeners;
}

} // namespace

void resetApi() {
    pressedButtons = 0;
    wasClosed = false;
    isListening = false;
    listenersBefore = 0;
    lastMessage = {};
    box().gameFrames = 0;
    box().menuFrames = 0;
}

void countFrames(uint32_t ofGame) {
    box().gameFrames = box().gameFrames + ofGame;
    box().menuFrames = box().menuFrames + 1;
}

void closeApi() {
    box().isAllowed = 0;
}

bool updateApi(Navigation &navigation, bool canShow) {
    wasClosed = false;
    box().isInGame = isInPlay() ? 1 : 0;
    box().isAllowed = config.otherPrograms ? 1 : 0;
    answerRequest(navigation, canShow);
    sendEvents(navigation);
    greetListeners();
    return wasClosed;
}

uint32_t takeApiButtons() {
    const uint32_t buttons = pressedButtons;
    pressedButtons = 0;
    return buttons;
}

void noteMessage(const char *text, bool isNew) {
    TextWriter out(lastMessage.text);
    writePlain(out, text);
    lastMessage.count++;
    lastMessage.newCount += isNew ? 1 : 0;
}

} // namespace ol
