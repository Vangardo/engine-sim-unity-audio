// Copyright (c) 2026 Vangardo
// SPDX-License-Identifier: MIT

#include "engine_generator.h"

#include <iostream>
#include <stdexcept>

int main(int argc, char **argv) {
    try {
        return runGenerator(parseOptions(argc, argv));
    }
    catch (const std::exception &exception) {
        std::cerr << "Fatal: " << exception.what() << "\n";
        return 1;
    }
}
