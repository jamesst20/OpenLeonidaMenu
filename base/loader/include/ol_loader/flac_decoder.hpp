#pragma once

#include <memory>
#include <string>

#include "ol_loader/song.hpp"

namespace ol::loader {

/* Nothing when it is not a FLAC file. */
std::unique_ptr<SongDecoder> openFlac(const std::string &path);

} // namespace ol::loader
