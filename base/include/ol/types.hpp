#pragma once

#include <stddef.h>
#include <stdint.h>

namespace ol {

/* A position, direction or speed. It has the layout of the game's own vectors. */
struct alignas(16) Vec3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float w = 0.0F; /* unused by the game */

    constexpr Vec3 &operator+=(const Vec3 &other) {
        x += other.x;
        y += other.y;
        z += other.z;
        return *this;
    }

    constexpr Vec3 &operator-=(const Vec3 &other) {
        x -= other.x;
        y -= other.y;
        z -= other.z;
        return *this;
    }

    friend constexpr Vec3 operator+(Vec3 a, const Vec3 &b) { return a += b; }
    friend constexpr Vec3 operator-(Vec3 a, const Vec3 &b) { return a -= b; }
    friend constexpr Vec3 operator*(const Vec3 &v, float factor) {
        return {.x = v.x * factor, .y = v.y * factor, .z = v.z * factor};
    }

    [[nodiscard]] constexpr float lengthSquared() const { return (x * x) + (y * y) + (z * z); }
    [[nodiscard]] float length() const { return __builtin_sqrtf(lengthSquared()); }

    /* Without the height. */
    [[nodiscard]] constexpr Vec3 horizontal() const { return {.x = x, .y = y}; }
    [[nodiscard]] float horizontalLength() const { return __builtin_sqrtf((x * x) + (y * y)); }

    /* The same direction, one metre long. No direction stays none. */
    [[nodiscard]] Vec3 normalized() const {
        const float size = length();
        return size > 0.0F ? *this * (1.0F / size) : Vec3{};
    }

    /* The cosine of the angle between two directions that are one metre long. */
    [[nodiscard]] constexpr float dot(const Vec3 &other) const { return (x * other.x) + (y * other.y) + (z * other.z); }

    [[nodiscard]] constexpr float distanceSquared(const Vec3 &other) const { return (*this - other).lengthSquared(); }
    [[nodiscard]] float distance(const Vec3 &other) const { return (*this - other).length(); }
};

/* The game's name for a person, vehicle or object. An empty one stands for nothing. */
struct Handle {
    uint64_t lo = 0;
    uint64_t hi = 0;

    explicit constexpr operator bool() const { return lo != 0; }
    friend constexpr bool operator==(const Handle &a, const Handle &b) = default;
};

/* The allowed values of a whole-number setting or menu item. */
struct IntRange {
    int32_t min = 0;
    int32_t max = 0;
    int32_t step = 1;
    int32_t initial = 0;
};

struct FloatRange {
    float min = 0.0F;
    float max = 0.0F;
    float step = 1.0F;
    float initial = 0.0F;
    int32_t decimals = 0; /* shown after the point */
};

/* Colors are 0xRRGGBB. This is in their place where there is none. */
inline constexpr uint32_t noColor = UINT32_MAX;

/* The number of elements in an array. */
template <typename T, size_t size> constexpr int32_t count(const T (& /*array*/)[size]) {
    return static_cast<int32_t>(size);
}

/* A view of some elements that are kept elsewhere, such as an array. */
template <typename T> class List {
  public:
    constexpr List() = default;
    constexpr List(T *first, int32_t size) : first_(first), size_(size) {}

    template <size_t size>
    explicit(false) constexpr List(T (&array)[size]) : first_(array), size_(static_cast<int32_t>(size)) {}

    /* One whose elements can be changed also works where they are only read. */
    template <typename Changeable>
        requires(__is_same(T, const Changeable))
    explicit(false) constexpr List(const List<Changeable> &list) : first_(list.begin()), size_(list.size()) {}

    [[nodiscard]] constexpr int32_t size() const { return size_; }
    [[nodiscard]] constexpr bool contains(int32_t index) const { return index >= 0 && index < size_; }
    constexpr T &operator[](int32_t index) const { return first_[index]; }

    [[nodiscard]] constexpr T *begin() const { return first_; }
    [[nodiscard]] constexpr T *end() const { return first_ + size_; }

  private:
    T *first_ = nullptr;
    int32_t size_ = 0;
};

/* The names of a choice: an array of texts that ends with nullptr. */
class Names {
  public:
    constexpr Names() = default;
    explicit(false) constexpr Names(const char *const *first) : first_(first) {}

    [[nodiscard]] constexpr int32_t size() const {
        int32_t size = 0;
        while (first_[size]) {
            size++;
        }
        return size;
    }

    [[nodiscard]] constexpr bool contains(int32_t index) const { return index >= 0 && index < size(); }
    constexpr const char *operator[](int32_t index) const { return first_[index]; }

  private:
    const char *const *first_ = nullptr;
};

template <typename T> constexpr T clamp(T value, T min, T max) {
    if (value < min) {
        return min;
    }
    return value > max ? max : value;
}

} // namespace ol
