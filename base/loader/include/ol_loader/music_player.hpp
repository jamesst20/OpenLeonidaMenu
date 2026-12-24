#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ol_loader/process.hpp"
#include "ol_loader/song.hpp"

namespace ol::loader {

/* Plays the songs that the core asks for, through the MusicBox in the game. */
class MusicPlayer {
  public:
    MusicPlayer(const Process &process, uint64_t box, std::string folder);

    /* Call it often enough while it plays, or the music stops for a moment. */
    void poll();
    [[nodiscard]] bool isPlaying() const { return song_.has_value(); }

  private:
    void readFolder(uint32_t number);
    void start(const MusicBox::Wanted &wanted);
    void fill(uint32_t framesRead);
    bool writeFrames(std::span<const SoundFrame> frames);
    void tell(MusicBox::SongState state);
    template <typename T> [[nodiscard]] bool write(size_t place, const T &value) const;

    Process process_;
    uint64_t box_;
    std::string folder_;
    std::vector<std::string> files_;
    std::optional<Song> song_;
    MusicBox::Answer answer_ = {};
    uint32_t framesWritten_ = 0;
    std::optional<uint32_t> list_; /* the last one that was read */
};

} // namespace ol::loader
