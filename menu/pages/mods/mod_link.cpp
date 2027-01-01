#include "mods/mod_link.hpp"

#include "mods/emote_buttons.hpp"
#include "mods/emotes.hpp"

using namespace ol;

namespace {

/* Mods look for a command in each of their frames, and only find the last one. */
constexpr uint64_t commandPause = 100'000; /* microseconds */

struct StateName {
    const char *name;
    ModLink::State state;
};

constexpr StateName stateNames[] = {
    {.name = "waiting", .state = ModLink::State::Waiting}, {.name = "entering", .state = ModLink::State::Entering},
    {.name = "running", .state = ModLink::State::Running}, {.name = "empty", .state = ModLink::State::Empty},
    {.name = "resting", .state = ModLink::State::Resting}, {.name = "failed", .state = ModLink::State::Failed},
};

/* While there is no connection. */
ModLink::State stateOf(Companion::State state) {
    switch (state) {
    case Companion::State::Starting:
        return ModLink::State::Starting;
    case Companion::State::Failed:
        return ModLink::State::Failed;
    default:
        return ModLink::State::Off;
    }
}

bool sendText(char kind, const TextWriter &text) {
    return Companion::send(static_cast<uint32_t>(kind), text.text(), static_cast<int32_t>(text.length()));
}

} // namespace

void ModLink::reset() {
    end();
    state_ = State::Off;
    folder_[0] = '\0';
    commandedAt_ = 0;
    loadsSince_ = 0;
    runningSince_ = 0;
}

void ModLink::update() {
    const Companion::State now = Companion::state();
    const bool isConnected = now == Companion::State::Connected;
    if (isConnected && !isConnected_) {
        begin();
    } else if (!isConnected && isConnected_) {
        end();
    }
    if (!isConnected) {
        const State state = stateOf(now);
        isNew_ = isNew_ || state != state_;
        state_ = state;
        followLoading();
        return;
    }
    while (const Companion::Message *const message = Companion::next()) {
        read(*message);
    }
    constexpr uint64_t patience = 3'000'000; /* microseconds, for the list and the file */
    if (!isGoSent_ && !sendsGo_ && clockMicroseconds() - connectedAt_ > patience) {
        sendsGo_ = true;
    }
    followLoading();
    send();
}

void ModLink::followLoading() {
    constexpr uint64_t patience = 8'000'000; /* microseconds, for the pages of the mods */
    const uint64_t now = clockMicroseconds();
    if (state_ != State::Running) {
        runningSince_ = 0;
    } else if (runningSince_ == 0) {
        runningSince_ = now;
    }
    const bool isOnWay = state_ == State::Starting || state_ == State::Waiting || state_ == State::Entering;
    const bool waitsForPages = state_ == State::Running && settings_[0] == '\0' && now - runningSince_ < patience;
    if (!isOnWay && !waitsForPages) {
        loadsSince_ = 0;
    } else if (loadsSince_ == 0) {
        loadsSince_ = now;
    }
}

int32_t ModLink::secondsLoading() const {
    constexpr uint64_t second = 1'000'000; /* microseconds */
    return loadsSince_ == 0 ? 0 : static_cast<int32_t>((clockMicroseconds() - loadsSince_) / second) + 1;
}

bool ModLink::takeNews() {
    const bool isNew = isNew_;
    isNew_ = false;
    return isNew;
}

void ModLink::begin() {
    end();
    isConnected_ = true;
    connectedAt_ = clockMicroseconds();
    session_ = connectedAt_;
    number_ = 0;
}

void ModLink::end() {
    isConnected_ = false;
    hasList_ = false;
    asksForFile_ = false;
    waitsForFile_ = false;
    sendsWishes_ = false;
    sendsGo_ = false;
    isGoSent_ = false;
    file_[0] = '\0';
    settings_[0] = '\0';
    commands_.clear();
    mods_.clear();
    isNew_ = true;
}

void ModLink::read(const Companion::Message &message) {
    switch (message.kind) {
    case 'S':
        readState(message.text);
        break;
    case 'L':
        isNew_ = mods_.read(message.text) || isNew_;
        if (!hasList_) {
            hasList_ = true;
            checkButtons();
        }
        break;
    case 'W':
        isNew_ = (!sendsWishes_ && mods_.readWishes(message.text)) || isNew_;
        break;
    case 'R':
        copyText(settings_, sizeof settings_, message.text, static_cast<size_t>(message.size));
        settingsAt_ = clockMicroseconds();
        isNew_ = true;
        break;
    case 'F':
        readFile(message.text);
        break;
    default:
        break;
    }
}

