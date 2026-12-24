#include "ol/angle.hpp"

#include "ol/types.hpp"

namespace ol {

namespace {

float roughHeading(float x, float y) {
    const float width = __builtin_fabsf(x);
    const float height = __builtin_fabsf(y);
    const bool steep = height > width;
    const float longer = steep ? height : width;
    if (longer == 0.0F) {
        return 0.0F;
    }
    const float ratio = (steep ? width : height) / longer;
    /* An approximation of the arc tangent between 0 and 1. */
    const float angle = ratio * ((pi / 4.0F) + (0.273F * (1.0F - ratio)));
    float fromNorth = steep ? angle : (pi / 2.0F) - angle;
    if (y < 0.0F) {
        fromNorth = pi - fromNorth;
    }
    return x < 0.0F ? fromNorth : -fromNorth;
}

} // namespace

float headingOf(float x, float y) {
    const float rough = roughHeading(x, y);
    const float sine = sin(rough);
    const float cosine = cos(rough);
    const float ahead = (cosine * y) - (sine * x);
    const float aside = -(cosine * x) - (sine * y);
    return ahead > 0.0F ? rough + (aside / ahead) : rough;
}

float withinTurn(float angle) {
    const float turns = angle / fullTurn;
    auto whole = static_cast<float>(static_cast<int32_t>(turns));
    if (whole > turns) {
        whole -= 1.0F;
    }
    return angle - (whole * fullTurn);
}

/* The start of the Taylor series, good to four digits. */
float sin(float angle) {
    float x = withinTurn(angle);
    float sign = 1.0F;
    if (x > pi) {
        x -= pi;
        sign = -1.0F;
    }
    if (x > pi / 2.0F) {
        x = pi - x;
    }
    const float square = x * x;
    return sign * x * (1.0F - (square / 6.0F * (1.0F - (square / 20.0F * (1.0F - (square / 42.0F))))));
}

float cos(float angle) {
    return sin(angle + (pi / 2.0F));
}

} // namespace ol
