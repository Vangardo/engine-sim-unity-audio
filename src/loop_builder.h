// Copyright (c) 2026 Vangardo
// SPDX-License-Identifier: MIT

#pragma once

#include <cstdint>
#include <vector>

struct SeamlessLoop {
    std::vector<int16_t> samples;
    double score = 0.0;
    double seamError = 1.0;
    int sourceStart = 0;
    int sourceEnd = 0;
};

SeamlessLoop buildSeamlessLoop(
    const std::vector<int16_t> &source,
    int sampleRate,
    double rpm);