void ModLink::readState(const char *text) {
    size_t size = 0;
    while (text[size] != '\0' && text[size] != '\n') {
        size++;
    }
    for (const StateName &each : stateNames) {
        if (textLength(each.name) == size && sameBytes(each.name, text, size)) {
            state_ = each.state;
        }
    }
    copyText(folder_, text + size + (text[size] == '\n' ? 1 : 0));
    isNew_ = true;
}

/* Looks whether VI Emotes would open with buttons of the menu. */
void ModLink::checkButtons() {
    const Mod *const mod = mods_.named(emotes::modName);
    if (mod && mod->isWanted) {
        asksForFile_ = true;
        waitsForFile_ = true;
    } else if (!waitsForFile_) {
        sendsGo_ = !isGoSent_;
    }
}

void ModLink::readFile(const char *text) {
    const size_t name = textLength(emoteButtons::file);
    if (!waitsForFile_ || textLength(text) < name || !sameBytes(text, emoteButtons::file, name)) {
        return;
    }
    waitsForFile_ = false;
    sendsGo_ = !isGoSent_;
    const uint32_t taken[] = {quickWheelButtons(), openMenuButtons()};
    char changed[sizeof file_ - 64];
    TextWriter json(changed);
    const char *const saved = text[name] == '\n' ? text + name + 1 : "";
    const emoteButtons::Choice choice = emoteButtons::choose(saved, taken, isHotkey, json);
    if (!choice.name) {
        return;
    }
    TextWriter(file_).append(emoteButtons::file, '\n', json.text());
    const Mod *const mod = mods_.named(emotes::modName);
    const bool hasStarted = state_ == State::Running && mod && mod->isOn;
    showHelp({hasStarted ? "VI Emotes opens with {1} from the next start of the game" : "VI Emotes opens with {1}",
              MenuText{choice.name}});
}

void ModLink::sendWishes() {
    sendsWishes_ = true;
    isNew_ = true;
    if (hasList_) {
        checkButtons();
    }
}

void ModLink::press(const char *page, const char *id, int32_t times) {
    Command command = {.times = times};
    copyText(command.page, page);
    copyText(command.id, id);
    if (times > 0) {
        commands_.add(command);
    }
}

void ModLink::switchTo(const char *page, const char *id, bool isOn) {
    Command command = {.kind = Command::Kind::Switch, .isOn = isOn};
    copyText(command.page, page);
    copyText(command.id, id);
    commands_.add(command);
}

/* Only the last value of a setting counts, but a button may be pressed twice. */
void ModLink::put(const ModSetting &setting) {
    const bool isButton = setting.kind == ModSetting::Kind::Button;
    for (int32_t i = commands_.size() - 1; i >= 0 && !isButton; i--) {
        if (commands_[i].kind == Command::Kind::Put && sameText(commands_[i].id, setting.id)) {
            commands_.remove(i);
        }
    }
    Command command = {.kind = Command::Kind::Put, .value = setting.value(), .decimals = setting.range.decimals};
    copyText(command.id, setting.id);
    commands_.add(command);
}

/* One message at a time. What the mods need before they start goes first. */
void ModLink::send() {
    if (asksForFile_) {
        char name[64];
        asksForFile_ = !sendText('F', TextWriter(name).append(emoteButtons::file));
    } else if (file_[0] != '\0') {
        if (Companion::send('F', file_, static_cast<int32_t>(textLength(file_)))) {
            file_[0] = '\0';
        }
    } else if (sendsWishes_) {
        char lines[ModList::most * (sizeof(Mod::key) + 5)];
        TextWriter wishes(lines);
        mods_.writeWishes(wishes);
        sendsWishes_ = !sendText('W', wishes);
    } else if (sendsGo_) {
        isGoSent_ = Companion::send('G', "", 0);
        sendsGo_ = !isGoSent_;
    } else if (!commands_.isEmpty() && clockMicroseconds() - commandedAt_ >= commandPause && sendCommand()) {
        commandedAt_ = clockMicroseconds();
    }
}

bool ModLink::sendCommand() {
    Command &command = commands_[0];
    if (!send(command)) {
        return false;
    }
    if (--command.times <= 0) {
        commands_.remove(0);
    }
    return true;
}

bool ModLink::send(const Command &command) {
    char json[320];
    TextWriter out(json);
    if (command.kind == Command::Kind::Put) {
        out.append(command.id, ' ', Decimal{.number = command.value, .decimals = command.decimals});
        return sendText('P', out);
    }
    out.append(R"({"session":")", Hex{session_}, R"(","seq":)", number_ + 1, R"(,"menu_id":")", command.page);
    out.append(R"(","item_id":")", command.id, R"(","type":")",
               command.kind == Command::Kind::Switch ? "toggle" : "action");
    out.append(R"(","value":)", command.isOn ? "true}" : "false}");
    if (!sendText('C', out)) {
        return false;
    }
    number_++;
    return true;
}
