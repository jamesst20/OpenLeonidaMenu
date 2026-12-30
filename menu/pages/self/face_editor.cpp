#include "self/face_editor.hpp"

#include "common/shapes.hpp"
#include "self/body_sliders.hpp"
#include "self/dresser.hpp"

using namespace ol;

namespace {

/* --- The shape of the head ------------------------------------------------------------------- */

enum class FacePart : uint8_t { HeadSize, LeftEarSize, RightEarSize, LeftEarAngle, RightEarAngle };
constexpr int32_t faceParts = static_cast<int32_t>(FacePart::RightEarAngle) + 1;

/* In percent, 0 for how the character is. */
struct Face {
    int32_t parts[faceParts] = {};

    constexpr int32_t &operator[](FacePart part) { return parts[static_cast<int32_t>(part)]; }
};

constexpr uint32_t none = 0;

struct PartShapes {
    FacePart part;
    uint32_t more;
    uint32_t less; /* `none` when it can only grow */
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table in the order of PartShapes
constexpr PartShapes partShapes[] = {
    {FacePart::HeadSize, 0x9c978205, 0xaf56d3b2},      {FacePart::LeftEarSize, 0x64ca147f, none},
    {FacePart::RightEarSize, 0x5e6e92d3, none},        {FacePart::LeftEarAngle, 0xd3eecd24, 0x82d6a3b7},
    {FacePart::RightEarAngle, 0xe9dd4978, 0xc57dc93e},
};
// NOLINTEND(modernize-use-designated-initializers)

constexpr bool isInOrder() {
    for (int32_t i = 0; i < count(partShapes); i++) {
        if (static_cast<int32_t>(partShapes[i].part) != i) {
            return false;
        }
    }
    return count(partShapes) == faceParts;
}
static_assert(isInOrder(), "one row for each part");

/* A shape that the menu raises to an amount, and later puts back. */
class RaisedShape {
  public:
    void apply(const BodyShapes &shapes, uint32_t name, float amount) {
        float now = 0.0F;
        if ((!isRaised_ && amount == 0.0F) || !shapes.get(name, now)) {
            return;
        }
        if (!isRaised_) {
            /* The amount can already be there from before the menu was started again. */
            normal_ = isSame(now, amount) ? 0.0F : now;
        } else if (!isSame(now, written_)) {
            normal_ = now; /* the game made the person again */
        }
        isRaised_ = amount != 0.0F;
        written_ = amount > normal_ ? amount : normal_;
        if (!isSame(now, written_)) {
            shapes.set(name, written_);
        }
    }

  private:
    static bool isSame(float a, float b) { return __builtin_fabsf(a - b) <= 0.001F; }

