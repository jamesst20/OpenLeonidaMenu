#include "core/teleport.hpp"

#include "core/street_search.hpp"

#include "ol/camera.hpp"
#include "ol/game.hpp"
#include "ol/log.hpp"
#include "ol/text.hpp"
#include "ol/motion.hpp"
#include "ol/player.hpp"
#include "ol/vehicle.hpp"

namespace ol {

namespace {

constexpr float sky = 1000.0F;       /* above everything, to look for the ground */
constexpr float highAbove = 100.0F;  /* no ground to wait for */
constexpr float aboveGround = 1.0F;  /* the middle of a person */
constexpr float floorReach = 3.0F;   /* how far below the position a floor may be */
constexpr uint32_t firstLook = 15;   /* frames, so that results from before do not count */
constexpr uint32_t mostFrames = 180; /* for the world to load */
constexpr float lowFloorReach = 9.0F;     /* for a position on something high, such as a statue */
constexpr uint32_t mostFloorFrames = 90;  /* a floor that is there is loaded long before */
constexpr uint32_t loadFrames = 15; /* after the middle is there, for the streets around it */
constexpr int32_t mostSearches = 3;

/* The world loads around the player, so they are held near the ground. The given height may be a guess, so these are
 * tried, in metres above it. The first is not zero, to be over the ground rather than in it. */
constexpr float higher[] = {30.0F, 90.0F, 180.0F, 330.0F};
constexpr uint32_t framesPerHeight = 150;
constexpr uint32_t heights = sizeof higher / sizeof higher[0];

/* Holds the player still at the target while the game loads the world around them, and then lets go. The natives that
 * load a scene are not used: called from the controller hook, a far place made the game stand still (firmware 14.42). */
class Teleport {
  public:
    bool start(const Vec3 &target, Arrival arrival, Floor floor) {
        const Player player = Player::current();
        const Vehicle vehicle = player.vehicle();
        if (isRunning_ || !player.handle()) {
            return false;
        }
        moved_ = vehicle.handle() ? Entity(vehicle) : Entity(player);
        origin_ = moved_.position();
        target_ = target;
        isSmall_ = arrival == Arrival::NearView;
        arrival_ = isSmall_ ? Arrival::View : arrival;
        floor_ = floor;
        isUnderRoof_ = false;
        started_ = frameNumber();
        isRunning_ = true;
        isBeside_ = false;
        moved_.setFrozen(true);
        height_ = 0;
        search_ = Search::None;
        searches_ = 0;
        report(arrival_ == Arrival::Beside    ? "to the street beside"
               : arrival_ == Arrival::View    ? "to a view"
               : arrival_ == Arrival::ViewOnFloor ? "to a view on a floor"
               : arrival_ == Arrival::Inside  ? "to a floor under the roof"
               : arrival_ == Arrival::OnFloor ? "to a floor"
               : arrival_ == Arrival::Ground  ? "to the ground"
                                              : "to a point");
        moved_.setPosition(needsGround() ? above(0) : target_);
        return true;
    }

    void update() {
        const uint32_t waited = frameNumber() - started_;
        if (!isRunning_) {
            return;
        }
        stopFall();
        if (waited < firstLook) {
            return;
        }
        if (search_ == Search::Loading || search_ == Search::Looking) {
            lookForStreet();
        } else if (arrival_ == Arrival::OnFloor || arrival_ == Arrival::ViewOnFloor) {
            waitForFloor(waited);
        } else {
            waitForGround(waited);
        }
    }

    void reset() { isRunning_ = false; }

    [[nodiscard]] bool isRunning() const { return isRunning_; }

  private:
    enum class Search : uint8_t { None, Loading, Looking, Done };

    [[nodiscard]] bool needsGround() const { return arrival_ == Arrival::Ground || needsSearch(); }

    [[nodiscard]] bool needsSearch() const {
        return arrival_ == Arrival::Beside || arrival_ == Arrival::View || arrival_ == Arrival::Inside;
    }

    /* A frozen player still falls on firmware 14.42, and two seconds of that hurt. */
    void stopFall() const {
        if (areKnown(needs<natives::entitySetVelocity>)) {
            moved_.setVelocity({});
        }
    }

