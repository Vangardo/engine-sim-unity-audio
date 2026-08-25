// Copyright (c) 2026 Vangardo
// SPDX-License-Identifier: MIT

#pragma once

#include <filesystem>
#include <string>
#include <vector>

struct GeneratorOptions {
    std::filesystem::path preset;
    std::filesystem::path runtimeRoot;
    std::filesystem::path output;
    std::string entry = "main";
    std::string engineName;
    std::string moduleId;
    int sampleRate = 48000;
    int fallbackIdleRpm = 700;
    int forcedIdleRpm = 0;
    int rpmPointCount = 7;
    double stabilizeSeconds = 1.25;
    double captureSeconds = 2.4;
    double startCrankSeconds = 0.55;
    double startCatchSeconds = 1.45;
    double startSettleSeconds = 4.5;
    std::vector<int> explicitRpms;
    std::vector<double> loads { 0.0, 0.5, 1.0 };
    bool probeOnly = false;
};

GeneratorOptions parseOptions(int argc, char **argv);
int runGenerator(const GeneratorOptions &options);
