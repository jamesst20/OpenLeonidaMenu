# Clothes

`clothes.hpp`, `outfit.hpp`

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
| `Clothes::isChanging()` | a change takes some frames, and there is one at a time |

`clothesFor` and `tattoosFor` list what there is. They go through all items of the game, so call them when a page opens
or the user presses something, and not in every frame. `nameOf(piece)` and `colourOf(piece)` tell pieces apart.
`piece.id` can be saved in the settings, and `pieceOf(id)` gives the piece again.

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
