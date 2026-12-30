#include "common/skeleton.hpp"

#include "common/entity_box.hpp"

using namespace ol;

namespace {

enum Bone : uint8_t {
    Head,
    Neck,
    Pelvis,
    LeftUpperArm,
    LeftForearm,
    LeftHand,
    RightUpperArm,
    RightForearm,
    RightHand,
    LeftThigh,
    LeftCalf,
    LeftFoot,
    RightThigh,
    RightCalf,
    RightFoot,
    End,
};

constexpr uint32_t names[] = {
    textKeyOf("SKEL_Head"),      textKeyOf("SKEL_Neck_1"),  textKeyOf("SKEL_Pelvis"),     textKeyOf("SKEL_L_UpperArm"),
    textKeyOf("SKEL_L_Forearm"), textKeyOf("SKEL_L_Hand"),  textKeyOf("SKEL_R_UpperArm"), textKeyOf("SKEL_R_Forearm"),
    textKeyOf("SKEL_R_Hand"),    textKeyOf("SKEL_L_Thigh"), textKeyOf("SKEL_L_Calf"),     textKeyOf("SKEL_L_Foot"),
    textKeyOf("SKEL_R_Thigh"),   textKeyOf("SKEL_R_Calf"),  textKeyOf("SKEL_R_Foot"),
};
static_assert(count(names) == Bone::End, "one name for each bone");

struct Link {
    Bone from;
    Bone to;
};

constexpr Link links[] = {
    {.from = Head, .to = Neck},
    {.from = Neck, .to = Pelvis},
    {.from = Neck, .to = LeftUpperArm},
    {.from = LeftUpperArm, .to = LeftForearm},
    {.from = LeftForearm, .to = LeftHand},
    {.from = Neck, .to = RightUpperArm},
    {.from = RightUpperArm, .to = RightForearm},
    {.from = RightForearm, .to = RightHand},
    {.from = Pelvis, .to = LeftThigh},
    {.from = LeftThigh, .to = LeftCalf},
    {.from = LeftCalf, .to = LeftFoot},
    {.from = Pelvis, .to = RightThigh},
    {.from = RightThigh, .to = RightCalf},
    {.from = RightCalf, .to = RightFoot},
};

} // namespace

bool findBone(const Entity &entity, uint32_t name, Vec3 &place) {
    const auto number = natives::entityBone.call<int32_t>(entity, name);
    if (number < 0) {
        return false;
    }
    const auto local = menu::natives::entityBonePosition.call<Vec3>(entity, number);
    place = objectPosition(entity.object()) + (entity.right() * local.x) + (entity.forward() * local.y) +
            (upOf(entity) * local.z);
    return true;
}

void drawSkeleton(const Entity &person, uint32_t color, float line) {
    ScreenPoint points[Bone::End];
    bool isSeen[Bone::End] = {};
    for (int32_t i = 0; i < Bone::End; i++) {
        Vec3 place;
        isSeen[i] = findBone(person, names[i], place) && findPoint(place, points[i]);
    }
    for (const Link &link : links) {
        if (isSeen[link.from] && isSeen[link.to]) {
            drawLine(points[link.from], points[link.to], color, line);
        }
    }
}

float HeadView::heightAt(float y) const {
    constexpr float most = 4.0F; /* metres; it would have no end for a head that is seen from right above */
    return height + clamp((top() - y) / metre, 0.0F, most);
}

bool findHead(const Entity &person, HeadView &head) {
    constexpr float toMiddle = 0.08F; /* metres; the bone is where the head turns */
    constexpr float radius = 0.16F;
    Vec3 place;
    head.hasBone = areKnown(needs<skeletonNeeds>) && findBone(person, names[Head], place);
    if (!head.hasBone) {
        place = objectPosition(person.object()) + Vec3{.z = topOfHead - radius - toMiddle};
    }
    const Vec3 middle = place + Vec3{.z = toMiddle};
    const Vec3 end = middle + Vec3{.z = radius};
    ScreenPoint top;
    if (!findPoint(middle, head.circle.middle) || !findPoint(end, top)) {
        return false;
    }
    head.circle.radius = head.circle.middle.y - top.y;
    head.metre = head.circle.radius / radius;
    head.height = end.z;
    return true;
}
