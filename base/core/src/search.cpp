#include "core/search.hpp"

#include "core/keyboard.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr int32_t mostRowsFound = 100; /* with the headings */
constexpr int32_t mostPages = 250;

const Page *start; /* where the last search started */
char searched[(longestTyped * 3) + 1];
char title[sizeof searched + 8];

Item found[mostRowsFound];
const Page *foundOn[mostRowsFound]; /* the page of each row, or nullptr */
int16_t foundAt[mostRowsFound];     /* and its place there, or -1 for a heading */
char labels[mostRowsFound][64];     /* of those on pages that share their texts with others */

Texture pictureOf(const Item &item) {
    const Page *const page = foundOn[&item - found];
    return page && page->picture ? page->picture(item) : Texture{};
}

Page results = {.title = title, .picture = pictureOf};

/* Takes one letter off a UTF-8 text, in lower case and without its accent. */
char nextLetter(const char *&text) {
    constexpr uint8_t accentedLetters = 0xC3; /* the first byte of those in European languages */
    constexpr char withoutAccents[] = "aaaaaaaceeeeiiiidnooooo ouuuuyty";
    const char letter = *text++;
    if (static_cast<uint8_t>(letter) == accentedLetters && *text != '\0') {
        return withoutAccents[static_cast<uint8_t>(*text++) & 0x1FU];
    }
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

/* Whether a text starts with a word, which ends at a space. */
bool startsWithWord(const char *text, const char *word) {
    while (*word != '\0' && *word != ' ') {
        if (*text == '\0' || nextLetter(text) != nextLetter(word)) {
            return false;
        }
    }
    return true;
}

bool hasWord(const char *text, const char *word) {
    for (; *text != '\0'; nextLetter(text)) {
        if (startsWithWord(text, word)) {
            return true;
        }
    }
    return false;
}

bool hasAllWords(const char *text, const char *words) {
    while (*words != '\0') {
        if (*words != ' ' && !hasWord(text, words)) {
            return false;
        }
        while (*words != '\0' && *words != ' ') {
            words++;
        }
        while (*words == ' ') {
            words++;
        }
    }
    return true;
}

/* Goes through a page and the ones below it. */
class Finder {
  public:
    void visit(const Page &page) {
        if (seenCount_ == mostPages || isSeen(page)) {
            return;
        }
        seen_[seenCount_++] = &page;
        addRowsOf(page);
        for (const Item &item : page.items) {
            if (item.kind() == ItemKind::Submenu && item.isAvailable()) {
                visitBelow(item.page());
            }
        }
    }

    [[nodiscard]] int32_t rows() const { return rows_; }

  private:
    /* A page that has to be opened first may need more than its rows to work. */
    void visitBelow(const Page &page) {
        if (page.opened && !page.keepsRows) {
            return;
        }
        if (page.opened) {
            page.opened(page);
        }
        visit(page);
    }

    void addRowsOf(const Page &page) {
        bool hasHeading = &page == start;
        for (int32_t row = 0; row < page.items.size(); row++) {
            const Item &item = page.items[row];
            if (item.kind() == ItemKind::Section || !hasAllWords(item.label(), searched)) {
                continue;
            }
            if (rows_ + 2 > mostRowsFound) {
                return;
            }
            if (!hasHeading) {
                add(Section(page.title), page, -1);
                hasHeading = true;
            }
            add(item, page, row);
        }
    }

    void add(const Item &item, const Page &page, int32_t row) {
        found[rows_] = page.keepsRows ? item.named(TextWriter(labels[rows_]).append(item.label()).text()) : item;
        foundAt[rows_] = static_cast<int16_t>(row);
        foundOn[rows_++] = &page;
    }

    [[nodiscard]] bool isSeen(const Page &page) const {
        for (int32_t i = 0; i < seenCount_; i++) {
            if (seen_[i] == &page) {
                return true;
            }
        }
        return false;
    }

    static inline const Page *seen_[mostPages];
    int32_t seenCount_ = 0;
    int32_t rows_ = 0;
};

} // namespace

PageRow originOf(const Page &page, const Item &item) {
    const int64_t row = &page == &results ? &item - found : -1;
    if (row < 0 || !foundOn[row] || !foundOn[row]->items.contains(foundAt[row])) {
        return {.page = &page, .item = &item};
    }
    return {.page = foundOn[row], .item = &foundOn[row]->items[foundAt[row]]};
}

PageRow openOriginOf(const Page &page, const Item &item) {
    const PageRow origin = originOf(page, item);
    if (origin.page != &page && origin.page->opened && origin.page->keepsRows) {
        origin.page->opened(*origin.page);
    }
    return origin;
}

const char *lastSearch() {
    return searched;
}

const Page &search(const Page &page, const char *text) {
    if (&page != &results) {
        start = &page;
    } else if (start->opened) {
        start->opened(*start); /* its rows may have changed since */
    }
    TextWriter(searched).append(text);
    TextWriter(title).append("Search: ", searched);
    Finder finder;
    finder.visit(*start);
    if (finder.rows() == 0) {
        found[0] = Info("Nothing found", nullptr);
        foundOn[0] = nullptr;
        results.items = {found, 1};
    } else {
        results.items = {found, finder.rows()};
    }
    return results;
}

} // namespace ol
