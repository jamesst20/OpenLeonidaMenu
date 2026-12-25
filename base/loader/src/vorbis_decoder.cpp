#include "ol_loader/vorbis_decoder.hpp"

#include "ol_loader/interleaved_decoder.hpp"

#define STB_VORBIS_NO_PUSHDATA_API
#include <stb_vorbis/stb_vorbis.c>

namespace ol::loader {

namespace {

struct CloseVorbis {
    void operator()(stb_vorbis *vorbis) const { stb_vorbis_close(vorbis); }
};

using Vorbis = std::unique_ptr<stb_vorbis, CloseVorbis>;

class VorbisDecoder final : public InterleavedDecoder {
  public:
    explicit VorbisDecoder(Vorbis vorbis)
        : vorbis_(std::move(vorbis)), info_(stb_vorbis_get_info(vorbis_.get())),
          size_(stb_vorbis_stream_length_in_samples(vorbis_.get())) {}

    [[nodiscard]] uint32_t rate() const override { return info_.sample_rate; }
    [[nodiscard]] uint64_t size() const override { return size_; }

  protected:
    [[nodiscard]] size_t channels() const override { return static_cast<size_t>(info_.channels); }

    /* With a speaker in the middle, that one comes before the right one. */
    [[nodiscard]] size_t rightChannel() const override {
        const bool hasMiddle = info_.channels == 3 || info_.channels > 4;
        return hasMiddle ? 2 : InterleavedDecoder::rightChannel();
    }

    size_t readValues(std::span<float> out) override {
        const int count = stb_vorbis_get_samples_float_interleaved(vorbis_.get(), info_.channels, out.data(),
                                                                   static_cast<int>(out.size()));
        return count > 0 ? static_cast<size_t>(count) : 0;
    }

  private:
    Vorbis vorbis_;
    stb_vorbis_info info_;
    uint64_t size_;
};

} // namespace

std::unique_ptr<SongDecoder> openVorbis(const std::string &path) {
    int error = 0;
    Vorbis vorbis(stb_vorbis_open_filename(path.c_str(), &error, nullptr));
    const bool isUsable = vorbis && vorbis->sample_rate > 0 && vorbis->channels > 0;
    return isUsable ? std::make_unique<VorbisDecoder>(std::move(vorbis)) : nullptr;
}

} // namespace ol::loader
