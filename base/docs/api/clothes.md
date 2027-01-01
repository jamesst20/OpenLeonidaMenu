# Clothes

`clothes.hpp`, `outfit.hpp`, `disguise.hpp`

`Clothes` is what somebody wears, piece by piece: garments, hair, make-up and tattoos. Get it with `person.clothes()`.
This puts another hat on the player:

```cpp
void changeHat() {
    static ClothesPiece room[mostClothesInSlot];
    const Clothes clothes = Player::current().clothes();
    const ClothesPiece worn = clothes.pieceIn(ClothesSlot::Hats);
    for (const ClothesPiece &hat : clothesFor(ClothesSlot::Hats, clothes.madeFor(), room)) {
        if (hat != worn) {
            clothes.putOn(hat);
            return;
        }
    }
}

constexpr Item items[] = {
    Action("Another hat", changeHat).needs(needs<Clothes::needs>),
    Action("No hat", [] { Player::current().clothes().takeOff(ClothesSlot::Hats); }).needs(needs<Clothes::needs>),
};
```

| | |
|---|---|
| `pieceIn(slot)`, `pieces(room)` | what they wear |
| `putOn(piece)`, `takeOff(slot)`, `change(putOn, takeOff)` | |
| `madeFor()` | whether they wear clothes for men or for women |
| `isDressed()` | whether they wear enough to go out |
| `isCoveredBy(piece)` | whether a piece would cover them, alone or over what they wear |
| `Clothes::isChanging()` | a change takes some frames, and there is one at a time |

When the game refuses a piece, what they wore in its place stays on. Whoever is dressed stays dressed: when a change would
leave them without, they get something simple from the shops too, and when there is nothing for them it does not happen.

Some pieces do not go together, and the game takes one of them off without a word. A motocross protector goes with nothing
but other motocross clothes, for example. So the new piece stays, what does not go with it is worn in another way or makes
room, and what is missing then comes from the shops: here a motocross shirt, trousers and boots. A necklace or another
accessory that does not go with the clothes is refused instead. With `keepDressed` off, all of this is up to the game.

`clothesFor` and `tattoosFor` list what there is. They go through all items of the game, so call them when a page opens
or the user presses something, and not in every frame. `nameOf(piece)` and `colourOf(piece)` tell pieces apart.
`piece.id` can be saved in the settings, and `pieceOf(id)` gives the piece again. `isGarment(piece)` tells a garment or
an accessory from hair, make-up, tattoos and parts of the body.

Many pieces can be worn in several ways, such as with the hood up. `piece.style` says how. With 0, which is what
`clothesFor` gives, the piece is worn in a way that it has: the usual one if it can, and with the hood down. A shirt or
a jacket with nothing under it is worn closed. Some have no such way: `isCoveredBy(piece)` is false when that would leave
somebody bare. A way that you pick yourself is always kept.

`mainColourOf(piece)` is the colour that the game sorts a garment by, the same in every language. About one garment in ten
has none. `likelyColourOf(piece)` then takes the colour of the garments with the same `colourOf` text, but it goes through all
items. `hides(piece, HeadPart::Face)` tells whether a mask or a scarf hides the face, and the same for the hair and
the eyes.

The game takes the trousers off somebody who puts on some boots. `goesWith(shoes, slot)` is false when shoes do that to
what is in this slot: motocross boots to every bottom, and knee-high ones to all but shorts and skirts.

`pictureOf(piece)` is the picture that the game's shops show, for a page with [pictures](pages.md#pictures). Hair,
piercings, grillz and some tattoos have one. For the others its `name` is 0.

## Body armour

Each of the two characters has a wardrobe in the inventory of the game. There the player can take off only armour from
that wardrobe, and only while the game knows that it is worn. `OwnArmour` finds it:

```cpp
void wearOwnArmour() {
    const ClothesPiece armour = OwnArmour(Player::current()).piece();
    if (armour && Player::current().clothes().putOn(armour)) {
        Scheduler::later({.seconds = 1.0F}, [armour] { OwnArmour(Player::current()).markWorn(armour); });
    }
}
```

`give(piece)` puts another one into the wardrobe, where it stays when the game is saved.

## Whole outfits

An `Outfit` is everything at once, made for one model. The game has to load it first.

```cpp
Outfit loading;
Task waiting;

void wearWhenLoaded() {
    if (loading.isLoaded()) {
        Player::current().wear(loading);
        loading.release();
        loading = {};
        waiting.cancel();
    }
}

void wearNormalOutfit() {
    if (waiting) {
        return;
    }
    loading = Outfit::startLoading(Player::current().model(), 0);
    if (loading) {
        waiting = Scheduler::every({.frames = 1}, wearWhenLoaded);
    }
}
```

The clothes only fit the model they were made for. When it is another one, `wear` changes the person's model too.

Some pieces only exist while the outfit they came with is loaded. When you make an outfit from what somebody wears, put
it on with `wearEdited`: it keeps the first one loaded, so the next change still finds all pieces. `Clothes` does this
already.

`piecesOf(outfit, room)` lists everything in an outfit that is loaded, whoever it is for.

## Disguises

A `Disguise` lets one piece look like another one, such as the head of a character like that of somebody else. For the game
it stays the same piece, so wardrobes, shops and saves do not notice. Everybody who wears the piece looks like that.
A piece that shows nothing itself can show one more, the last argument of `put()`: so somebody has a beard without wearing
one.

```cpp
void borrowFace(const Outfit &outfit) {
    constexpr ClothesSlot head{0x378ad10c};
    ClothesPiece room[mostClothesOnPerson];
    const Clothes clothes = Player::current().clothes();
    for (const ClothesPiece &piece : piecesOf(outfit, room)) {
        if (piece.slot == head && Disguise::put(clothes.pieceIn(head), piece, {}) == Disguise::Result::Done) {
            clothes.renew();
        }
    }
}
```

`renew()` puts the same clothes on again, as the game only then looks at the pieces. `Disguise::removeAll()` gives every
piece its own look back. Call it when your feature starts and when it stops: a disguise stays on when the menu is
loaded again.

Each new disguise takes room in the game's table of pieces until the game restarts. `put()` says `NoRoomYet` while the
game needs that room for itself, so try again about once per second. It says `UsedUp` after some hundred new ones. For
one that you had before, `of()` and `putBack()` need no room.
