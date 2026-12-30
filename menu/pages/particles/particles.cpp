#include "particles/particles.hpp"

using namespace ol;

namespace {

/* The parts of a person. */
namespace bones {

constexpr uint32_t body = 0;
constexpr uint32_t head = 0x34c53e77;
constexpr uint32_t rightHand = 0xb35aba83;
constexpr uint32_t leftHand = 0xa49bbd43;
constexpr uint32_t rightFoot = 0xafce3373;

} // namespace bones

/* Effects that end by themselves. */
constexpr Particle bursts[] = {
    cashBurst,
    Particle::named("exp_air_flashbang", "exp_core"),
    Particle::named("exp_grd_barrel", "exp_core"),
    bloodMist,
    Particle::named("ent_sht_sparks", "ent_core"),
    Particle::named("exp_grd_firework", "exp_core"),
    Particle::named("ent_sht_feathers", "ent_core"),
    Particle::named("exp_water", "exp_core"),
    Particle::named("ent_dst_cash", "ent_core"),
};
constexpr const char *burstNames[] = {
    "Cash burst", "Flashbang", "Barrel blast", "Blood mist",  "Sparks",
    "Firework",   "Feathers",  "Water blast",  "Cash debris", nullptr,
};
static_assert(count(burstNames) == count(bursts) + 1, "one name for each effect");

constexpr uint32_t burstBones[] = {bones::head, bones::rightHand, bones::leftHand, bones::rightFoot, bones::body};
constexpr const char *burstBoneNames[] = {"Head", "Right hand", "Left hand", "Right foot", "Body", nullptr};

/* Effects that go on. Their names begin with "Off". */
constexpr Particle loops[] = {
    Particle::named("ent_amb_fire_torch", "ent_core_amb"),
    Particle::named("ent_amb_electric_crackle", "ent_core_amb"),
    Particle::named("ent_amb_fire_smoke_plume", "ent_core_amb"),
    Particle::named("ent_amb_electric_sparks", "ent_core_amb"),
    Particle::named("ent_amb_fire_flare", "ent_core_amb"),
    Particle::named("ent_amb_fire_sparkler", "ent_core_amb"),
    Particle::named("ent_amb_fire_bonfire", "ent_core_amb"),
    Particle::named("ent_amb_steam_vent", "ent_core_amb"),
    Particle::named("ent_amb_snowmachine", "ent_core_amb"),
    Particle::named("ent_amb_insects_fireflies", "ent_core_amb"),
    Particle::named("ent_amb_insects_butterflies_v1", "ent_core_amb"),
    Particle::named("ent_amb_insects_bees", "ent_core_amb"),
    Particle::named("ent_amb_fire_falling_embers", "ent_core_amb"),
    Particle::named("ent_amb_fountain_jet", "ent_core_amb"),
    Particle::named("ent_amb_veg_falling_leaves_maple", "ent_core_amb"),
};
constexpr const char *loopNames[] = {
    "Off",  "Fire",      "Lightning",   "Smoke", "Sparks", "Flare",    "Sparkler", "Bonfire", "Steam",
    "Snow", "Fireflies", "Butterflies", "Bees",  "Embers", "Fountain", "Leaves",   nullptr,
};
static_assert(count(loopNames) == count(loops) + 2, "one name for each effect");
constexpr const Particle &fire = loops[0];

constexpr Particle exhausts[] = {
    Particle::named("veh_exhaust_backfire", "veh_core"),
    Particle::named("veh_exhaust_nitrous", "veh_core"),
    Particle::named("veh_exhaust_coal_roll", "veh_core"),
    Particle::named("veh_plane_afterburner", "veh_core"),
};
constexpr const char *exhaustNames[] = {
    "Off", "Backfire pops", "Nitrous flame", "Coal roll", "Afterburner", nullptr,
};
static_assert(count(exhaustNames) == count(exhausts) + 2, "one name for each effect");
constexpr int32_t backfire = 1;
constexpr int32_t coalRoll = 3;

constexpr const char *targetNames[] = {"Me", "My target", "My vehicle", nullptr};
constexpr int32_t onMe = 0;
constexpr int32_t onAimed = 1;
constexpr int32_t onVehicle = 2;

constexpr uint32_t wheelBones[] = {0xc5632281, 0x07f7a965, 0x6512e1d6, 0x638be088};
constexpr uint32_t exhaustBones[] = {0x80116e55, 0xb5a13fd0, 0xfee4d256, 0x111776bb};
constexpr uint32_t bodyBones[] = {bones::head, bones::rightHand, bones::leftHand};
constexpr ParticlePlacing behind = {.offset = {.y = -2.4F, .z = 0.35F}, .rotation = {.z = 180.0F}};

int32_t burst;
int32_t burstBone;
int32_t burstTarget;
bool repeat;
int32_t repeatEvery; /* tenths of a second */
int32_t scale;       /* tenths */
int32_t color;
int32_t bodyEffect;
int32_t wheelEffect;
int32_t exhaustEffect;
int32_t aimedEffect;
int32_t vehicleEffect;
int32_t placedEffect;

ParticleLoop bodyLoop(bodyBones);
ParticleLoop riderLoop(bodyBones);
ParticleLoop wheelLoop(wheelBones);
ParticleLoop exhaustLoop(exhaustBones, behind);
ParticleLoop aimedLoop;
ParticleLoop vehicleLoop;

Entity aimed;       /* the last person, vehicle or object the player aimed at */
bool isBurstWanted; /* it is shown when its file is there */
bool isPlaceWanted;
float sinceBurst;

const Particle *chosen(int32_t choice) {
    return choice > 0 ? &loops[choice - 1] : nullptr;
}

float effectScale() {
    return static_cast<float>(scale) * 0.1F;
}

Entity targetOfBurst() {
    switch (burstTarget) {
    case onMe:
        return Player::current();
    case onAimed:
        return aimed;
    case onVehicle:
        return Player::current().lastVehicle();
    default:
        return {};
    }
}

void showBurst() {
    const Particle &particle = bursts[burst];
    if (!loadParticles(particle.file)) {
        return;
    }
    isBurstWanted = false;
    if (const Entity target = targetOfBurst()) {
        burstParticle(particle, target, burstTarget == onVehicle ? bones::body : burstBones[burstBone], effectScale());
    }
}

void repeatBurst() {
    sinceBurst += frameSeconds();
    if (repeat && sinceBurst >= static_cast<float>(repeatEvery) * 0.1F) {
        sinceBurst = 0.0F;
        isBurstWanted = true;
    }
}

void watchAim() {
    constexpr float reach = 150.0F;
    RayEnd end;
    if (padInput().isHeld(buttons::l2) && !Player::current().vehicle() && cameraRay(reach, end) && end.entity) {
        aimed = end.entity;
    }
}

/* Some pops each time the accelerator is let go. */
void popExhaust(const Vehicle &vehicle) {
    constexpr int32_t popsEachTime = 3;
    constexpr uint32_t framesBetween = 5;
    static int32_t pops;
    if ((padInput().released & buttons::r2) != 0) {
        pops = popsEachTime;
    }
    if (pops == 0 || frameNumber() % framesBetween != 0 || !loadParticles(exhausts[0].file)) {
        return;
    }
    pops--;
    for (const uint32_t bone : exhaustBones) {
        if (boneOf(vehicle, bone) >= 0) {
            burstParticle(exhausts[backfire - 1], vehicle, bone, effectScale());
        }
    }
}

void updateExhaust(const Vehicle &vehicle) {
    const bool isOn = exhaustEffect > backfire && (exhaustEffect != coalRoll || padInput().isHeld(buttons::r2));
    exhaustLoop.update(isOn ? &exhausts[exhaustEffect - 1] : nullptr, vehicle, effectScale(), color);
    if (exhaustEffect == backfire && vehicle) {
        popExhaust(vehicle);
    }
}

/* Effects that stay where the player was. The oldest one makes room for a new one. */
class PlacedEffects {
  public:
    void add(const Particle &particle, const Vec3 &position) {
        stopParticle(numbers_[next_]);
        numbers_[next_] = placeParticle(particle, position, effectScale(), color);
        next_ = (next_ + 1) % count(numbers_);
    }

