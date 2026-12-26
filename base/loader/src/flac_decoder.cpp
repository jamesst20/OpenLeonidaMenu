#include "ol_loader/flac_decoder.hpp"

#include "ol_loader/interleaved_decoder.hpp"

#define DR_FLAC_IMPLEMENTATION
#include <dr_flac/dr_flac.h>

namespace ol::loader {

namespace {

struct CloseFlac {
    void operator()(drflac *flac) const { drflac_close(flac); }
};

using Flac = std::unique_ptr<drflac, CloseFlac>;

class FlacDecoder final : public InterleavedDecoder {
  public:
    explicit FlacDecoder(Flac flac) : flac_(std::move(flac)) {}

    [[nodiscard]] uint32_t rate() const override { return flac_->sampleRate; }
    [[nodiscard]] uint64_t size() const override { return flac_->totalPCMFrameCount; }

  protected:
    [[nodiscard]] size_t channels() const override { return flac_->channels; }

    size_t readValues(std::span<float> out) override {
        return drflac_read_pcm_frames_f32(flac_.get(), out.size() / channels(), out.data());
    }

  private:
    Flac flac_;
};

} // namespace

std::unique_ptr<SongDecoder> openFlac(const std::string &path) {
    Flac flac(drflac_open_file(path.c_str(), nullptr));
    const bool isUsable = flac && flac->sampleRate > 0 && flac->channels > 0;
    return isUsable ? std::make_unique<FlacDecoder>(std::move(flac)) : nullptr;
}

} // namespace ol::loader
