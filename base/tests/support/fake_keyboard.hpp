#pragma once

#include "game.hpp"

#include <cstring>
#include <string>

/* The console's keyboard. */

namespace ol::fake {

class Keyboard {
  public:
    static void use() {
        state_ = -1;
        busy_ = 0;
        screen_ = 0;
        opened = 0;
        test::put(addresses::keyboardOpen, open);
        test::put(addresses::keyboardState, &state_);
        test::put(addresses::keyboardBusy, &busy_);
        test::put(addresses::keyboardText, text_);
        test::put(addresses::systemScreen, &screen_);
    }

    /* The player confirms a text, which is there one frame later. */
    static void confirm(const char *text) {
        state_ = 1;
        busy_ = 1;
        test::frame();
        std::strcpy(text_, text);
        busy_ = 0;
        test::frame();
        test::frame();
    }

    static void cancel() {
        state_ = 2;
        test::frame();
        test::frame();
    }

    static void showSystemScreen(bool isShown) { screen_ = isShown ? 1 : 0; }

    static inline int32_t opened;
    static inline std::u16string title;
    static inline std::u16string start;

  private:
    struct Request {
        int32_t kind;
        int32_t user;
        const char16_t *title;
        uint64_t reserved;
        const char16_t *start;
        int32_t mostLetters;
    };

    static void open(const Request *request) {
        opened++;
        title = request->title;
        start = request->start;
        state_ = 0;
    }

    static inline int32_t state_;
    static inline uint8_t busy_;
    static inline uint8_t screen_;
    static inline char text_[0x800];
};

} // namespace ol::fake
