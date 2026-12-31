#pragma once

#include "common/slot_names.hpp"

/*
 * A page with what the player saved, which works the same for places, vehicles and all other things. It has a row for
 * each slot with something in it, and below them one that saves what the player has now. Cross uses a row. Left and
 * Right change what Cross does: replace it, rename it or delete it, and before these what the kind itself can do.
 *
 *     constinit SavedList<10> places({.useName = "Go there", .use = goTo, ...});
 *
 *     const Page placesPage = {
 *         .title = "My places",
 *         .items = places.rows(),
 *         .opened = [](const Page &) { places.open(); },
 *         .hasFixedRows = true,
 *     };
 */

/* Something else that Cross can do with one kind of thing. */
struct SavedAct {
    const char *name = "";
    void (*run)(int32_t slot) = nullptr;
    const ol::OffsetId *needs = nullptr;
};

/* What one kind of thing does. The feature keeps the things, by the number of their slot from 0 on. */
struct SavedKind {
    const char *useName = "";
    const char *saveName = ""; /* such as "Save the place I am at now" */
    const char *saveAbout = nullptr;
    const char *about = "Left and right: replace it with what you have now, rename it or delete it";
    ol::List<const SavedAct> acts; /* at most SavedSlots::mostActs */

    void (*use)(int32_t slot) = nullptr;
    void (*save)(int32_t slot) = nullptr;
    void (*saved)(int32_t slot) = nullptr; /* once the player was told so. May be nullptr */
    void (*clear)(int32_t slot) = nullptr;
    bool (*isEmpty)(int32_t slot) = nullptr;

    /* Tells the player why there is nothing to save now, and returns false. nullptr when there always is something. */
    bool (*canSave)() = nullptr;

    /* The same for when it would take a new slot. */
    bool (*canSaveNew)() = nullptr;

    /* What it is called until the player gives it a name. */
    void (*write)(ol::TextWriter &out, int32_t slot) = nullptr;

    /* The name of `use`, when it depends on the slot. May be nullptr: it is always useName then. */
    void (*writeUse)(ol::TextWriter &out, int32_t slot) = nullptr;

    const ol::OffsetId *useNeeds = nullptr;
    const ol::OffsetId *saveNeeds = nullptr;
};

/* All but the size of a list. */
class SavedSlots {
  public:
    static constexpr int32_t mostActs = 3;

    SavedSlots(const SavedSlots &) = delete;
    SavedSlots &operator=(const SavedSlots &) = delete;

    /* Call it when the page opens. */
    void open();

    /* The name of what is in a slot, or "Empty". */
    void write(ol::TextWriter &out, int32_t slot) const;

    /* The one that a row of any list stands for, or -1 for the row that saves something new. */
    static int32_t slotOf(const ol::Item &row) {
        return row.kind() == ol::ItemKind::Choice ? row.context<Slot>().number : -1;
    }

  protected:
    /* The acts of the kind come between Use and Replace. */
    enum Act : uint8_t { Use, Replace, Rename, Clear, ActCount };

    struct Slot {
        SavedSlots *list = nullptr;
        int32_t number = 0;
        int32_t act = Use;
        SlotName name = {};
        char label[sizeof(SlotName)] = {};
    };

    explicit constexpr SavedSlots(const SavedKind &kind) : kind_(kind) {
        constexpr const char *others[] = {"Replace", "Rename", "Delete"};
        const char **name = actNames_;
        *name++ = kind.useName;
        for (const SavedAct &act : kind.acts) {
            *name++ = act.name;
        }
        for (const char *const other : others) {
            *name++ = other;
        }
    }
    constexpr ~SavedSlots() = default;

    constexpr ol::Item rowOf(Slot &slot, const char *id) const {
        return ol::Choice(slot.label, slot.act, actNames_)
            .withoutPosition()
            .onConfirm([](const ol::Item &item) {
                const Slot &chosen = item.context<Slot>();
                chosen.list->confirm(chosen.number);
            })
            .with(&slot)
            .thereWhile(isFull)
            .id(id)
            .needs(kind_.useNeeds)
            .shows(kind_.writeUse ? ol::TextFunction(writeAct) : ol::TextFunction())
            .about(kind_.about);
    }

    constexpr ol::Item saveRow(const Slot &first) const {
        return ol::Action(kind_.saveName, [](const ol::Item &item) { item.context<Slot>().list->saveNew(); })
            .with(&first)
            .needs(kind_.saveNeeds)
            .about(kind_.saveAbout);
    }

    constexpr void setSlots(ol::List<Slot> slots, ol::Item *rows) {
        slots_ = slots;
        rows_ = rows;
    }

  private:
    static bool isFull(const ol::Item &item) {
        const Slot &slot = item.context<Slot>();
        return !slot.list->kind_.isEmpty(slot.number);
    }

    /* What Cross does with a row. */
    static void writeAct(ol::TextWriter &out, const ol::Item &item);

    void confirm(int32_t number);
    void askToReplace(int32_t number);
    void askToClear(int32_t number);
    void replace(Slot &slot);
    void rename(Slot &slot);
    void clear(Slot &slot);
    void saveNew();
    void tellSaved(int32_t number) const;
    static void run(const SavedAct &act, int32_t number);
    void writeLabels();

    /* Behind the others, so that the newest is the last one. Without room there, the first one that is empty, or the
     * number of slots when none is. */
    [[nodiscard]] int32_t freeSlot() const;

    ol::List<Slot> slots_;
    ol::Item *rows_ = nullptr; /* one for each slot */
    SavedKind kind_;
    const char *actNames_[ActCount + mostActs + 1] = {};
};

template <int32_t size> class SavedList : public SavedSlots {
  public:
    explicit constexpr SavedList(const SavedKind &kind) : SavedSlots(kind) {
        for (int32_t i = 0; i < size; i++) {
            room_[i].list = this;
            room_[i].number = i;
            rows_[i] = rowOf(room_[i], ids.text[i]);
        }
        rows_[size] = saveRow(room_[0]);
        setSlots(room_, rows_);
    }

    /* The same ones each time, so that the player can add one of them to something. */
    [[nodiscard]] constexpr ol::List<const ol::Item> rows() const { return rows_; }

    /* For the settings. */
    constexpr SlotName &name(int32_t slot) { return room_[slot].name; }

  private:
    static constexpr SlotKeys<size> ids = SlotKeys<size>("slot_", 1);

    Slot room_[size];
    ol::Item rows_[size + 1];
};
