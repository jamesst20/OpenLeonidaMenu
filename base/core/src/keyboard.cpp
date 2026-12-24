#include "core/keyboard.hpp"

#include "ol/text.hpp"

namespace ol {

namespace {

/* What the game says about its keyboard. It is something else before the first use. */
enum class KeyboardState : int32_t { Open = 0, Confirmed = 1 };

/* How the game wants a text. */
class WideText {
  public:
    void set(const char *text) {
        int32_t length = 0;
        while (*text != '\0' && length < longestTyped) {
            letters_[length++] = next(text);
        }
        letters_[length] = u'\0';
    }

    [[nodiscard]] const char16_t *letters() const { return letters_; }

  private:
    /* Takes one letter off a UTF-8 text. */
    static char16_t next(const char *&text) {
        const auto first = static_cast<uint8_t>(*text++);
        if (first < 0x80) {
            return first;
        }
        uint32_t letter = first < 0xE0 ? first & 0x1FU : first & 0x0FU;
        while ((static_cast<uint8_t>(*text) & 0xC0U) == 0x80) {
            letter = (letter << 6U) | (static_cast<uint8_t>(*text++) & 0x3FU);
        }
        return static_cast<char16_t>(letter);
    }

    char16_t letters_[longestTyped + 1];
};

/* What the game needs to open it. */
struct KeyboardRequest {
    int32_t kind = 0;  /* for any text */
    int32_t user = -1; /* the one who plays */
    const char16_t *title = nullptr;
    uint64_t reserved = 0;
    const char16_t *start = nullptr;
    int32_t mostLetters = longestTyped;
    int32_t language = -1; /* the console's */
    int32_t reserved2[2] = {-1, 2};
};

static_assert(sizeof(KeyboardRequest) == 0x30, "requests for the keyboard must match the game");

/* The console reads these while the keyboard is open. */
WideText titleText;
WideText startText;
void (*whenDone)(const char *text); /* nullptr while the keyboard is closed */

KeyboardState state() {
    return static_cast<KeyboardState>(addresses::keyboardState.variable<int32_t>());
}

} // namespace

void resetKeyboard() {
    whenDone = nullptr;
}

bool isTyping() {
    return whenDone != nullptr;
}

bool typeText(const char *title, const char *start, void (*done)(const char *text)) {
    if (!done || isTyping() || !areKnown(needs<typingNeeds>) || state() == KeyboardState::Open ||
        addresses::systemScreen.variable<uint8_t>() != 0) {
        return false;
    }
    titleText.set(title);
    startText.set(start);
    const KeyboardRequest request = {.title = titleText.letters(), .start = startText.letters()};
    addresses::keyboardOpen.function<void(const KeyboardRequest *)>()(&request);
    if (state() != KeyboardState::Open) {
        return false;
    }
    whenDone = done;
    return true;
}

void updateKeyboard() {
    if (!isTyping() || state() == KeyboardState::Open || addresses::keyboardBusy.variable<uint8_t>() != 0) {
        return;
    }
    void (*const done)(const char *text) = whenDone;
    whenDone = nullptr;
    if (state() == KeyboardState::Confirmed) {
        constexpr int32_t mostBytes = 3; /* of a letter */
        char text[(longestTyped * mostBytes) + 1];
        TextWriter(text).append(reinterpret_cast<const char *>(addresses::keyboardText.get()));
        done(text);
    }
}

} // namespace ol