    /* The surface in the middle may be a roof. */
    void lookForStreet() {
        if (search_ == Search::Loading) {
            const uint32_t waited = frameNumber() - searchStarted_;
            float height = 0.0F;
            if (waited > mostFrames) {
                search_ = Search::Done;
                started_ = frameNumber();
            } else if (waited >= loadFrames && surfaceBelow({.x = target_.x, .y = target_.y, .z = from()}, height)) {
                constexpr float toAWall = 3.0F;
                surface_ = height;
                street_.start(target_, height, from(), toAWall, arrival_ == Arrival::View, isUnderRoof_, isSmall_);
                search_ = Search::Looking;
                searches_++;
            }
            return;
        }
        const StreetSearch::State state = street_.update();
        if (state == StreetSearch::State::Looking) {
            return;
        }
        if (state == StreetSearch::State::Nothing && searches_ < mostSearches) {
            startSearch(); /* more of the world may be there by then */
            return;
        }
        search_ = Search::Done;
        reportStreet(state);
        if (arrival_ == Arrival::Inside && state == StreetSearch::State::Beside && !isInVehicle() && goInside()) {
            finish();
            return;
        }
        isBeside_ = state == StreetSearch::State::Beside;
        if (isBeside_) {
            middle_ = target_;
            target_ = street_.spot() + Vec3{.z = aboveGround};
        }
        finish(); /* the ground was seen there just now */
    }

    /* Where to look down from. */
    [[nodiscard]] float from() const {
        constexpr float ceiling = 1.5F; /* above the middle of a person */
        return isUnderRoof_ ? floorHeight_ + aboveGround + ceiling : sky;
    }

    [[nodiscard]] bool isInVehicle() const { return moved_.kind() == EntityKind::Vehicle; }

    /* A book or a car is on a floor that somebody can reach, so what looks like a roof has one below it. */
    bool goInside() {
        constexpr float deepest = 12.0F; /* below the street */
        const float street = street_.spot().z;
        FloorList floors;
        floors.find(target_, surface_, street - deepest);
        float height = 0.0F;
        if (!floors.choose(floor_, street, height) && !floors.choose(Floor::Street, street, height)) {
            report("no floor under the roof");
            return false;
        }
        target_.z = height + aboveGround;
        report("on a floor under the roof");
        return true;
    }

    void startSearch() {
        search_ = Search::Loading;
        searchStarted_ = frameNumber();
    }

    void reportStreet(StreetSearch::State state) const {
        char line[160];
        TextWriter out(line);
        out.append("[ol] teleport: ")
            .append(state == StreetSearch::State::Beside     ? "street found"
                    : state == StreetSearch::State::AtMiddle ? "the middle is at street level"
                                                             : "no street found");
        const Vec3 &spot = street_.spot();
        out.append(", places seen ").append(street_.known()).append(", street below by ");
        out.appendFixed(street_.drop(), 0).append(", away by ");
        out.appendFixed((spot - target_).horizontalLength(), 0).append(", at ").appendFixed(spot.x, 0);
        out.append(", ").appendFixed(spot.y, 0).append(", ").appendFixed(spot.z, 0);
        log(line);
    }

    /* The camera stays as it was, so say where to look. */
    void tellWhereItIs() const {
        const Vec3 way = (middle_ - target_).horizontal();
        const Vec3 look = (addresses::cameraForward.get() != 0 ? cameraForward() : Player::current().forward()).horizontal().normalized();
        const float ahead = way.normalized().dot(look);
        const float right = way.normalized().dot({.x = look.y, .y = -look.x});
        constexpr float mostly = 0.7F;
        char text[96];
        TextWriter(text)
            .append("It is ")
            .appendFixed(way.horizontalLength(), 0)
            .append(ahead > mostly    ? " m ahead of you."
                    : ahead < -mostly ? " m behind you."
                    : right > 0.0F    ? " m to your right."
                                      : " m to your left.");
        showHelp(text);
    }

    void waitForFloor(uint32_t waited) {
        float height = 0.0F;
        if (surfaceBelow(target_, height) && height > target_.z - floorReach) {
            arriveOnFloor(height);
        } else if (waited <= mostFloorFrames) {
            return;
        } else if (surfaceBelow(target_, height) && height > target_.z - lowFloorReach) {
            target_.z = height + aboveGround;
            report("on the floor further down");
            arriveOnFloor(height);
        } else { /* outside, next to it */
            report("no floor");
            arrival_ = arrival_ == Arrival::ViewOnFloor ? Arrival::View : Arrival::Beside;
            started_ = frameNumber();
            moved_.setPosition(above(0));
        }
    }

