#pragma once

#include "mods/mod_list.hpp"
#include "mods/mod_settings.hpp"

/*
 * Talks to VIModLoader, which runs the mods. It is the companion of this menu, see ol/companion.hpp. A message has one
 * of these kinds, as in vimodloader/openleonida.patch:
 *
 *     from it   S  what it is doing, and the folder for mods      to it   W  what to switch the next time
 *               L  the mods                                               C  what the player did on a page of a script
 *               W  what is switched the next time                         P  a row of another mod, and its new value
 *               R  the pages of the mods                                  F  a file that a mod saved: asks for it, or
 *               F  such a file                                               replaces it
 *                                                                         G  the mods may start
 */
class ModLink {
  public:
    enum class State : uint8_t {
        Off,
        Starting,
        Waiting,  /* for the game */
        Entering, /* the mods are being loaded */
        Running,
        Empty,   /* there are no mods, or all are off */
        Resting, /* the game closed early a few times, so the mods stay out */
        Failed,
    };

    /* As if it was never connected. */
    void reset();

    /* Call it in every frame. */
    void update();

    /* Whether there is anything new since the last call. */
    bool takeNews();

    [[nodiscard]] State state() const { return state_; }
    [[nodiscard]] ModList &mods() { return mods_; }

    /* How long the mods have been on their way into the game, or 0 when they are not. They are in it once their pages
     * are there, or after a while without any. */
    [[nodiscard]] int32_t secondsLoading() const;

    /* Where the player puts mods, or empty when that is not known yet. */
    [[nodiscard]] const char *folder() const { return folder_; }

    /* What the mods publish, as JSON, or empty. */
    [[nodiscard]] const char *settings() const { return settings_; }
    [[nodiscard]] uint64_t settingsAt() const { return settingsAt_; } /* when they came, in microseconds */

    /* Call it after the player switched a mod. */
    void sendWishes();

    /* What the player did on a page of a mod. */
    void press(const char *page, const char *id, int32_t times = 1);
    void switchTo(const char *page, const char *id, bool isOn);

    /* The same for a mod that is no script: the value that the setting has now, or that it is pressed. */
    void put(const ModSetting &setting);

    /* Whether all of these are on their way. */
    [[nodiscard]] bool isIdle() const { return commands_.isEmpty(); }

  private:
    struct Command {
        enum class Kind : uint8_t { Press, Switch, Put };

        Kind kind = Kind::Press;
        char page[65] = {};
        char id[65] = {};
        bool isOn = false;
        int32_t times = 1;
        float value = 0.0F;
        int32_t decimals = 0;
    };

    void begin();
    void end();
    void followLoading();
    void read(const ol::Companion::Message &message);
    void readState(const char *text);
    void readFile(const char *text);
    void checkButtons();
    void send();
    bool sendCommand();
    bool send(const Command &command);

    State state_ = State::Off;
    ModList mods_;
    char folder_[96] = {};
    char settings_[ol::Companion::mostFromIt + 1] = {};
    uint64_t settingsAt_ = 0;
    bool isNew_ = false;
    uint64_t loadsSince_ = 0;   /* microseconds, or 0 while nothing is being loaded */
    uint64_t runningSince_ = 0; /* the same for the mods */

    bool isConnected_ = false;
    bool hasList_ = false;
    bool asksForFile_ = false;
    bool waitsForFile_ = false;
    bool sendsWishes_ = false;
    bool sendsGo_ = false;
    bool isGoSent_ = false;
    uint64_t connectedAt_ = 0; /* microseconds */
    char file_[4096] = {};     /* to send, or empty */

    FixedList<Command, 16> commands_;
    uint64_t session_ = 0;
    int32_t number_ = 0;
    uint64_t commandedAt_ = 0; /* microseconds */
};
