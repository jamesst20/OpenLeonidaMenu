#include "check.hpp"
#include "wave_file.hpp"

#include "ol_loader/companion.hpp"
#include "ol_loader/files.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace ol;
using namespace ol::loader;

namespace {

using State = CompanionBox::State;
using Wish = CompanionBox::Wish;

std::vector<uint8_t> bytesOfText(const std::string &text) {
    return {text.begin(), text.end()};
}

uint32_t adlerOf(const std::string &text) {
    uint32_t a = 1;
    uint32_t b = 0;
    for (const char each : text) {
        a = (a + static_cast<uint8_t>(each)) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16U) | a;
}

/* As pack_companion.py does it, but without making it smaller. */
std::vector<uint8_t> packed(const std::string &program) {
    constexpr size_t mostInBlock = 0xFFFF;
    std::vector<uint8_t> out;
    for (uint32_t i = 0; i < 8; i++) {
        out.push_back(static_cast<uint8_t>(uint64_t{program.size()} >> (8 * i)));
    }
    out.insert(out.end(), {0x78, 0x01});
    for (size_t at = 0; at < program.size(); at += mostInBlock) {
        const auto size = static_cast<uint32_t>(std::min(mostInBlock, program.size() - at));
        const bool isLast = at + size == program.size();
        out.insert(out.end(),
                   {static_cast<uint8_t>(isLast ? 1 : 0), static_cast<uint8_t>(size), static_cast<uint8_t>(size >> 8U),
                    static_cast<uint8_t>(~size), static_cast<uint8_t>(~size >> 8U)});
        out.insert(out.end(), program.begin() + static_cast<ptrdiff_t>(at),
                   program.begin() + static_cast<ptrdiff_t>(at + size));
    }
    const uint32_t sum = adlerOf(program);
    for (uint32_t i = 0; i < 4; i++) {
        out.push_back(static_cast<uint8_t>(sum >> (24 - (8 * i))));
    }
    return out;
}

bool isThere(const std::string &path) {
    return access(path.c_str(), F_OK) == 0;
}

/* Everything that the core, the ELF loader of the console and the companion do. */
struct Console {
    SongFolder folder;
    std::string marker = folder.path() + "/companion";
    std::unique_ptr<CompanionBox> box = std::make_unique<CompanionBox>();
    std::vector<uint8_t> program = packed(std::string(200'000, 'x') + "end");
    Socket elfLoader = listenOn(0);
    Socket door = listenOn(0); /* of the companion */
    Socket companion;          /* its side of the connection */
    CompanionPorts ports = {.elfLoader = portOf(elfLoader), .companion = portOf(door)};
    CompanionStart start{program, ports};
    CompanionLink link{Process(1), reinterpret_cast<uint64_t>(box.get()), start, marker,
                       std::chrono::milliseconds(150)};

    /* Goes on until that is so, for two seconds at most. */
    bool waitFor(const std::function<bool()> &isSo) {
        for (int i = 0; i < 400; i++) {
            link.poll();
            if (isSo()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    }

    bool connect() {
        box->wish = Wish::Yes;
        return waitFor([&] {
            if (!companion) {
                companion = acceptFrom(door);
            }
            return companion && box->state == State::Connected;
        });
    }

    /* What the ELF loader gets, up to its end. */
    std::string sentProgram() {
        Socket sender;
        std::string text;
        const bool isWhole = waitFor([&] {
            if (!sender) {
                sender = acceptFrom(elfLoader);
                return false;
            }
            char part[4096];
            ssize_t size = 0;
            while ((size = recv(sender.file(), part, sizeof part, 0)) > 0) {
                text.append(part, static_cast<size_t>(size));
            }
            return size == 0;
        });
        return isWhole ? text : "";
    }

    void tell(uint32_t kind, const std::string &text) const {
        const uint32_t head[] = {kind, static_cast<uint32_t>(text.size())};
        std::string all(reinterpret_cast<const char *>(head), sizeof head);
        all += text;
        CHECK_EQUAL(send(companion.file(), all.data(), all.size(), 0), static_cast<ssize_t>(all.size()));
    }

    /* The next message that the core gets, which it then needs no longer. */
    std::string next() {
        if (!waitFor([&] { return box->fromIt.number != box->read; })) {
            return "(none)";
        }
        const std::string text =
            std::string(1, static_cast<char>(box->fromIt.kind)) + std::string(box->fromIt.text, box->fromIt.size);
        CHECK_EQUAL(static_cast<int>(box->fromIt.text[box->fromIt.size]), 0);
        box->read = box->fromIt.number;
        return text;
    }

    void say(uint32_t kind, const std::string &text) const {
        box->toIt.kind = kind;
        box->toIt.size = static_cast<uint32_t>(text.size());
        std::memcpy(box->toIt.text, text.data(), text.size());
        box->toIt.number++;
    }

    /* All that the companion got since the last time, without the heads. */
    std::string heard(size_t size) {
        std::string text;
        waitFor([&] {
            char part[4096];
            const ssize_t got = recv(companion.file(), part, sizeof part, 0);
            text.append(part, got > 0 ? static_cast<size_t>(got) : 0);
            return text.size() >= size;
        });
        return text;
    }
};

} // namespace

TEST(aCompanionIsUnpacked) {
    const std::vector<uint8_t> small = packed("a program");
    CHECK(unpackCompanion(small) == bytesOfText("a program"));
    std::vector<uint8_t> broken = small;
    broken.resize(broken.size() - 6);
    CHECK(!unpackCompanion(broken));
    CHECK(!unpackCompanion({}));
    std::vector<uint8_t> huge = small;
    huge[6] = 0xFF;
    CHECK(!unpackCompanion(huge));
}

TEST(aCompanionIsOnlyStartedWhenThePlayerWantsIt) {
    Console console;
    console.link.poll();
    CHECK_EQUAL(console.box->isThere, 1U);
    CHECK(console.box->state == State::Off);
    CHECK(!acceptFrom(console.elfLoader));
    CHECK(!isThere(console.marker));
    console.box->wish = Wish::No;
    console.link.poll();
    CHECK(!acceptFrom(console.elfLoader));
}

TEST(aCompanionIsSentToTheElfLoaderOnce) {
    Console console;
    console.door = Socket(); /* it does not run yet */
    console.box->wish = Wish::Yes;
    console.link.poll();
    CHECK(console.box->state == State::Starting);
    CHECK(isThere(console.marker));
    CHECK_EQUAL(console.sentProgram(), std::string(200'000, 'x') + "end");
    CHECK(console.waitFor([&] { return console.box->state == State::Failed; })); /* it never came */
    CHECK(!acceptFrom(console.elfLoader));
}

TEST(aCompanionThatRunsIsNotStartedAgain) {
    Console console;
    CHECK(console.connect());
    CHECK(!acceptFrom(console.elfLoader));
}

TEST(aMissingElfLoaderIsNoProblemForTheMenu) {
    Console console;
    console.elfLoader = Socket();
    console.door = Socket();
    console.box->wish = Wish::Yes;
    CHECK(console.waitFor([&] { return console.box->state == State::Failed; }));
}

TEST(messagesOfACompanionArriveInTheirOrder) {
    Console console;
    CHECK(console.connect());
    const std::string longest(CompanionBox::mostFromIt, 'r');
    console.tell('S', "running");
    console.tell('L', "");
    console.tell('R', longest);
    CHECK_EQUAL(console.next(), "Srunning");
    CHECK_EQUAL(console.next(), "L");
    CHECK_EQUAL(console.next(), "R" + longest);
    console.tell('S', "one");
    console.tell('S', "two");
    CHECK(console.waitFor([&] { return console.box->fromIt.number == 4; }));
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    console.link.poll(); /* the core still needs the first one */
    CHECK_EQUAL(std::string(console.box->fromIt.text), "one");
}

TEST(messagesForACompanionArrive) {
    Console console;
    CHECK(console.connect());
    console.say('W', "on\tmod\n");
    const std::string first = console.heard(8 + 7);
    CHECK_EQUAL(first.substr(8), "on\tmod\n");
    CHECK_EQUAL(first[0], 'W');
    CHECK_EQUAL(console.box->passedOn, 1U);
    const std::string longest(CompanionBox::mostToIt, 'f');
    console.say('F', longest);
    CHECK_EQUAL(console.heard(8 + longest.size()).substr(8), longest);
    CHECK_EQUAL(console.box->passedOn, 2U);
}

TEST(aMessageThatIsTooLongEndsTheConnection) {
    Console console;
    CHECK(console.connect());
    console.tell('R', std::string(CompanionBox::mostFromIt + 1, 'r'));
    CHECK(console.waitFor([&] { return console.box->state == State::Failed; }));
    CHECK_EQUAL(console.box->fromIt.number, 0U);
}

TEST(aCompanionThatEndedIsNotStartedAgain) {
    Console console;
    CHECK(console.connect());
    console.companion = Socket();
    CHECK(console.waitFor([&] { return console.box->state == State::Failed; }));
    for (int i = 0; i < 20; i++) {
        console.link.poll();
    }
    CHECK(!acceptFrom(console.elfLoader));
    /* Until the player switches it off and on again. */
    console.box->wish = Wish::No;
    console.link.poll();
    CHECK(console.box->state == State::Off);
    CHECK(!isThere(console.marker));
    CHECK(console.connect());
}

TEST(aMenuWithoutACompanionHasNoRowForIt) {
    CompanionBox box = {};
    box.wish = Wish::Yes;
    CompanionStart none{{}};
    CompanionLink link(Process(1), reinterpret_cast<uint64_t>(&box), none, "/nowhere/companion");
    link.poll();
    CHECK_EQUAL(box.isThere, 0U);
    CHECK(box.state == State::Off);
}
