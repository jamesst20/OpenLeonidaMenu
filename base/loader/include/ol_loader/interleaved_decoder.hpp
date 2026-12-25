#pragma once

#include <vector>

#include "ol_loader/song.hpp"

namespace ol::loader {

/* For files whose decoder writes one value for each channel in turn, from -1 to 1. */
class InterleavedDecoder : public SongDecoder {
  public:
    size_t read(std::span<Sample> out) final {
        const size_t step = channels();
        const size_t right = rightChannel();
        values_.resize(out.size() * step);
        const size_t count = readValues(values_);
        for (size_t i = 0; i < count; i++) {
            const float *const frame = values_.data() + (i * step);
            out[i] = {.left = frame[0], .right = frame[right]};
        }
        return count;
    }

  protected:
    [[nodiscard]] virtual size_t channels() const = 0;
    [[nodiscard]] virtual size_t rightChannel() const { return channels() > 1 ? 1 : 0; }

    /* Fills as much of it as it can, and returns how many samples that is for each channel. */
    virtual size_t readValues(std::span<float> out) = 0;

  private:
    std::vector<float> values_;
};

} // namespace ol::loader
