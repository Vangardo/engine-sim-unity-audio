// Copyright (c) 2026 Vangardo
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace wav_io {

struct Pcm16 {
    int sampleRate = 0;
    std::vector<int16_t> samples;
};

Pcm16 readMono16(const std::filesystem::path &path);
void writeMono16(
    const std::filesystem::path &path,
    int sampleRate,
    const std::vector<int16_t> &samples);

} // namespace wav_io
