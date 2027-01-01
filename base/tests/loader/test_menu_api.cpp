#include "check.hpp"
#include "core/trace_box.hpp"
#include "http_client.hpp"

#include "ol_loader/menu_api.hpp"

#include <algorithm>
#include <memory>
#include <utility>

using namespace ol;
using namespace ol::loader;

namespace {

/* What the core does: it answers with the call it got, unless the game is in its pause menu. */
class Core {
  public:
    explicit Core(std::chrono::milliseconds patience = MenuApi::usualPatience) {
        box->isAllowed = 1;
        api = std::make_unique<MenuApi>(Process(1), reinterpret_cast<uint64_t>(box.get()), 0, patience);
        api->passTraceFrom(reinterpret_cast<uint64_t>(traces.get()));
        api->poll();
    }

    void poll() {
        api->poll();
        if (isPaused || box->asked == box->answered || box->request.number != box->asked) {
            return;
        }
        last = box->request;
        calls++;
        const std::string text = "{\"call\":" + std::to_string(static_cast<uint32_t>(last.call)) + "}";
        std::ranges::copy(text, box->answer);
        box->length = static_cast<uint32_t>(text.size());
        box->status = 200;
        box->answered = uint32_t{box->asked};
    }

    void tell(const std::string &name, const std::string &json) {
        ApiBox::Event &event = box->events[box->eventsWritten % ApiBox::eventCount];
        event = {};
        std::ranges::copy(name, event.name);
        std::ranges::copy(json, event.json);
        box->eventsWritten = box->eventsWritten + 1;
    }

    std::string post(const std::string &path, const std::string &json) {
        HttpClient client(api->port());
        client.send("POST " + path + " HTTP/1.1\r\nContent-Length: " + std::to_string(json.size()) + "\r\n\r\n" + json);
        return client.received(*this);
    }

    std::string get(const std::string &target) {
        HttpClient client(api->port());
        client.get(target);
        return client.received(*this);
    }

    std::unique_ptr<ApiBox> box = std::make_unique<ApiBox>();
    std::unique_ptr<TraceBox> traces = std::make_unique<TraceBox>(); /* a block of its own, as in the shared block */
    std::unique_ptr<MenuApi> api;
    ApiBox::Request last = {};
    int32_t calls = 0;
    bool isPaused = false;
};

bool has(const std::string &text, const std::string &part) {
    return text.find(part) != std::string::npos;
}

} // namespace

TEST(isClosedUntilThePlayerAllowsIt) {
    Core core;
    CHECK(core.api->port() != 0);
    core.box->isAllowed = 0;
    core.poll();
    CHECK_EQUAL(core.api->port(), 0);
    core.box->isAllowed = 1;
    core.poll();
    CHECK(core.api->port() != 0);
}

