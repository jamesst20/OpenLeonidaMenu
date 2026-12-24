#pragma once

#include "common/fixed_list.hpp"

/* People, vehicles or objects that the menu made and keeps track of, the oldest first. */
template <typename T, int32_t most> class Spawned {
  public:
    /* When it is full, the oldest one is removed from the world. */
    void add(const T &entity) {
        forgetGone();
        if (entities_.isFull()) {
            remove(0);
        }
        entities_.add(entity);
    }

    /* Forgets those that are gone. Call it before going through them. */
    void forgetGone() {
        for (int32_t i = entities_.size() - 1; i >= 0; i--) {
            if (!entities_[i]) {
                entities_.remove(i);
            }
        }
    }

    void forgetAll() { entities_.clear(); }

    /* It stays in the world. */
    void forget(const T &entity) {
        for (int32_t i = size() - 1; i >= 0; i--) {
            if (entities_[i] == entity) {
                entities_.remove(i);
            }
        }
    }

    /* These take them out of the world. They return false when there was nothing. */
    bool remove(int32_t index) {
        if (index < 0 || index >= size()) {
            return false;
        }
        const bool removed = entities_[index].remove();
        entities_.remove(index);
        return removed;
    }

    bool removeLast() {
        forgetGone();
        return remove(size() - 1);
    }

    bool removeAll() {
        bool any = false;
        while (!isEmpty()) {
            any |= remove(size() - 1);
        }
        return any;
    }

    [[nodiscard]] bool has(const T &entity) const { return entities_.has(entity); }
    [[nodiscard]] int32_t size() const { return entities_.size(); }
    [[nodiscard]] bool isEmpty() const { return entities_.isEmpty(); }

    [[nodiscard]] const T &operator[](int32_t index) const { return entities_[index]; }
    [[nodiscard]] const T *begin() const { return entities_.begin(); }
    [[nodiscard]] const T *end() const { return entities_.end(); }

    // NOLINTNEXTLINE(misc-explicit-constructor): meant to happen by itself
    explicit(false) operator ol::List<const T>() const { return entities_; }

  private:
    FixedList<T, most> entities_;
};
