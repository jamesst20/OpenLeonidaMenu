#pragma once

#include "ol/ol.hpp"

/* A list with room for a fixed number of elements. */
template <typename T, int32_t most> class FixedList {
  public:
    /* Returns false when it is full. */
    bool add(const T &element) {
        if (isFull()) {
            return false;
        }
        elements_[size_++] = element;
        return true;
    }

    /* Moves the ones from there on further back. Returns false when it is full. */
    bool insert(int32_t index, const T &element) {
        if (isFull()) {
            return false;
        }
        for (int32_t i = size_; i > index; i--) {
            elements_[i] = elements_[i - 1];
        }
        elements_[index] = element;
        size_++;
        return true;
    }

    /* The others keep their order. */
    void remove(int32_t index) {
        size_--;
        for (int32_t i = index; i < size_; i++) {
            elements_[i] = elements_[i + 1];
        }
    }

    void clear() { size_ = 0; }

    [[nodiscard]] bool has(const T &element) const {
        // NOLINTNEXTLINE(readability-use-anyofallof): there is no standard library here
        for (const T &other : *this) {
            if (other == element) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] int32_t size() const { return size_; }
    [[nodiscard]] bool isEmpty() const { return size_ == 0; }
    [[nodiscard]] bool isFull() const { return size_ == most; }

    T &operator[](int32_t index) { return elements_[index]; }
    const T &operator[](int32_t index) const { return elements_[index]; }

    T *begin() { return elements_; }
    T *end() { return elements_ + size_; }
    [[nodiscard]] const T *begin() const { return elements_; }
    [[nodiscard]] const T *end() const { return elements_ + size_; }

    // NOLINTNEXTLINE(misc-explicit-constructor): meant to happen by itself
    explicit(false) operator ol::List<const T>() const { return {elements_, size_}; }

  private:
    T elements_[most] = {};
    int32_t size_ = 0;
};
