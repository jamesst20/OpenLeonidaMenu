#include "mods/mod_list.hpp"

using namespace ol;

namespace {

/* A part of a line, up to the next tab. */
struct Field {
    const char *text;
    size_t size;

    [[nodiscard]] bool is(const char *other) const { return size == textLength(other) && sameBytes(text, other, size); }
};

class ListLine {
  public:
    explicit ListLine(const char *text) : at_(text) {}

    /* Empty when there are no more. */
    Field next() {
        const Field field = {.text = at_, .size = lengthTo('\t')};
        at_ += field.size;
        at_ += *at_ == '\t' ? 1 : 0;
        return field;
    }

    [[nodiscard]] const char *nextLine() const {
        const char *const end = at_ + lengthTo('\n');
        return *end == '\n' ? end + 1 : end;
    }

  private:
    [[nodiscard]] size_t lengthTo(char last) const {
        size_t size = 0;
        while (at_[size] != '\0' && at_[size] != '\n' && at_[size] != last) {
            size++;
        }
        return size;
    }

    const char *at_;
};

template <size_t size> bool replace(char (&out)[size], const Field &field) {
    char text[size];
    copyText(text, size, field.text, field.size);
    const bool isOther = !sameText(out, text);
    copyText(out, text);
    return isOther;
}

bool replace(bool &out, bool value) {
    const bool isOther = out != value;
    out = value;
    return isOther;
}

char lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter + ('a' - 'A')) : letter;
}

/* Small and large ones are the same. */
bool sameLetters(const char *a, const char *b, size_t size) {
    for (size_t i = 0; i < size; i++) {
        if (lower(a[i]) != lower(b[i])) {
            return false;
        }
    }
    return true;
}

/* The next letter or digit, in lower case, or 0. */
char nextLetter(const char *&text) {
    while (*text != '\0') {
        const char letter = lower(*text++);
        if ((letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9')) {
            return letter;
        }
    }
    return '\0';
}

/* How many letters the first text has when the other one starts with all of them, or 0. */
int32_t sharedStart(const char *whole, const char *text) {
    int32_t size = 0;
    while (true) {
        const char letter = nextLetter(whole);
        if (letter == '\0') {
            return size;
        }
        if (letter != nextLetter(text)) {
            return 0;
        }
        size++;
    }
}

int32_t larger(int32_t a, int32_t b) {
    return a > b ? a : b;
}

} // namespace

Mod *ModList::withKey(const char *key, size_t size) {
    for (Mod &mod : mods_) {
        if (textLength(mod.key) == size && sameBytes(mod.key, key, size)) {
            return &mod;
        }
    }
    return nullptr;
}

bool ModList::read(const char *text) {
    int32_t count = 0;
    bool isChanged = false;
    for (const char *start = text; *start != '\0' && count < most;) {
        ListLine line(start);
        const Field state = line.next();
        const Field key = line.next();
        start = line.nextLine();
        if (key.size == 0 || key.size >= sizeof(Mod::key)) {
            continue;
        }
        if (count == mods_.size()) {
            mods_.add({});
            isChanged = true;
        }
        Mod &mod = mods_[count++];
        const bool isOther = replace(mod.key, key);
        const bool isOn = !state.is("off");
        const bool isSwitched = replace(mod.isOn, isOn);
        if (isOther || isSwitched) {
            mod.isWanted = isOn;
        }
        isChanged = isOther || isSwitched || isChanged;
        isChanged = replace(mod.isOnDrive, state.is("usb")) || isChanged;
        const Field name = line.next();
        isChanged = replace(mod.name, name.size > 0 ? name : key) || isChanged;
        isChanged = replace(mod.version, line.next()) || isChanged;
        isChanged = replace(mod.problem, line.next()) || isChanged;
        isChanged = replace(mod.modules, line.next()) || isChanged;
    }
    while (mods_.size() > count) {
        mods_.remove(mods_.size() - 1);
        isChanged = true;
    }
    return isChanged;
}

bool ModList::readWishes(const char *text) {
    bool isWished[most] = {};
    bool isChanged = false;
    for (const char *start = text; *start != '\0';) {
        ListLine line(start);
        const bool isOn = line.next().is("on");
        const Field key = line.next();
        start = line.nextLine();
        if (Mod *const mod = withKey(key.text, key.size)) {
            isWished[mod - mods_.begin()] = true;
            isChanged = replace(mod->isWanted, isOn) || isChanged;
        }
    }
    for (int32_t i = 0; i < mods_.size(); i++) {
        isChanged = (!isWished[i] && replace(mods_[i].isWanted, mods_[i].isOn)) || isChanged;
    }
    return isChanged;
}

void ModList::writeWishes(TextWriter &out) const {
    for (const Mod &mod : mods_) {
        if (mod.isWanted != mod.isOn) {
            out.append(mod.isWanted ? "on" : "off", '\t', mod.key, '\n');
        }
    }
}

int32_t ModList::find(const char *pageId, const char *pageTitle) const {
    constexpr int32_t least = 3; /* letters, or it could be any */
    int32_t found = -1;
    int32_t shared = least - 1;
    for (int32_t i = 0; i < mods_.size(); i++) {
        const char *const name = mods_[i].name;
        const int32_t letters = larger(larger(sharedStart(name, pageId), sharedStart(name, pageTitle)),
                                       larger(sharedStart(pageId, name), sharedStart(pageTitle, name)));
        if (letters > shared) {
            shared = letters;
            found = i;
        }
    }
    return found;
}

int32_t ModList::withModule(const char *file) const {
    for (int32_t i = 0; i < mods_.size(); i++) {
        for (const char *each = mods_[i].modules; *each != '\0';) {
            size_t size = 0;
            while (each[size] != '\0' && each[size] != ',') {
                size++;
            }
            if (size == textLength(file) && sameLetters(each, file, size)) {
                return i;
            }
            each += size + (each[size] == ',' ? 1 : 0);
        }
    }
    return -1;
}

Mod *ModList::named(const char *name) {
    for (Mod &mod : mods_) {
        if (sharedStart(name, mod.name) > 0 && sharedStart(mod.name, name) > 0) {
            return &mod;
        }
    }
    return nullptr;
}
