// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <optional>

namespace bf {
class Vfs;
std::optional<unsigned> frontFeedbackPatch(std::string_view function);

class FrontFeedback {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    FrontFeedback();
    ~FrontFeedback();
    bool configure(Vfs&,float masterVolume);
    bool play(std::string_view function);
    void stop();
    std::string lastError()const;
};
}
