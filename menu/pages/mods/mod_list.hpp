#pragma once

#include "common/fixed_list.hpp"

/* The mods that the player has. */

struct Mod {
    char key[96] = {}; /* what VIModLoader calls it */
    char name[64] = {};
    char version[24] = {};
    char problem[96] = {};  /* or empty */
    char modules[200] = {}; /* its program files, with a comma between them */
    bool isOnDrive = false; /* a USB one, which is always on */
    bool isOn = false;
    bool isWanted = false; /* on, from the next start of the game */
};

class ModList {
  public:
    static constexpr int32_t most = 32;

    /* A line for each: its state, key, name, version, problem and modules, with a tab between them. Returns whether
     * anything changed. What the player wants stays. */
    bool read(const char *text);

    /* What is still to be switched: a line for each, with "on" or "off" and the key. */
    bool readWishes(const char *text);
    void writeWishes(ol::TextWriter &out) const;

    void clear() { mods_.clear(); }

    [[nodiscard]] int32_t size() const { return mods_.size(); }
    [[nodiscard]] Mod &operator[](int32_t index) { return mods_[index]; }

    /* The one that a page of settings is from, by its names, or -1. */
    [[nodiscard]] int32_t find(const char *pageId, const char *pageTitle) const;

    /* The one that has this program file, or -1. */
    [[nodiscard]] int32_t withModule(const char *file) const;

    /* The first one with this name, or nullptr. Only letters and digits count, small or large. */
    [[nodiscard]] Mod *named(const char *name);

  private:
    Mod *withKey(const char *key, size_t size);

    FixedList<Mod, most> mods_;
};
