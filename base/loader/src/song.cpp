#include "ol_loader/song.hpp"

#include "ol_loader/flac_decoder.hpp"
#include "ol_loader/mp3_decoder.hpp"
#include "ol_loader/vorbis_decoder.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string_view>

#include <dirent.h>

namespace ol::loader {

namespace {

struct CloseFile {
    void operator()(FILE *file) const { std::fclose(file); }
};

using File = std::unique_ptr<FILE, CloseFile>;

template <typename T> bool readValue(FILE *file, T &out) {
    return std::fread(&out, sizeof out, 1, file) == 1;
}

/* --- WAV ------------------------------------------------------------------------------------- */

class WaveDecoder final : public SongDecoder {
  public:
    static std::unique_ptr<SongDecoder> open(const std::string &path) {
        auto decoder = std::unique_ptr<WaveDecoder>(new WaveDecoder(File(std::fopen(path.c_str(), "rb"))));
        return decoder->file_ && decoder->readHeader() ? std::move(decoder) : nullptr;
    }

    size_t read(std::span<Sample> out) override {
        const size_t wanted = std::min<uint64_t>(out.size(), left_);
        bytes_.resize(wanted * format_.frameSize);
        const size_t count = std::fread(bytes_.data(), format_.frameSize, wanted, file_.get());
        const size_t right = format_.channels > 1 ? sampleSize() : 0;
        for (size_t i = 0; i < count; i++) {
            const uint8_t *const frame = bytes_.data() + (i * format_.frameSize);
            out[i] = {.left = sampleAt(frame), .right = sampleAt(frame + right)};
        }
        left_ = count == wanted ? left_ - count : 0;
        return count;
    }

    [[nodiscard]] uint32_t rate() const override { return format_.rate; }
    [[nodiscard]] uint64_t size() const override { return size_; }

  private:
    enum class Kind : uint16_t { Whole = 1, Float = 3, Extended = 0xfffe };

    struct Format {
        Kind kind;
        uint16_t channels;
        uint32_t rate;
        uint32_t bytesPerSecond;
        uint16_t frameSize;
        uint16_t bits;
    };

    struct Part {
        std::array<char, 4> name;
        uint32_t size;
    };

    explicit WaveDecoder(File file) : file_(std::move(file)) {}

    [[nodiscard]] size_t sampleSize() const { return format_.bits / 8U; }

    bool readHeader() {
        std::array<char, 12> start = {};
        if (!readValue(file_.get(), start) || std::string_view(start.data(), 4) != "RIFF" ||
            std::string_view(start.data() + 8, 4) != "WAVE") {
            return false;
        }
        Part part = {};
        bool hasFormat = false;
        while (readValue(file_.get(), part)) {
            const std::string_view name(part.name.data(), part.name.size());
            if (name == "data") {
                if (!hasFormat || !isSupported()) {
                    return false;
                }
                size_ = part.size / format_.frameSize;
                left_ = size_;
                return true;
            }
            const long next = std::ftell(file_.get()) + static_cast<long>(part.size) + static_cast<long>(part.size % 2);
            if (name == "fmt ") {
                hasFormat = readFormat(part.size);
            }
            if (std::fseek(file_.get(), next, SEEK_SET) != 0) {
                return false;
            }
        }
        return false;
    }

    bool readFormat(uint32_t size) {
        struct Extension {
            uint16_t size;
            uint16_t bits;
            uint32_t speakers;
            Kind kind;
        };
        if (size < sizeof format_ || !readValue(file_.get(), format_)) {
            return false;
        }
        Extension extension = {};
        if (format_.kind == Kind::Extended && size >= sizeof format_ + sizeof extension) {
            if (!readValue(file_.get(), extension)) {
                return false;
            }
            format_.kind = extension.kind;
        }
        return true;
    }

    [[nodiscard]] bool isSupported() const {
        constexpr uint32_t slowest = 8000;
        constexpr uint32_t fastest = 384000;
        const bool isWhole =
            format_.kind == Kind::Whole && (format_.bits == 16 || format_.bits == 24 || format_.bits == 32);
        const bool isFloat = format_.kind == Kind::Float && format_.bits == 32;
        return (isWhole || isFloat) && format_.channels > 0 && format_.rate >= slowest && format_.rate <= fastest &&
               format_.frameSize == format_.channels * sampleSize();
    }

    [[nodiscard]] float sampleAt(const uint8_t *bytes) const {
        constexpr float loudest = 2147483648.0F;
        if (format_.kind == Kind::Float) {
            float sample = 0.0F;
            std::memcpy(&sample, bytes, sizeof sample);
            return sample;
        }
        /* The highest bytes of the number. The file has the lowest one first. */
        uint32_t number = 0;
        std::memcpy(reinterpret_cast<uint8_t *>(&number) + sizeof number - sampleSize(), bytes, sampleSize());
        return static_cast<float>(static_cast<int32_t>(number)) / loudest;
    }

