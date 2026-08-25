// Copyright (c) 2026 Vangardo
// SPDX-License-Identifier: MIT

#include "wav_io.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>

namespace {

uint16_t readU16(std::istream &input) {
    uint8_t bytes[2]{};
    input.read(reinterpret_cast<char *>(bytes), 2);
    return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

uint32_t readU32(std::istream &input) {
    uint8_t bytes[4]{};
    input.read(reinterpret_cast<char *>(bytes), 4);
    return static_cast<uint32_t>(bytes[0])
        | (static_cast<uint32_t>(bytes[1]) << 8)
        | (static_cast<uint32_t>(bytes[2]) << 16)
        | (static_cast<uint32_t>(bytes[3]) << 24);
}

void writeU16(std::ostream &output, uint16_t value) {
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value & 0xff),
        static_cast<uint8_t>((value >> 8) & 0xff)};
    output.write(reinterpret_cast<const char *>(bytes), 2);
}

void writeU32(std::ostream &output, uint32_t value) {
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value & 0xff),
        static_cast<uint8_t>((value >> 8) & 0xff),
        static_cast<uint8_t>((value >> 16) & 0xff),
        static_cast<uint8_t>((value >> 24) & 0xff)};
    output.write(reinterpret_cast<const char *>(bytes), 4);
}

} // namespace

wav_io::Pcm16 wav_io::readMono16(const std::filesystem::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Could not open WAV: " + path.string());
    }

    char riff[4]{};
    input.read(riff, 4);
    readU32(input);
    char wave[4]{};
    input.read(wave, 4);
    if (std::memcmp(riff, "RIFF", 4) != 0
        || std::memcmp(wave, "WAVE", 4) != 0) {
        throw std::runtime_error("Not a RIFF/WAVE file: " + path.string());
    }

    uint16_t format = 0;
    uint16_t channels = 0;
    uint16_t bits = 0;
    uint32_t sampleRate = 0;
    std::vector<uint8_t> data;
    while (input && (format == 0 || data.empty())) {
        char id[4]{};
        input.read(id, 4);
        if (!input) break;
        const uint32_t size = readU32(input);
        if (std::memcmp(id, "fmt ", 4) == 0) {
            format = readU16(input);
            channels = readU16(input);
            sampleRate = readU32(input);
            readU32(input);
            readU16(input);
            bits = readU16(input);
            if (size > 16) input.seekg(size - 16, std::ios::cur);
        }
        else if (std::memcmp(id, "data", 4) == 0) {
            data.resize(size);
            input.read(reinterpret_cast<char *>(data.data()), size);
        }
        else {
            input.seekg(size, std::ios::cur);
        }
        if ((size & 1U) != 0) input.seekg(1, std::ios::cur);
    }

    if (format != 1 || channels == 0 || bits != 16 || data.empty()) {
        throw std::runtime_error("Only 16-bit PCM WAV is supported: " + path.string());
    }

    const size_t frameCount = data.size() / (channels * sizeof(int16_t));
    Pcm16 result;
    result.sampleRate = static_cast<int>(sampleRate);
    result.samples.resize(frameCount);
    const auto *source = reinterpret_cast<const int16_t *>(data.data());
    for (size_t frame = 0; frame < frameCount; ++frame) {
        int sum = 0;
        for (uint16_t channel = 0; channel < channels; ++channel) {
            sum += source[frame * channels + channel];
        }
        result.samples[frame] = static_cast<int16_t>(sum / channels);
    }
    return result;
}

void wav_io::writeMono16(
    const std::filesystem::path &path,
    int sampleRate,
    const std::vector<int16_t> &samples)
{
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        throw std::runtime_error("Could not write WAV: " + path.string());
    }

    const uint32_t dataBytes = static_cast<uint32_t>(samples.size() * sizeof(int16_t));
    output.write("RIFF", 4);
    writeU32(output, 36 + dataBytes);
    output.write("WAVE", 4);
    output.write("fmt ", 4);
    writeU32(output, 16);
    writeU16(output, 1);
    writeU16(output, 1);
    writeU32(output, static_cast<uint32_t>(sampleRate));
    writeU32(output, static_cast<uint32_t>(sampleRate * sizeof(int16_t)));
    writeU16(output, sizeof(int16_t));
    writeU16(output, 16);
    output.write("data", 4);
    writeU32(output, dataBytes);
    output.write(reinterpret_cast<const char *>(samples.data()), dataBytes);
}
