#include "core/boarding.hpp"

#include "ol/game.hpp"
#include "ol/log.hpp"
#include "ol/player.hpp"
#include "ol/text.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr uint32_t firstTry = 5; /* frames: a new vehicle needs some before it can be used */
constexpr uint32_t betweenTries = 5;
constexpr uint32_t mostFrames = 120;

/* Seats the player, and asks again until they sit there. When that does not work, it takes back what they were told to
 * do, as they would stand still for it until something interrupts them. */
class Boarding {
  public:
    void start(const Vehicle &vehicle, int32_t seat) {
        vehicle_ = vehicle;
        seat_ = seat;
        started_ = frameNumber();
        tries_ = 0;
        isRunning_ = true;
    }

    void update() {
        if (!isRunning_) {
            return;
        }
        const Player player = Player::current();
        const uint32_t frames = frameNumber() - started_;
        if (player.vehicle() == vehicle_) {
            finish("seated");
        } else if (!vehicle_ || !player.isAlive()) {
            free(player, "given up");
        } else if (frames >= mostFrames) {
            free(player, "did not work");
            showHelp("You could not be put into it. Walk to it instead.");
        } else if (frames >= firstTry && (frames - firstTry) % betweenTries == 0) {
            tries_++;
            player.setStaysInSeat(seat_ != seats::driver);
            natives::pedSeat.call(player, vehicle_, seat_);
        }
    }

    void reset() { isRunning_ = false; }

  private:
    void free(const Player &player, const char *result) {
        if (tries_ > 0) {
            natives::pedClearTasks.call(player, 0, 0);
        }
        finish(result);
    }

    void finish(const char *result) {
        char line[96];
        TextWriter out(line);
        out.append("[ol] into a vehicle: ", result, " after ").append(static_cast<int32_t>(frameNumber() - started_));
        out.append(" frames, tries ").append(static_cast<int32_t>(tries_));
        log(line);
        isRunning_ = false;
    }

    bool isRunning_ = false;
    Vehicle vehicle_;
    int32_t seat_ = seats::driver;
    uint32_t started_ = 0;
    uint32_t tries_ = 0;
};

Boarding boarding;

} // namespace

void Player::enter(const Vehicle &vehicle, int32_t seat) const {
    boarding.start(vehicle, seat);
}

void resetBoarding() {
    boarding.reset();
}

void updateBoarding() {
    boarding.update();
}

} // namespace ol
