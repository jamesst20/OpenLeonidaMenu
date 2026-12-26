#include "ol_loader/mp3_decoder.hpp"

#include "ol_loader/interleaved_decoder.hpp"

#define DR_MP3_IMPLEMENTATION
#include <dr_mp3/dr_mp3.h>

namespace ol::loader {

namespace {

class Mp3Decoder final : public InterleavedDecoder {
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
    [[nodiscard]] uint32_t rate() const override { return mp3_.sampleRate; }
    [[nodiscard]] uint64_t size() const override { return size_; }

  protected:
    [[nodiscard]] size_t channels() const override { return mp3_.channels; }

    size_t readValues(std::span<float> out) override {
        return drmp3_read_pcm_frames_f32(&mp3_, out.size() / channels(), out.data());
    }

  private:
    drmp3 mp3_ = {};
    bool isOpen_;
    uint64_t size_ = 0;
};

} // namespace

std::unique_ptr<SongDecoder> openMp3(const std::string &path) {
    auto decoder = std::make_unique<Mp3Decoder>(path);
    return decoder->isOpen() ? std::move(decoder) : nullptr;
}

} // namespace ol::loader
