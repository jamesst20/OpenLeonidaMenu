#pragma once

#include "fake_gfx.hpp"
#include "game.hpp"

#include "ol/gfx.hpp"
#include "ol/ol.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <map>
#include <string>
#include <vector>

/*
 * Keeps what is drawn on the shapes in the HUD, with all numbers, and what is visible:
 *
 *     test::start();
 *     FakeDrawing::use();
 *     test::frames(3);
 *     FakeDrawing::fills(0xFFFFFF);
 */
class FakeDrawing {
  public:
    struct Call {
        std::string name;
        std::vector<double> numbers;
    };

    struct Letters {
        std::string text;
        ol::Box box;
    };

    static void use() {
        calls.clear();
        hidden.clear();
        invokeMember = keep<InvokeMember>(ol::addresses::gfxInvokeMember, onInvoke);
        setMember = keep<SetMember>(ol::addresses::gfxSetMember, onSet);
        ol::gfx::init();
    }

    /* What the feature has put behind the menu, or 0 while it is not seen. */
    static uint64_t layer() {
        const std::vector<uint64_t> &all = ol::fakeGfx.objects[0].children;
        const uint64_t behindMenu = all.empty() ? 0 : all.front();
        const uint64_t last = behindMenu != 0 && !ol::fakeGfx.objects[behindMenu].children.empty()
                                  ? ol::fakeGfx.objects[behindMenu].children.back()
                                  : 0;
        return last != 0 && !hidden[last] ? last : 0;
    }

    static std::vector<Letters> texts() {
        std::vector<Letters> all;
        for (const uint64_t child : ol::fakeGfx.objects[layer()].children) {
            const ol::FakeObject &object = ol::fakeGfx.objects[child];
            if (layer() != 0 && !hidden[child] && !object.html.empty()) {
                all.push_back(lettersOf(object));
            }
        }
        return all;
    }

    static bool shows(const std::string &text) {
        return std::ranges::any_of(texts(), [&](const Letters &one) { return one.text == text; });
    }

    /* All calls on its shapes, from back to front. */
    static std::vector<Call> drawn() {
        std::vector<Call> all;
        if (layer() != 0) {
            for (const uint64_t child : ol::fakeGfx.objects[layer()].children) {
                std::ranges::copy(calls[child], std::back_inserter(all));
            }
        }
        return all;
    }

    /* How often it fills something with a colour that nothing is seen through. */
    static int32_t fills(uint32_t color) {
        return static_cast<int32_t>(std::ranges::count_if(drawn(), [color](const Call &call) {
            return call.name == "beginFill" && call.numbers[0] == color && call.numbers[1] == 1.0;
        }));
    }

    /* From the left to the right of the gradient that it fills something with, or none. */
    static std::vector<uint32_t> ringColours() {
        std::vector<uint32_t> found;
        for (const Call &call : drawn()) {
            if (call.name != "beginGradientFill") {
                continue;
            }
            for (const Call &change : calls[static_cast<uint64_t>(call.numbers[1])]) {
                if (change.name == "splice") { /* where, how many, and both of them */
                    found = {static_cast<uint32_t>(change.numbers[2]), static_cast<uint32_t>(change.numbers[3])};
                }
            }
        }
        return found;
    }

    /* The width of the last round box in such a colour. */
    static float widthOf(uint32_t color) {
        float width = 0.0F;
        bool isWanted = false;
        for (const Call &call : drawn()) {
            if (call.name == "beginFill") {
                isWanted = call.numbers[0] == color && call.numbers[1] == 1.0;
            } else if (call.name == "drawRoundRect" && isWanted) {
                width = static_cast<float>(call.numbers[2]);
            }
        }
        return width;
    }

    /* Around everything in it. */
    static ol::Box extent() {
        ol::Box all = {.x = ol::stageWidth, .y = ol::stageHeight};
        float right = 0.0F;
        float bottom = 0.0F;
        const auto include = [&](const ol::Box &box) {
            all.x = std::min(all.x, box.x);
            all.y = std::min(all.y, box.y);
            right = std::max(right, box.right());
            bottom = std::max(bottom, box.bottom());
        };
        for (const Call &call : drawn()) {
            const std::vector<double> &n = call.numbers;
            const auto at = [&n](size_t place) { return static_cast<float>(n[place]); };
            if (call.name == "moveTo" || call.name == "lineTo") {
                include({.x = at(0), .y = at(1)});
            } else if (call.name == "drawRoundRect" || call.name == "drawEllipse") {
                include({.x = at(0), .y = at(1), .width = at(2), .height = at(3)});
            }
        }
        for (const Letters &one : texts()) {
            include(one.box);
        }
        all.width = right - all.x;
        all.height = bottom - all.y;
        return all;
    }

  private:
    using Value = ol::gfx::Value;
    using InvokeMember = uint8_t (*)(void *, uint64_t, Value *, const char *, Value *, uint32_t);
    using SetMember = uint8_t (*)(void *, uint64_t, const char *, Value *, uint32_t, uint32_t);

    template <typename Function> static Function keep(ol::AddressId id, Function next) {
        auto *const before = reinterpret_cast<Function>(ol::test::game.host.offsets[id.index]);
        ol::test::put(id, next);
        return before;
    }

    static uint8_t onInvoke(void *context, uint64_t object, Value *result, const char *name, Value *args,
                            uint32_t count) {
        if (std::string(name) == "clear") {
            calls[object].clear();
        } else {
            Call call = {.name = name, .numbers = {}};
            for (uint32_t i = 0; i < count; i++) {
                const bool isNumber = args[i].type == Value::Type::Number;
                call.numbers.push_back(isNumber ? __builtin_bit_cast(double, args[i].data)
                                                : static_cast<double>(args[i].data)); /* the number of an object */
            }
            calls[object].push_back(std::move(call));
        }
        return invokeMember(context, object, result, name, args, count);
    }

    static uint8_t onSet(void *context, uint64_t object, const char *name, Value *value, uint32_t a, uint32_t b) {
        if (std::string(name) == "visible") {
            hidden[object] = value->data == 0;
        }
        return setMember(context, object, name, value, a, b);
    }

    /* Letters are about as wide as in the font of the menu. */
    static Letters lettersOf(const ol::FakeObject &object) {
        constexpr float letterWidth = 0.42F; /* for its size, like the height and the place of its top */
        constexpr float letterHeight = 0.7F;
        constexpr float letterTop = 0.375F;
        const std::string &html = object.html;
        const size_t start = html.find('>', html.find("<font")) + 1;
        const std::string text = html.substr(start, html.find('<', start) - start);
        const auto size = static_cast<float>(std::atoi(html.c_str() + html.find("size=\"") + 6));
        const float width = static_cast<float>(text.size()) * size * letterWidth;
        const auto numberOf = [&](const char *name) { return static_cast<float>(object.numbers.at(name)); };
        const float room = numberOf("width") - width;
        float left = html.find("\"right\"") != std::string::npos ? room : 0.0F;
        left = html.find("\"center\"") != std::string::npos ? room * 0.5F : left;
        return {
            .text = text,
            .box =
                {
                    .x = numberOf("x") + left,
                    .y = numberOf("y") + (size * letterTop),
                    .width = width,
                    .height = size * letterHeight,
                },
        };
    }

    static inline std::map<uint64_t, std::vector<Call>> calls;
    static inline std::map<uint64_t, bool> hidden;
    static inline InvokeMember invokeMember;
    static inline SetMember setMember;
};
