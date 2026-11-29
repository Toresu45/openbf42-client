// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dds.hpp"
#include <memory>

namespace bf {
class FrontMovie {
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::string error_;
public:
    FrontMovie();
    ~FrontMovie();
    bool open(const std::filesystem::path& path);
    void close();
    double duration() const;
    bool hasAudio() const;
    // The returned image remains valid until the next frame/open/close call.
    // An unchanged timestamp or an unavailable movie returns nullptr.
    const Image* frame(double elapsedSeconds);
    const std::string& lastError() const { return error_; }
};
}
