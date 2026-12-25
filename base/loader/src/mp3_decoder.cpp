#include "ol_loader/mp3_decoder.hpp"

#define DR_MP3_IMPLEMENTATION
#include <dr_mp3/dr_mp3.h>

namespace ol::loader {

namespace {

class Mp3Decoder final : public SongDecoder {
  public:
    explicit Mp3Decoder(const std::string &path) : isOpen_(drmp3_init_file(&mp3_, path.c_str(), nullptr) != 0) {
        size_ = isOpen_ ? drmp3_get_pcm_frame_count(&mp3_) : 0;
    }

    ~Mp3Decoder() override {
        if (isOpen_) {
            drmp3_uninit(&mp3_);
        }
    }

    Mp3Decoder(const Mp3Decoder &) = delete;
    Mp3Decoder &operator=(const Mp3Decoder &) = delete;

    [[nodiscard]] bool isOpen() const { return isOpen_; }

    size_t read(std::span<Sample> out) override {
        const size_t channels = mp3_.channels;
        values_.resize(out.size() * channels);
        const size_t count = drmp3_read_pcm_frames_f32(&mp3_, out.size(), values_.data());
        for (size_t i = 0; i < count; i++) {
            const float *const frame = values_.data() + (i * channels);
            out[i] = {.left = frame[0], .right = frame[channels - 1]};
        }
        return count;
    }

    [[nodiscard]] uint32_t rate() const override { return mp3_.sampleRate; }
    [[nodiscard]] uint64_t size() const override { return size_; }

  private:
    drmp3 mp3_ = {};
    bool isOpen_;
    uint64_t size_ = 0;
    std::vector<float> values_;
};

} // namespace

std::unique_ptr<SongDecoder> openMp3(const std::string &path) {
    auto decoder = std::make_unique<Mp3Decoder>(path);
    return decoder->isOpen() ? std::move(decoder) : nullptr;
}

} // namespace ol::loader
