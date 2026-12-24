#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/music_box.hpp"

/* Songs from files, turned into what the game plays. */

namespace ol::loader {

/* From -1 to 1. */
struct Sample {
    float left = 0.0F;
    float right = 0.0F;
};

/* Reads one kind of file. */
class SongDecoder {
  public:
    SongDecoder() = default;
    virtual ~SongDecoder() = default;
    SongDecoder(const SongDecoder &) = delete;
    SongDecoder &operator=(const SongDecoder &) = delete;

    /* Returns how many there were, which is only 0 at the end of the song. */
    virtual size_t read(std::span<Sample> out) = 0;

    [[nodiscard]] virtual uint32_t rate() const = 0; /* samples per second */
    [[nodiscard]] virtual uint64_t size() const = 0; /* in samples, 0 when it is not known */
};

/* A song at the rate of the game. */
class Song {
  public:
    /* Nothing when the file is damaged or of a kind that is not supported. */
    static std::optional<Song> open(const std::string &path);

    /* Returns how much it wrote, which is less than asked for at the end of the song. */
    size_t read(std::span<SoundFrame> out);

    [[nodiscard]] uint32_t seconds() const;

  private:
    explicit Song(std::unique_ptr<SongDecoder> decoder);

    Sample nextSample();
    void step();
    [[nodiscard]] Sample between() const;

    std::unique_ptr<SongDecoder> decoder_;
    std::vector<Sample> block_;
    size_t blockSize_ = 0;
    size_t blockPlace_ = 0;
    std::array<Sample, 4> around_ = {}; /* the place is between the two in the middle */
    double place_ = 0.0;
    uint32_t missing_ = 0; /* samples that were asked for after the end */
};

/* The songs in a folder, sorted by name. Those of kinds that are not supported are left out. */
std::vector<std::string> songsIn(const std::string &folder);

} // namespace ol::loader