TEST(tellsWhichMenuItIs) {
    Core core;
    core.box->isInGame = 1;
    core.box->gameFrames = 120;
    core.box->menuFrames = 119;
    const std::string text = core.get("/v1/info");
    CHECK(has(text, "Content-Type: application/json\r\n"));
    CHECK(has(text, R"({"api":1,"menu":")"));
    CHECK(has(text, R"("inGame":true,"frames":{"game":120,"menu":119}})"));
    CHECK(core.get("/v1/other").starts_with("HTTP/1.1 404 "));
    CHECK(core.post("/v1/info", "").starts_with("HTTP/1.1 405 "));
    CHECK_EQUAL(core.calls, 0);
}

TEST(passesRequestsOnToTheCore) {
    Core core;
    CHECK(core.get("/v1/page?path=self%2Fbody").ends_with(R"({"call":5})"));
    CHECK_EQUAL(std::string(core.last.path), "self/body");
    core.post("/v1/set", R"({"path":"self","row":"god_mode","value":true})");
    CHECK(core.last.call == ApiBox::Call::Set);
    CHECK_EQUAL(std::string(core.last.row), "god_mode");
    CHECK(core.last.kind == ApiBox::Value::Switch);
    core.post("/v1/set", R"({"path":"self","row":"health","value":12.5})");
    CHECK(core.last.kind == ApiBox::Value::Number);
    CHECK_EQUAL(core.last.value, 12.5);
    core.post("/v1/set", R"({"path":"lights","row":"lamp","value":"#1e5BFF"})");
    CHECK(core.last.kind == ApiBox::Value::Color);
    CHECK_EQUAL(core.last.value, double{0x1E5BFF});
    core.post("/v1/set", R"({"path":"lights","row":"lamp","value":"none"})");
    CHECK_EQUAL(core.last.value, double{noColor});
    core.post("/v1/menu/button", R"({"button":"cross"})");
    CHECK_EQUAL(std::string(core.last.button), "cross");
    core.post("/v1/menu/open", "");
    CHECK(core.last.call == ApiBox::Call::Open);
    core.post("/v1/teleport", R"({"x":1,"y":-2.5})");
    CHECK_EQUAL(core.last.hasHeight, 0U);
    CHECK_EQUAL(core.last.y, -2.5F);
    core.post("/v1/teleport", R"({"x":1,"y":2,"z":3})");
    CHECK_EQUAL(core.last.hasHeight, 1U);
    core.post("/v1/press", R"({"row":"clear"})");
    CHECK_EQUAL(core.last.saysYes, 0U);
    core.post("/v1/press", R"({"row":"clear","yes":true})");
    CHECK_EQUAL(core.last.saysYes, 1U);
    core.post("/v1/press", R"({"row":"clear","yes":false})");
    CHECK_EQUAL(core.last.saysYes, 0U);
    core.post("/v1/set", R"({"row":"lamp","value":true,"yes":true})");
    CHECK_EQUAL(core.last.saysYes, 1U);
    CHECK_EQUAL(core.calls, 13);
}

TEST(passesOnWhatChangesTheShortcuts) {
    Core core;
    core.post("/v1/shortcuts/add", R"({"list":"wheel","path":"self","row":"god_mode","place":2})");
    CHECK(core.last.call == ApiBox::Call::Add);
    CHECK_EQUAL(std::string(core.last.list), "wheel");
    CHECK_EQUAL(core.last.hasPlace, 1U);
    CHECK_EQUAL(core.last.place, 2);
    CHECK_EQUAL(core.last.wheelPage, 0U);
    core.post("/v1/shortcuts/add", R"({"list":"wheel","path":"self","row":"god_mode","wheelPage":3})");
    CHECK_EQUAL(core.last.hasPlace, 0U);
    CHECK_EQUAL(core.last.wheelPage, 3U);
    core.post("/v1/shortcuts/remove", R"({"list":"hotkeys","button":"up"})");
    CHECK(core.last.call == ApiBox::Call::Remove);
    CHECK_EQUAL(std::string(core.last.button), "up");
    core.get("/v1/shortcuts");
    CHECK(core.last.call == ApiBox::Call::Shortcuts);
    CHECK_EQUAL(core.calls, 4);
}

TEST(asksForAPictureByItsName) {
    Core core;
    CHECK(core.get("/v1/picture?name=0xfedcba9876543210").starts_with("HTTP/1.1 500 ")); /* no picture came */
    CHECK_EQUAL(core.last.picture, 0xfedcba9876543210U);
    for (const char *name :
         {"", "?name=", "?name=0x", "?name=12", "?name=0x12g", "?name=0x0", "?name=0x11112222333344445"}) {
        CHECK(core.get(std::string("/v1/picture") + name).starts_with("HTTP/1.1 400 "));
    }
}

TEST(refusesARequestThatIsNotComplete) {
    Core core;
    const std::string tooLong(300, 'a');
    const std::pair<const char *, std::string> wrong[] = {
        {"/v1/set", R"({"path":"self","row":"god_mode"})"},
        {"/v1/set", R"({"path":"self","value":1})"},
        {"/v1/set", R"({"path":"self","row":"a","value":"1"})"},
        {"/v1/set", R"({"path":"self","row":"a","value":"#12345"})"},
        {"/v1/set", R"({"path":"self","row":"a","value":"1E5BFF"})"},
        {"/v1/set", R"({"path":1,"row":"a","value":1})"},
        {"/v1/set", "path=self"},
        {"/v1/press", "{}"},
        {"/v1/press", R"({"row":"a","path":")" + tooLong + "\"}"},
        {"/v1/press", R"({"row":"a","yes":"true"})"},
        {"/v1/menu/button", "{}"},
        {"/v1/shortcuts/add", R"({"path":"self","row":"a"})"},
        {"/v1/shortcuts/add", R"({"list":"wheel","row":"a","place":-1})"},
        {"/v1/shortcuts/add", R"({"list":"wheel","row":"a","place":"1"})"},
        {"/v1/shortcuts/add", R"({"list":"wheel","row":"a","wheelPage":0})"},
        {"/v1/shortcuts/add", R"({"list":"wheel","row":"a","wheelPage":"2"})"},
        {"/v1/shortcuts/remove", R"({"list":"wheel"})"},
        {"/v1/teleport", R"({"x":1})"},
        {"/v1/teleport", R"({"x":1,"y":1e9})"},
    };
    for (const auto &[path, json] : wrong) {
        CHECK(core.post(path, json).starts_with("HTTP/1.1 400 "));
    }
    CHECK_EQUAL(core.calls, 0);
}

TEST(givesUpWhenTheGameDoesNotAnswer) {
    Core core(std::chrono::milliseconds{3});
    core.isPaused = true;
    CHECK(core.post("/v1/press", R"({"row":"a"})").starts_with("HTTP/1.1 503 "));
    core.isPaused = false;
    core.poll();
    CHECK_EQUAL(core.calls, 0); /* not later either */
    CHECK(core.post("/v1/press", R"({"row":"b"})").starts_with("HTTP/1.1 200 "));
    CHECK_EQUAL(core.calls, 1);
}

TEST(tellsListenersHowTheMenuLooksAndWhatChanges) {
    Core core;
    HttpClient stream(core.api->port());
    stream.get("/v1/events");
    CHECK(stream.received(core).ends_with("event: menu\ndata: {\"call\":1}\n\n"));
    CHECK_EQUAL(uint32_t{core.box->listeners}, 1U);
    core.tell("value", R"({"row":"a"})");
    core.tell("menu", "");
    core.tell("value", R"({"row":"b"})");
    CHECK(stream.received(core).ends_with("event: value\ndata: {\"row\":\"a\"}\n\n"
                                          "event: menu\ndata: {\"call\":1}\n\n"
                                          "event: value\ndata: {\"row\":\"b\"}\n\n"));
    CHECK_EQUAL(uint32_t{core.box->eventsRead}, 3U);
}

TEST(passesOnWhatTheMenuChangedInTheGame) {
    using Kind = TraceBox::Kind;
    Core core;
    CHECK(has(core.get("/v1/info"), R"(,"trace":2,"inGame":)"));
    TraceBox &trace = *core.traces;
    trace.records[0] = {.kind = Kind::Write, .address = 0x99, .size = 1, .times = 1}; /* before anybody listened */
    trace.written = 1;
    HttpClient stream(core.api->port());
    stream.get("/v1/events");
    stream.received(core);

    trace.records[1] = {.kind = Kind::Write,
                        .frame = 7,
                        .address = 0x1123f3d280,
                        .from = 0xabc,
                        .size = 4,
                        .times = 1,
                        .before = {1, 2, 3, 4},
                        .after = {0xff, 0, 0, 0x10}};
    trace.records[2] = {
        .kind = Kind::Refused, .frame = 8, .address = 0x20, .from = 0xabd, .size = 2, .times = 4, .after = {9, 8}};
    trace.records[3] = {.kind = Kind::Native,
                        .frame = 9,
                        .address = 0x400010,
                        .from = 0xdef,
                        .size = 1,
                        .times = 2,
                        .before = {5},
                        .after = {1}};
    trace.written = 4;
    CHECK(stream.received(core).ends_with(
        "event: trace\ndata: {\"kind\":\"write\",\"frame\":7,\"address\":\"0x1123f3d280\",\"from\":\"0xabc\","
        "\"size\":4,\"times\":1,\"before\":\"01020304\",\"after\":\"ff000010\"}\n\n"
        "event: trace\ndata: {\"kind\":\"refused\",\"frame\":8,\"address\":\"0x20\",\"from\":\"0xabd\","
        "\"size\":2,\"times\":4,\"before\":\"\",\"after\":\"0908\"}\n\n"
        "event: trace\ndata: {\"kind\":\"native\",\"frame\":9,\"address\":\"0x400010\",\"from\":\"0xdef\","
        "\"size\":1,\"times\":2,\"before\":\"0500000000000000\",\"after\":\"01000000000000000000000000000000\"}\n\n"));

    trace.missed = 3;
    CHECK(stream.received(core).ends_with("event: trace\ndata: {\"kind\":\"missed\",\"times\":3}\n\n"));

    /* Ten were written over, and the core may be at the eleventh. */
    trace.written = 4 + TraceBox::recordCount + 10;
    CHECK(has(stream.received(core), "event: trace\ndata: {\"kind\":\"lost\",\"times\":11}\n\n"));
}

TEST(tellsTheCoreWhenNobodyListensAnyMore) {
    Core core;
    {
        HttpClient stream(core.api->port());
        stream.get("/v1/events");
        stream.received(core);
    }
    for (int32_t i = 0; i < 5; i++) {
        usleep(1000);
        core.poll();
    }
    CHECK_EQUAL(uint32_t{core.box->listeners}, 0U);
}
