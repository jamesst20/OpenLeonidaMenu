#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

struct WaveFormat {
    uint16_t kind = 1;
    uint16_t channels = 2;
    uint32_t rate = 48000;
};

/* The bytes of a WAV file. */
inline std::string waveFile(const WaveFormat &format, const std::vector<int16_t> &samples) {
    std::string file;
    const auto add = [&file](auto value) { file.append(reinterpret_cast<const char *>(&value), sizeof value); };
    const auto size = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
    const auto frameSize = static_cast<uint16_t>(format.channels * sizeof(int16_t));
    file += "RIFF";
    add(uint32_t{0});
    file += "WAVELIST";
    add(uint32_t{3});
    file += "abc_"; /* a part with an odd size has one more byte */
    file += "fmt ";
    add(uint32_t{16});
    add(format.kind);
    add(format.channels);
    add(format.rate);
    add(format.rate * frameSize);
    add(frameSize);
    add(uint16_t{16});
    file += "data";
    add(size);
    file.append(reinterpret_cast<const char *>(samples.data()), size);
    return file;
}

/* A folder that is gone after the test. */
class SongFolder {
  public:
    SongFolder() {
        static int number = 0;
        folder_ = std::filesystem::temp_directory_path() /
                  ("ol_songs_" + std::to_string(getpid()) + "_" + std::to_string(number++));
        std::filesystem::create_directory(folder_);
    }
    ~SongFolder() { std::filesystem::remove_all(folder_); }
    SongFolder(const SongFolder &) = delete;
    SongFolder &operator=(const SongFolder &) = delete;

    [[nodiscard]] std::string path() const { return folder_.string(); }
    [[nodiscard]] std::string path(const std::string &name) const { return (folder_ / name).string(); }

    void write(const std::string &name, const std::string &bytes) const {
        std::ofstream(folder_ / name, std::ios::binary) << bytes;
    }
    void write(const std::string &name, const WaveFormat &format, const std::vector<int16_t> &samples) const {
        write(name, waveFile(format, samples));
    }

  private:
    std::filesystem::path folder_;
};
