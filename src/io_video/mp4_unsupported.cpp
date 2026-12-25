// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

#include "io_video/writers.h"

namespace construe::video::detail {

Result<std::unique_ptr<VideoWriter>> openMp4(const std::string&, int, int, const VideoOptions&) {
    return Error("VIDEO_FORMAT_NOT_SUPPORTED").with("name", std::string("mp4"));
}

}