    void arriveOnFloor(float height) {
        if (arrival_ == Arrival::OnFloor) {
            finish();
            return;
        }
        arrival_ = Arrival::View;
        isUnderRoof_ = true;
        floorHeight_ = height;
        target_.z = height + aboveGround;
        moved_.setPosition(target_);
        startSearch();
    }

    void waitForGround(uint32_t waited) {
        float height = 0.0F;
        if (surfaceBelow({.x = target_.x, .y = target_.y, .z = sky}, height)) {
            if (needsSearch() && search_ == Search::None) {
                target_.z = height + aboveGround;
                waitOnGround(); /* rather than in the air */
                startSearch();
                return;
            }
            if (needsGround()) {
                target_.z = height + aboveGround;
            }
            finish();
        } else if (needsGround()) {
            tryHigher(waited / framesPerHeight);
        } else if (waited > mostFrames || target_.z > origin_.z + highAbove) {
            finish();
        }
    }

    void tryHigher(uint32_t height) {
        if (height >= heights) {
            goBack();
        } else if (height != height_) {
            height_ = height;
            report("trying higher");
            moved_.setPosition(above(height));
        }
    }

    /* A view is most often found here, where the search looks first. Waiting there and not on the thing itself saves a
     * second jump that can be seen. */
    [[nodiscard]] Vec3 waitingWay() const {
        constexpr float firstView = 8.0F; /* metres, as in StreetSearch::findView */
        return arrival_ == Arrival::View ? Vec3{.y = firstView} : Vec3{};
    }

    [[nodiscard]] Vec3 above(uint32_t height) const { return target_ + waitingWay() + Vec3{.z = higher[height]}; }

    void waitOnGround() const {
        const Vec3 way = waitingWay();
        Vec3 place = target_ + way;
        float height = 0.0F;
        if (!surfaceBelow({.x = place.x, .y = place.y, .z = sky}, height)) {
            moved_.setPosition(target_);
            return;
        }
        place.z = height + aboveGround;
        moved_.setPosition(place);
        if (arrival_ == Arrival::View && !isInVehicle()) {
            moved_.turnTo(target_ - place);
        }
    }

    /* What to look at in the log when a place does not work. */
    void report(const char *result) const {
        char line[128];
        TextWriter out(line);
        out.append("[ol] teleport: ", result, " after ").append(static_cast<int32_t>(frameNumber() - started_));
        out.append(" frames, height try ").append(static_cast<int32_t>(height_ + 1)).append(", at ");
        out.appendFixed(target_.x, 0).append(", ").appendFixed(target_.y, 0).append(", ").appendFixed(target_.z, 0);
        log(line);
    }

    void goBack() {
        report("nothing to stand on");
        target_ = origin_;
        release();
        showHelp("There is nothing to stand on there.");
    }

    void finish() {
        report("arrived");
        release();
        if (isBeside_) {
            if (!isInVehicle()) {
                moved_.turnTo(middle_ - target_);
            }
            tellWhereItIs();
        }
    }

    void release() {
        moved_.setPosition(target_);
        stopFall();
        moved_.setFrozen(false);
        isRunning_ = false;
    }

    bool isRunning_ = false;
    Arrival arrival_ = Arrival::Exact;
    uint32_t started_ = 0;
    uint32_t height_ = 0; /* which of `higher` is tried */
    Entity moved_; /* the player or their vehicle */
    Vec3 origin_;
    Vec3 target_;
    StreetSearch street_;
    Search search_ = Search::None;
    uint32_t searchStarted_ = 0;
    int32_t searches_ = 0;
    bool isSmall_ = false;
    bool isBeside_ = false; /* next to the middle and not in it */
    Vec3 middle_;
    Floor floor_ = Floor::Street;
    float surface_ = 0.0F;     /* seen from above in the middle */
    bool isUnderRoof_ = false; /* the height is known, so the search stays on that floor */
    float floorHeight_ = 0.0F;
};

Teleport teleporter;

} // namespace

bool Player::teleport(const Vec3 &position, Arrival arrival, Floor floor) {
    return teleporter.start(position, arrival, floor);
}

bool Player::isTeleporting() {
    return teleporter.isRunning();
}

void updateTeleport() {
    teleporter.update();
}

void resetTeleport() {
    teleporter.reset();
}

} // namespace ol