    void removeAll() {
        for (int32_t &number : numbers_) {
            stopParticle(number);
            number = 0;
        }
    }

  private:
    int32_t numbers_[8] = {};
    int32_t next_ = 0;
};

PlacedEffects placedEffects;

void placeHere() {
    const Particle *particle = chosen(placedEffect);
    if (!particle) {
        isPlaceWanted = false;
    } else if (loadParticles(particle->file)) {
        placedEffects.add(*particle, Player::current().position());
        isPlaceWanted = false;
    }
}

void frame() {
    const Player player = Player::current();
    if (!player) {
        return;
    }
    if (aimedEffect != 0 || burstTarget == onAimed) {
        watchAim();
    }
    repeatBurst();
    if (isBurstWanted) {
        showBurst();
    }
    if (isPlaceWanted) {
        placeHere();
    }
    const Vehicle vehicle = player.vehicle();
    bodyLoop.update(chosen(bodyEffect), player, effectScale(), color);
    riderLoop.update(ghostRider ? &fire : nullptr, player, effectScale(), color);
    wheelLoop.update(ghostRider ? &fire : chosen(wheelEffect), vehicle, effectScale(), color);
    vehicleLoop.update(chosen(vehicleEffect), vehicle, effectScale(), color);
    aimedLoop.update(chosen(aimedEffect), aimed, effectScale(), color);
    updateExhaust(vehicle);
}

void writeScale(TextWriter &out, const Item & /*item*/) {
    out.append(scale * 10, "%");
}

void writeSeconds(TextWriter &out, const Item & /*item*/) {
    out.appendFixed(static_cast<float>(repeatEvery) * 0.1F, 1).append(" s");
}

constexpr IntRange scaleRange = {.min = 2, .max = 30, .step = 1, .initial = 10};
constexpr IntRange repeatRange = {.min = 2, .max = 50, .step = 1, .initial = 10};

const Setting settings[] = {
    {"ghost_rider", ghostRider, false},
    {"fx_burst", burst, burstNames, 0},
    {"fx_burst_on", burstBone, burstBoneNames, 4},
    {"fx_body", bodyEffect, loopNames, 0},
    {"fx_wheels", wheelEffect, loopNames, 0},
    {"fx_exhaust", exhaustEffect, exhaustNames, 0},
    {"fx_vehicle", vehicleEffect, loopNames, 0},
    {"fx_scale", scale, scaleRange},
    {"fx_repeat", repeatEvery, repeatRange},
    {"fx_color", color, particleColors, 0},
};

constexpr const OffsetId *effectNeeds = needs<particleNeeds>;

constexpr Item moreParticleItems[] = {
    Choice("Short effect on", burstTarget, targetNames).about("My target: whoever or whatever you aimed at with L2"),
    Toggle("Repeat the short effect", repeat).needs(effectNeeds).about("Shows it again and again"),
    Number("Repeat every", repeatEvery, repeatRange)
        .shows(writeSeconds)
        .partOf(repeat)
        .about("The time between two short effects"),
    Choice("Effect on my target", aimedEffect, loopNames)
        .needs(needs<particleNeeds, cameraRayNeeds>)
        .about("Stays on whoever or whatever you aimed at with L2, until you choose Off"),
    Choice("Effect on my vehicle", vehicleEffect, loopNames)
        .needs(effectNeeds)
        .about("Stays on it until you choose Off"),
    Choice("Colour of the effects", color, particleColors)
        .color([](const Item & /*item*/) { return particleColorAt(color); })
        .needs(needs<natives::particleColor>)
        .about("For effects that stay; not every one can change its colour"),
    Choice("Leave an effect here", placedEffect, loopNames)
        .onConfirm([] { isPlaceWanted = true; })
        .needs(needs<particleNeeds, natives::particlePlace>)
        .about("Cross puts it where you stand, and it stays there; up to 8 of them"),
    Action("Remove the effects I left", [] { placedEffects.removeAll(); })
        .needs(needs<natives::particleStop>)
        .about("All those from Leave an effect here"),
};

constexpr Item particleItems[] = {
    Choice("Short effect", burst, burstNames)
        .onConfirm([] { isBurstWanted = true; })
        .needs(effectNeeds)
        .about("Cross shows it once"),
    Choice("Part of the body", burstBone, burstBoneNames).about("Where on you the short effect appears"),
    Choice("Effect on my body", bodyEffect, loopNames)
        .needs(effectNeeds)
        .about("Stays on your head and hands until you choose Off"),
    Choice("Wheel trail", wheelEffect, loopNames)
        .needs(effectNeeds)
        .about("The wheels of your vehicle leave it behind"),
    Choice("Exhaust effect", exhaustEffect, exhaustNames)
        .needs(effectNeeds)
        .about("Backfire pops when you let go of R2; Coal roll while you hold it"),
    Number("Size of the effects", scale, scaleRange)
        .shows(writeScale)
        .about("For all effects of this page; 100% is normal"),
};

} // namespace

bool ghostRider;

const Feature particlesFeature = {
    .settings = settings,
    .frame = frame,
    .stop =
        [] {
            isPlaceWanted = false;
            isBurstWanted = false;
            placedEffects.removeAll();
            return true;
        },
};

const Rows moreParticleRows = moreParticleItems;
const Rows particleRows = particleItems;
