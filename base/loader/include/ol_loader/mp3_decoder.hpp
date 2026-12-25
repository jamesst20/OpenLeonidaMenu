#pragma once

#include <memory>
#include <string>

#include "ol_loader/song.hpp"

namespace ol::loader {

/* Nothing when it is not an MP3 file. */
std::unique_ptr<SongDecoder> openMp3(const std::string &path);

} // namespace ol::loader
