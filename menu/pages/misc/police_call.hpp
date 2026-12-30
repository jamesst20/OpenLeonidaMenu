#pragma once

#include "common/fight.hpp"
#include "common/fixed_list.hpp"
#include "misc/mission_list.hpp"

/*
 * Sends the police after somebody other than the player. The game does it: once a crime of theirs is reported they can
 * be wanted like the player, and it sends its own officers, who arrest them and leave again.
 */
class PoliceCalls {
  public:
    static constexpr int32_t most = 6; /* people at the same time, so that about three cars are enough */

    /* Why nobody can be reported now, or nullptr. */
    static const char *whyNot();

    /* Why the police do not come for this one, or nullptr. */
    [[nodiscard]] const char *whyNot(const ol::Person &person) const;

    /* Ask whyNot() before. */
    void report(const ol::Person &person);

    /* Every frame. */
    void update();

    /* Nobody is wanted any more, and the officers go. */
    void callOff();

    [[nodiscard]] bool isAny() const { return !calls_.isEmpty(); }
    void forget() { calls_.clear(); }

    static constexpr auto needs =
        ol::listOf<missionNeeds, menu::natives::crimeReport, menu::natives::policeCaseOpen,
                   menu::natives::policeCaseSeen, menu::natives::policeActive, menu::natives::pedGroup,
                   menu::natives::pedIgnoreEvents, ol::natives::pedSetGroup, ol::natives::entityHealth,
                   ol::Player::wantedNeeds>;

  private:
    struct Call {
        ol::Person person;
        PersonGroup group = PersonGroup::None; /* before the call */
        uint32_t since = 0;
        int32_t number = -1; /* of the game's case, once it is open */
        bool wasWanted = false;

        /* These return false when the call is over. */
        bool update();
        bool open();
        bool follow();

        void cancel() const;
        void leaveAlone() const; /* gives them back what they were before */
    };

    FixedList<Call, most> calls_;
};
