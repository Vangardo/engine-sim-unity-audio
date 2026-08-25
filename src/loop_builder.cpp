// Copyright (c) 2026 Vangardo
// SPDX-License-Identifier: MIT

#include "loop_builder.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {

double candidateError(
    const std::vector<int16_t> &source,
    int start,
    int end,
    int window)
{
    double difference = 0.0;
    double energy = 1.0;
    for (int offset = -window; offset <= window; ++offset) {
        const double a = source[start + offset];
        const double b = source[end + offset];
        difference += std::abs(a - b);
        energy += std::abs(a) + std::abs(b);
    }

    const double valueJump = std::abs(
        static_cast<double>(source[end - 1]) - source[start]);
    const double derivativeA = source[start + 1] - source[start];
    const double derivativeB = source[end] - source[end - 1];
    const double derivativeJump = std::abs(derivativeA - derivativeB);
    return difference / energy
        + valueJump / 32768.0 * 0.35
        + derivativeJump / 65536.0 * 0.2;
}

void smoothCircularBoundary(std::vector<int16_t> &loop, int width) {
    width = std::min(width, static_cast<int>(loop.size() / 8));
    if (width < 2) return;

    const int last = static_cast<int>(loop.size()) - 1;
    for (int distance = 0; distance < width; ++distance) {
        const int firstIndex = distance;
        const int lastIndex = last - distance;
        const double inward = static_cast<double>(distance) / (width - 1);
        const double boundaryBlend = 0.5 * (1.0 + std::cos(inward * 3.141592653589793));
        const double average = 0.5 * (
            static_cast<double>(loop[firstIndex]) + loop[lastIndex]);
        loop[firstIndex] = static_cast<int16_t>(std::lround(
            loop[firstIndex] * (1.0 - boundaryBlend) + average * boundaryBlend));
        loop[lastIndex] = static_cast<int16_t>(std::lround(
            loop[lastIndex] * (1.0 - boundaryBlend) + average * boundaryBlend));
    }
}

double measureSeam(const std::vector<int16_t> &loop) {
    if (loop.size() < 4) return 1.0;
    const double jump = std::abs(
        static_cast<double>(loop.back()) - loop.front()) / 65536.0;
    const double before = loop.back() - loop[loop.size() - 2];
    const double after = loop[1] - loop.front();
    const double derivative = std::abs(before - after) / 65536.0;
    return std::clamp(jump * 0.65 + derivative * 0.35, 0.0, 1.0);
}

} // namespace

SeamlessLoop buildSeamlessLoop(
    const std::vector<int16_t> &source,
    int sampleRate,
    double rpm)
{
    if (sampleRate <= 0 || rpm <= 0.0
        || source.size() < static_cast<size_t>(sampleRate)) {
        throw std::runtime_error("Not enough stable audio to build a loop");
    }

    const double cycleSeconds = 120.0 / rpm;
    const int cycleCount = std::max(1, static_cast<int>(std::lround(0.9 / cycleSeconds)));
    const int baseLength = static_cast<int>(std::lround(
        cycleCount * cycleSeconds * sampleRate));
    const int window = std::max(48, sampleRate / 500);
    const int margin = std::max(window + 2, sampleRate / 5);
    const int startLimit = std::min(
        static_cast<int>(source.size()) - baseLength - margin,
        sampleRate);
    if (startLimit <= margin) {
        throw std::runtime_error("Stable capture is too short for requested RPM");
    }

    double bestError = std::numeric_limits<double>::max();
    int bestStart = margin;
    int bestEnd = margin + baseLength;
    for (int start = margin; start < startLimit; start += 32) {
        for (int adjustment = -12; adjustment <= 12; ++adjustment) {
            const int end = start + baseLength + adjustment;
            if (end + window >= static_cast<int>(source.size())) continue;
            const double error = candidateError(source, start, end, window);
            if (error < bestError) {
                bestError = error;
                bestStart = start;
                bestEnd = end;
            }
        }
    }

    SeamlessLoop result;
    result.sourceStart = bestStart;
    result.sourceEnd = bestEnd;
    result.samples.assign(source.begin() + bestStart, source.begin() + bestEnd);
    smoothCircularBoundary(result.samples, std::max(32, sampleRate / 200));
    result.seamError = measureSeam(result.samples);
    result.score = std::clamp(1.0 - bestError * 1.8 - result.seamError, 0.0, 1.0);
    return result;
}