    float normal_ = 0.0F;
    float written_ = 0.0F;
    bool isRaised_ = false;
};

struct RaisedPart {
    RaisedShape more;
    RaisedShape less;
};

Face face;
RaisedPart raised[characterCount][faceParts];

void updateFace() {
    const int32_t character = playerCharacter();
    if (character == noCharacter) {
        return;
    }
    const BodyShapes shapes(Player::current());
    if (!shapes) {
        return;
    }
    for (int32_t i = 0; i < faceParts; i++) {
        const float amount = static_cast<float>(face.parts[i]) / 100.0F;
        RaisedPart &part = raised[character][i];
        part.more.apply(shapes, partShapes[i].more, amount > 0.0F ? amount : 0.0F);
        if (partShapes[i].less != none) {
            part.less.apply(shapes, partShapes[i].less, amount < 0.0F ? -amount : 0.0F);
        }
    }
}

/* --- Skin tone ------------------------------------------------------------------------------- */

/* The game treats it as a piece of clothing. */
constexpr auto skinSlot = ClothesSlot{textKeyOf("skintone")};

/* From light to dark. */
constexpr uint32_t skinTones[] = {
    0xc4c0f003, 0x1e7699ab, 0x574bef4a, 0x56db8af4, 0x486077ad, 0x664b68fc, 0x6a1c3404, 0x1767e5a2, 0x669a3f29,
    0x858bbf35, 0x33b0acdc, 0x1adc61c6, 0x5e17a7a8, 0x244dc378, 0xab93890a, 0xf8c4d64c, 0xde17cf3f, 0xab95e6bf,
    0x20410793, 0x55a08b23, 0x14e0819e, 0xd7c4b34f, 0xe7a02faa, 0x265af296, 0xd4e7cc0f, 0xaa2ca605, 0x066d3a12,
    0x69967828, 0x063b68f5, 0x1ce4d79a, 0x9975aab3, 0x6e06857a, 0xb0041d41, 0x6177ca19, 0xd69219c9, 0x26b475a8,
    0x3e960845, 0x4886671d, 0x09b9f270, 0xb3356f65, 0x9e7ab3e8, 0x3f39c350, 0xbf2eb974, 0x5d09c371, 0x0a38e216,
    0xa7d6308a, 0x989c4868, 0x98605114, 0x87fb33a1, 0x559b4bba, 0x18f8e46e, 0x61fc4ee3, 0x602a4e56, 0x4e81771e,
    0x65b08e8b, 0xaee419b2, 0xc132b33b, 0xa38b57b2, 0x7b11b8c3, 0xe209d9c3, 0x0a92ea5f, 0x4c937e3f, 0xfd01eee1,
    0xd4e75ef0, 0xf391ae93, 0xbeaa1b40, 0x0365c3f0, 0xc0f3bdd1, 0x5d7e846d, 0xcd9bf9a9, 0x23ad16b8, 0xda9a45cf,
    0xece4d668, 0xae6a496f, 0x6e32d0ba, 0x683598a5, 0x93d0e322, 0x41100a7b, 0x44d55285, 0x9f6b4ad7, 0x933fd304,
    0x688a3a96, 0x7a8f5689, 0xa856fdad, 0x213db6d1, 0xf9b17643, 0x2e2ae59f, 0x0f65872e, 0x9fbe2ea3, 0x79d13719,
    0xa775dac3, 0xe7f6d2ce, 0xb9e1ebfb, 0x7758edc8, 0x267a02f6, 0xc2dbd05c, 0x31062584, 0xf0b341a4, 0x1ff16834,
    0x18bea55f, 0xe50fec1a, 0xdd1181b1, 0x10db4714, 0xe3a7624d, 0xbb5648c1, 0x47b5a587, 0x490da77a, 0xd93b39bd,
    0xd89c3533, 0xe0932fa0, 0x5ae6bca3, 0x533e3fb7, 0x31645305, 0x131d4652, 0x7b2ff705, 0xdb09b58a, 0x83c31c3e,
    0x75213812, 0x0d051da4, 0x136482e0, 0x32d9771d, 0x6924e322, 0x8ffe3be2, 0x7fe10460, 0xca16960a, 0xe7178b07,
    0x991f0277, 0xcaa2ce66, 0x56af6bb5, 0xfcf0fc14, 0xef659e14, 0xf610c90e, 0xa5a83897,
};

constexpr IntRange toneRange = {.min = 1, .max = count(skinTones), .step = 1, .initial = 1};
int32_t tone = toneRange.initial;
uint32_t ownTones[characterCount]; /* before the first change, or 0 */

void showTone(uint32_t id) {
    for (int32_t i = 0; i < count(skinTones); i++) {
        if (skinTones[i] == id) {
            tone = i + 1;
        }
    }
}

/* The game does not always have every tone: then the nearest one it has. */
ClothesPiece nearestTone(int32_t index) {
    for (int32_t step = 0; step < count(skinTones); step++) {
        const int32_t neighbours[] = {index + step, index - step};
        for (const int32_t near : neighbours) {
            if (near >= 0 && near < count(skinTones)) {
                if (const ClothesPiece piece = pieceOf(skinTones[near])) {
                    return piece;
                }
            }
        }
    }
    return {};
}

/* While the game changes clothes it has no tone to tell for a moment, so only the first change asks for it. */
void wearTone() {
    const int32_t character = playerCharacter();
    const ClothesPiece piece = nearestTone(tone - 1);
    if (character != noCharacter && ownTones[character] == 0) {
        ownTones[character] = dresser.pieceIn(skinSlot).id;
    }
    if (character == noCharacter || ownTones[character] == 0 || !piece) {
        showProblem("The skin tone cannot be changed now.");
        return;
    }
    dresser.putOn(piece);
}

void wearOwnTone() {
    const int32_t character = playerCharacter();
    const ClothesPiece own = character == noCharacter ? ClothesPiece{} : pieceOf(ownTones[character]);
    if (own && dresser.pieceIn(skinSlot) != own) {
        dresser.putOn(own);
        showTone(own.id);
    }
}

/* --- The page -------------------------------------------------------------------------------- */

constexpr IntRange bothWays = {.min = -100, .max = 100, .step = 5, .initial = 0};
constexpr IntRange onlyMore = {.min = 0, .max = 100, .step = 5, .initial = 0};

struct Preset {
    const char *label = "";
    Face face;
};

// NOLINTBEGIN(modernize-use-designated-initializers): a table in the order of Preset and FacePart
constexpr Preset presets[] = {
    {"Big head", {{100, 0, 0, 0, 0}}},        {"Tiny head", {{-100, 0, 0, 0, 0}}},
    {"Elephant", {{50, 100, 100, 100, 100}}}, {"Mouse", {{-60, 100, 100, 100, 100}}},
    {"Pinned ears", {{0, 0, 0, -100, -100}}}, {"Lopsided", {{20, 100, 0, 100, -100}}},
};
// NOLINTEND(modernize-use-designated-initializers)

int32_t randomIn(const IntRange &range) {
    return range.min + (range.step * randomBelow(((range.max - range.min) / range.step) + 1));
}

void makeRandomFace() {
    for (int32_t i = 0; i < faceParts; i++) {
        face.parts[i] = randomIn(partShapes[i].less == none ? onlyMore : bothWays);
    }
}

constexpr Item slider(const char *label, FacePart part, const IntRange &range) {
    return Number(label, face[part], range, "%").needs(needs<shapeNeeds>);
}

template <int32_t index> constexpr Item presetItem() {
    return Action(presets[index].label, [] { face = presets[index].face; }).needs(needs<shapeNeeds>);
}

constexpr Item items[] = {
    Action("Random face", makeRandomFace).needs(needs<shapeNeeds>).about("Any head and ears; the skin stays"),
    Action("Reset face", [] { face = {}; })
        .needs(needs<shapeNeeds>)
        .about("Head and ears are normal again; the skin stays"),
    Section("Head"),
    slider("Head size", FacePart::HeadSize, bothWays),
    Section("Ears"),
    slider("Left ear size", FacePart::LeftEarSize, onlyMore),
    slider("Right ear size", FacePart::RightEarSize, onlyMore),
    slider("Left ear sticks out", FacePart::LeftEarAngle, bothWays),
    slider("Right ear sticks out", FacePart::RightEarAngle, bothWays),
    Section("Skin"),
    Number("Skin tone", tone, toneRange).onChange(wearTone).needs(needs<Clothes::needs>).about("From light to dark"),
    Action("My own skin tone", wearOwnTone)
        .needs(needs<Clothes::needs>)
        .about("The one you had before the first change"),
    Section("Presets"),
    presetItem<0>(),
    presetItem<1>(),
    presetItem<2>(),
    presetItem<3>(),
    presetItem<4>(),
    presetItem<5>(),
};

constexpr Setting settings[] = {
    {"face_head_size", face[FacePart::HeadSize], bothWays},
    {"face_left_ear_size", face[FacePart::LeftEarSize], onlyMore},
    {"face_right_ear_size", face[FacePart::RightEarSize], onlyMore},
    {"face_left_ear_angle", face[FacePart::LeftEarAngle], bothWays},
    {"face_right_ear_angle", face[FacePart::RightEarAngle], bothWays},
    {"own_skin_tones", ownTones},
};

void reset() {
    for (RaisedPart(&parts)[faceParts] : raised) {
        for (RaisedPart &part : parts) {
            part = {};
        }
    }
}

} // namespace

const Feature faceEditorFeature = {.settings = settings, .init = reset, .frame = updateFace};

const Page faceEditorPage = {
    .title = "Shape of the face",
    .items = items,
    .opened = [](const Page & /*page*/) { showTone(dresser.pieceIn(skinSlot).id); },
};
