#pragma once

#include <memory>
#include <string>

#include "ol_loader/song.hpp"

namespace ol::loader {

/* Nothing when it is not an Ogg Vorbis file. */
std::unique_ptr<SongDecoder> openVorbis(const std::string &path);

} // namespace ol::loader
