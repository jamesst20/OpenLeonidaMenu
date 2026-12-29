#include "self/lent_ties.hpp"

#include "self/self.hpp"

using namespace ol;

LentTies lentTies;

namespace {

enum class Style : uint32_t {
    Usual = textKeyOf("base"),
    OverShirt = 0xd9f54b42,
    UnderClosedJacket = 0xa5366f0e,
};

constexpr uint32_t closedJacket = textKeyOf("c_long_jacket"); /* a style of jackets */

struct Tie {
    uint32_t id;
    uint64_t model; /* who has it, in which outfit */
    uint32_t variant;
    Style withoutJacket;
};

constexpr uint64_t manager = hashOf("a_m_m_aa_corporate_formal_mixed_high_00");
constexpr uint64_t clerk = hashOf("s_m_x_aa_officeworkermid_00");

/* The styles are those that the game's own outfits use. The second kind of tie has none for a shirt alone. */
// NOLINTBEGIN(modernize-use-designated-initializers): a table in the order of Tie
constexpr Tie ties[] = {
    {0xc2919766, manager, textKeyOf("outfit_16"), Style::OverShirt},
    {0xad67515e, manager, textKeyOf("outfit_35"), Style::OverShirt},
    {0xb54c9cc9, manager, textKeyOf("outfit_02"), Style::OverShirt},
    {0x30e9ad6f, clerk, textKeyOf("outfit_05"), Style::OverShirt},
    {0x758db4b1, clerk, textKeyOf("outfit_06"), Style::OverShirt},
    {0x5f304f78, clerk, textKeyOf("outfit_09"), Style::OverShirt},
    {0x59c8054d, clerk, textKeyOf("outfit_26"), Style::Usual},
    {0xa062151c, manager, textKeyOf("outfit_25"), Style::Usual},
    {0x8e9a38e4, clerk, textKeyOf("outfit_12"), Style::Usual},
    {0x4b6ea218, manager, textKeyOf("outfit_10"), Style::Usual},
    {0x460ae0e1, manager, textKeyOf("outfit_12"), Style::Usual},
    {0xa32feb54, clerk, textKeyOf("outfit_10"), Style::Usual},
    {0xa653f3fd, clerk, textKeyOf("outfit_22"), Style::Usual},
};
// NOLINTEND(modernize-use-designated-initializers)
static_assert(count(ties) == LentTies::count);

constexpr const char *tieNames[] = {
    "None",          "Navy, checked", "Black",  "Purple", "Orange, checked", "Burgundy, striped",
    "Grey, striped", "Dark red",      "Navy 1", "Navy 2", "Pink, striped",   "Black, patterned",
    "Grey",          "Charcoal",      nullptr,
};
static_assert(count(tieNames) == count(ties) + 2, "one name for each tie");

bool wears(const Person &person, uint32_t tie) {
    static ClothesPiece room[mostClothesOnPerson];
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const ClothesPiece &piece : person.clothes().pieces(room)) {
        if (piece.id == tie) {
            return true;
        }
    }
    return false;
}

} // namespace

Names LentTies::names() {
    return tieNames;
}

int32_t LentTies::numberOf(const ClothesPiece &piece) {
    int32_t number = 0;
    for (const Tie &tie : ties) {
        number++;
        if (tie.id == piece.id) {
            return number;
        }
    }
    return 0;
}

ClothesPiece LentTies::at(int32_t number) {
    return {.id = List<const Tie>(ties)[number - 1].id, .slot = ClothesSlot::Neckwear, .madeFor = MadeFor::Men};
}

ClothesPiece LentTies::fitted(const ClothesPiece &tie, const ClothesPiece &jacket) {
    Style style = List<const Tie>(ties)[numberOf(tie) - 1].withoutJacket;
    if (jacket) {
        style = jacket.style == closedJacket ? Style::UnderClosedJacket : Style::Usual;
    }
    ClothesPiece piece = tie;
    piece.style = static_cast<uint32_t>(style);
    return piece;
}

LentTies::Answer LentTies::borrow(const ClothesPiece &tie) {
    constexpr uint32_t mostLoadFrames = 300;
    const int32_t index = numberOf(tie) - 1;
    const Tie &wanted = List<const Tie>(ties)[index];
    Loan &loan = List<Loan>(loans_)[index];
    if (!loan.outfit) {
        /* Without this variant, the game would load another one, which has no tie. */
        if (Outfit::exists(wanted.model, wanted.variant)) {
            loan = {.outfit = Outfit::startLoading(wanted.model, wanted.variant), .start = frameNumber(), .wearer = {}};
        }
        if (!loan.outfit) {
            showProblem("The game does not have this one.");
            return Answer::Failed;
        }
    }
    if (loan.outfit.isLoaded()) {
        return Answer::Ready;
    }
    if (frameNumber() - loan.start < mostLoadFrames) {
        return Answer::Wait;
    }
    giveBack(loan);
    showProblem("It did not load. Try again.");
    return Answer::Failed;
}

void LentTies::returnUnused() {
    const Player player = Player::current();
    const Person own = ownBody();
    int32_t index = 0;
    for (Loan &loan : loans_) {
        const uint32_t tie = ties[index++].id;
        if (!loan.outfit) {
            continue;
        }
        if (wears(player, tie)) {
            loan.wearer = Person(player.handle());
        } else if (loan.wearer && wears(loan.wearer, tie)) {
            continue; /* the other character may still be around with it */
        } else if (wears(own, tie)) {
            loan.wearer = own;
        } else {
            giveBack(loan);
        }
    }
}

bool LentTies::takeBack() const {
    int32_t index = 0;
    for (const Loan &loan : loans_) {
        const uint32_t tie = ties[index++].id;
        if (loan.outfit && loan.wearer && wears(loan.wearer, tie)) {
            return loan.wearer.clothes().takeOff(ClothesSlot::Neckwear); /* the game changes one person at a time */
        }
    }
    return false;
}

bool LentTies::isAnyLent() const {
    // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
    for (const Loan &loan : loans_) {
        if (loan.outfit) {
            return true;
        }
    }
    return false;
}

void LentTies::giveBack(Loan &loan) {
    loan.outfit.release();
    loan = {};
}
