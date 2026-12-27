#include "core/search.hpp"

#include "core/keyboard.hpp"
#include "ol/text.hpp"

namespace ol {

namespace {

constexpr int32_t mostRowsFound = 100; /* with the headings */
constexpr int32_t mostPages = 400;
constexpr int32_t mostLists = 64;

const Page *start; /* where the last search started */
char searched[(longestTyped * 3) + 1];
char title[sizeof searched + 8];

/* The pages with an `opened` function on the way to a row, from the outside in. They have to be opened again before the
 * row is used, as others fill the same rows. */
struct OpenedPages {
    static constexpr int32_t most = 3;

    const Page *pages[most] = {};

    [[nodiscard]] bool isEmpty() const { return !pages[0]; }

    /* Returns false when there is no room for one more. */
    bool add(const Page &page) {
        for (const Page *&place : pages) {
            if (!place) {
                place = &page;
                return true;
            }
        }
        return false;
    }

    void openAll() const {
        for (const Page *page : pages) {
            if (page) {
                page->opened(*page);
            }
        }
    }
};

struct Origin {
    const Page *page = nullptr;
    int32_t row = 0;
    OpenedPages opened;
};

Item found[mostRowsFound];
Origin origins[mostRowsFound]; /* of each row. A heading has no page */
char labels[mostRowsFound][64];

Texture pictureOf(const Item &item) {
    const Page *const page = origins[&item - found].page;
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

/* A page that has to be opened first may need more than its rows to work. */
bool canOpen(const Page &page) {
    return page.keepsRows || page.hasFixedRows;
}

/* Goes through a page and the ones below it. Long lists come last, so that they leave room for the other rows. */
class Finder {
  public:
    void visitAll(const Page &first) {
        OpenedPages opened;
        if (first.opened && canOpen(first)) {
            opened.add(first);
        }
        visit(first, opened);
        for (int32_t i = 0; i < listCount_; i++) {
            const Page &list = *lists_[i];
            forgetOpened();
            OpenedPages listOpened;
            listOpened.add(list);
            list.opened(list);
            visit(list, listOpened);
        }
    }

    [[nodiscard]] int32_t rows() const { return rows_; }

  private:
    /* Each list goes to the pages with an `opened` function again, as they have other rows then. */
    void forgetOpened() {
        int32_t kept = 0;
        for (int32_t i = 0; i < seenCount_; i++) {
            if (!seen_[i]->opened) {
                seen_[kept++] = seen_[i];
            }
        }
        seenCount_ = kept;
    }

    // NOLINTNEXTLINE(misc-no-recursion): it goes to each page once for a list
    void visit(const Page &page, const OpenedPages &opened) {
        if (!isNew(page)) {
            return;
        }
        addRowsOf(page, opened);
        for (const Item &item : page.items) {
            if (item.kind() == ItemKind::Submenu && item.isAvailable()) {
                visitBelow(item.page(), opened);
            }
        }
    }

    // NOLINTNEXTLINE(misc-no-recursion): as above
    void visitBelow(const Page &page, OpenedPages opened) {
        if (!page.opened) {
            visit(page, opened);
        } else if (!canOpen(page)) {
            return;
        } else if (page.keepsRows && opened.isEmpty()) {
            if (listCount_ < mostLists) {
                lists_[listCount_++] = &page;
            }
        } else if (opened.add(page)) {
            page.opened(page);
            visit(page, opened);
        }
    }

    void addRowsOf(const Page &page, const OpenedPages &opened) {
        bool hasHeading = &page == start;
        for (int32_t row = 0; row < page.items.size(); row++) {
            const Item &item = page.items[row];
            if (item.kind() == ItemKind::Section || !hasAllWords(item.label(), searched)) {
                continue;
            }
            constexpr int32_t mostAtOnce = 3; /* a heading, a row, and the note at the end */
            if (rows_ + mostAtOnce > mostRowsFound) {
                if (!isFull_) {
                    add(Info("There is more: add a word", nullptr), {});
                }
                isFull_ = true;
                return;
            }
            if (!hasHeading) {
                addHeading(page, opened);
                hasHeading = true;
            }
            add(item, {.page = &page, .row = row, .opened = opened});
        }
    }

    /* Several lists have groups with the same names. */
    void addHeading(const Page &page, const OpenedPages &opened) {
        TextWriter heading(labels[rows_]);
        if (const Page *const list = opened.pages[0]; list && list != &page && list != start) {
            heading.append(list->title, ": ");
        }
        heading.append(page.title);
        add(Section(heading.text()), {});
    }

    void add(const Item &item, const Origin &origin) {
        const bool isShared = !origin.opened.isEmpty();
        found[rows_] = isShared ? item.named(TextWriter(labels[rows_]).append(item.label()).text()) : item;
        origins[rows_++] = origin;
    }

    bool isNew(const Page &page) {
        for (int32_t i = 0; i < seenCount_; i++) {
            if (seen_[i] == &page) {
                return false;
            }
        }
        if (seenCount_ == mostPages) {
            return false;
        }
        seen_[seenCount_++] = &page;
        return true;
    }

    static inline const Page *seen_[mostPages];
    static inline const Page *lists_[mostLists];
    int32_t seenCount_ = 0;
    int32_t listCount_ = 0;
    bool isFull_ = false;
    int32_t rows_ = 0;
};

} // namespace

PageRow originOf(const Page &page, const Item &item) {
    if (&page != &results) {
        return {.page = &page, .item = &item};
    }
    const Origin &origin = origins[&item - found];
    if (!origin.page || !origin.page->items.contains(origin.row)) {
        return {.page = &page, .item = &item};
    }
    return {.page = origin.page, .item = &origin.page->items[origin.row]};
}

PageRow openOriginOf(const Page &page, const Item &item) {
    if (&page == &results) {
        origins[&item - found].opened.openAll();
    }
    return originOf(page, item);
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
    finder.visitAll(*start);
    if (finder.rows() == 0) {
        found[0] = Info("Nothing found", nullptr);
        origins[0] = {};
        results.items = {found, 1};
    } else {
        results.items = {found, finder.rows()};
    }
    return results;
}

} // namespace ol