    File file_;
    Format format_ = {};
    uint64_t size_ = 0;
    uint64_t left_ = 0;
    std::vector<uint8_t> bytes_;
};

/* --- The kinds of files ---------------------------------------------------------------------- */

struct FileKind {
    std::string_view ending;
    std::unique_ptr<SongDecoder> (*open)(const std::string &path);
};

constexpr FileKind kinds[] = {
    {.ending = ".wav", .open = WaveDecoder::open},
    {.ending = ".mp3", .open = openMp3},
    {.ending = ".flac", .open = openFlac},
    {.ending = ".ogg", .open = openVorbis},
};

bool isSameLetter(char a, char b) {
    return std::tolower(static_cast<uint8_t>(a)) == std::tolower(static_cast<uint8_t>(b));
}

const FileKind *kindOf(std::string_view name) {
    const auto *const kind = std::ranges::find_if(kinds, [name](const FileKind &each) {
        return name.size() > each.ending.size() &&
               std::ranges::equal(name.substr(name.size() - each.ending.size()), each.ending, isSameLetter);
    });
    return kind != std::end(kinds) ? kind : nullptr;
}

} // namespace

/* --- At the rate of the game ----------------------------------------------------------------- */

std::optional<Song> Song::open(const std::string &path) {
    const FileKind *const kind = kindOf(path);
    std::unique_ptr<SongDecoder> decoder = kind ? kind->open(path) : nullptr;
    return decoder ? std::optional(Song(std::move(decoder))) : std::nullopt;
}

Song::Song(std::unique_ptr<SongDecoder> decoder) : decoder_(std::move(decoder)), block_(1024) {
    for (size_t i = 1; i < around_.size(); i++) {
        around_[i] = nextSample();
    }
}

Sample Song::nextSample() {
    if (blockPlace_ == blockSize_) {
        blockPlace_ = 0;
        blockSize_ = decoder_->read(block_);
    }
    if (blockPlace_ == blockSize_) {
        missing_++;
        return {};
    }
    return block_[blockPlace_++];
}

void Song::step() {
    place_ += static_cast<double>(decoder_->rate()) / MusicBox::rate;
    for (; place_ >= 1.0; place_ -= 1.0) {
        std::shift_left(around_.begin(), around_.end(), 1);
        around_.back() = nextSample();
    }
}

/* A smooth curve through the four samples. */
Sample Song::between() const {
    const auto part = static_cast<float>(place_);
    const auto curve = [this, part](float Sample::*side) {
        const float before = around_[0].*side;
        const float from = around_[1].*side;
        const float to = around_[2].*side;
        const float after = around_[3].*side;
        const float slope = (to - before) / 2;
        const float square = before - (2.5F * from) + (2 * to) - (after / 2);
        const float cube = ((after - before) / 2) + (1.5F * (from - to));
        return (((((cube * part) + square) * part) + slope) * part) + from;
    };
    return {.left = curve(&Sample::left), .right = curve(&Sample::right)};
}

size_t Song::read(std::span<SoundFrame> out) {
    constexpr uint32_t mostMissing = 2; /* with one more, there is no sample at the place itself */
    constexpr float loudest = 32767.0F;
    const auto whole = [](float sample) {
        return static_cast<int16_t>(std::lround(std::clamp(sample, -1.0F, 1.0F) * loudest));
    };
    size_t count = 0;
    for (; count < out.size() && missing_ <= mostMissing; count++) {
        const Sample sample = between();
        out[count] = {.left = whole(sample.left), .right = whole(sample.right)};
        step();
    }
    return count;
}

uint32_t Song::seconds() const {
    return static_cast<uint32_t>(decoder_->size() / decoder_->rate());
}

std::vector<std::string> songsIn(const std::string &folder) {
    std::vector<std::string> names;
    if (DIR *const directory = opendir(folder.c_str())) {
        while (const dirent *const entry = readdir(directory)) {
            const std::string name = entry->d_name;
            if (!name.starts_with('.') && kindOf(name)) {
                names.push_back(name);
            }
        }
        closedir(directory);
    }
    std::ranges::sort(names, [](const std::string &a, const std::string &b) {
        return std::ranges::lexicographical_compare(a, b, [](char x, char y) {
            return std::tolower(static_cast<uint8_t>(x)) < std::tolower(static_cast<uint8_t>(y));
        });
    });
    return names;
}

} // namespace ol::loader
