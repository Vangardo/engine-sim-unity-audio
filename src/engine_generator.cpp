// Copyright (c) 2026 Vangardo
// SPDX-License-Identifier: MIT

#include "engine_generator.h"

#include "compiler.h"
#include "engine.h"
#include "exhaust_system.h"
#include "impulse_response.h"
#include "piston_engine_simulator.h"
#include "transmission.h"
#include "units.h"
#include "vehicle.h"

#include "loop_builder.h"
#include "wav_io.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {

struct GeneratedState {
    int rpm = 0;
    double load = 0.0;
    std::string relativePath;
    SeamlessLoop loop;
    double measuredRpm = 0.0;
};

std::vector<std::string> split(const std::string &value, char delimiter) {
    std::vector<std::string> result;
    std::stringstream stream(value);
    std::string item;
    while (std::getline(stream, item, delimiter)) {
        if (!item.empty()) result.push_back(item);
    }
    return result;
}

std::string jsonEscape(const std::string &value) {
    std::string result;
    for (const char c : value) {
        if (c == '\\' || c == '"') result.push_back('\\');
        result.push_back(c);
    }
    return result;
}

Vehicle *createDefaultVehicle() {
    Vehicle::Parameters parameters;
    parameters.mass = units::mass(45000, units::kg);
    parameters.diffRatio = 10.0;
    parameters.tireRadius = units::distance(32, units::inch);
    parameters.dragCoefficient = 0.7;
    parameters.crossSectionArea = units::distance(3, units::m)
        * units::distance(3, units::m);
    parameters.rollingResistance = 4000.0;
    auto *vehicle = new Vehicle;
    vehicle->initialize(parameters);
    return vehicle;
}

Transmission *createDefaultTransmission() {
    static const double ratios[] = { 5.2, 3.1, 1.9, 1.2, 0.8 };
    Transmission::Parameters parameters;
    parameters.GearCount = 5;
    parameters.GearRatios = ratios;
    parameters.MaxClutchTorque = units::torque(6000, units::ft_lb);
    auto *transmission = new Transmission;
    transmission->initialize(parameters);
    return transmission;
}

class OfflineSession {
public:
    OfflineSession(
        Engine *engine,
        Vehicle *vehicle,
        Transmission *transmission,
        int sampleRate)
        : m_engine(engine), m_sampleRate(sampleRate)
    {
        Simulator::Parameters parameters;
        parameters.systemType = Simulator::SystemType::NsvOptimized;
        parameters.audioSampleRate = sampleRate;
        parameters.audioBufferSize = 4096;
        parameters.synthesizerInputBufferSize = 16384;
        parameters.adaptiveAudioLatency = false;
        m_simulator.initialize(parameters);
        m_simulator.setSimulationFrequency(static_cast<int>(
            std::clamp(engine->getSimulationFrequency(), 5000.0, 24000.0)));
        m_simulator.loadSimulation(engine, vehicle, transmission);
        m_simulator.setFluidSimulationSteps(8);

        Synthesizer::AudioParameters audio = m_simulator.synthesizer().getAudioParameters();
        audio.inputSampleNoise = static_cast<float>(engine->getInitialJitter());
        audio.airNoise = static_cast<float>(engine->getInitialNoise());
        audio.dF_F_mix = static_cast<float>(engine->getInitialHighFrequencyGain());
        audio.levelerMaxGain = 1.0f;
        audio.levelerMinGain = 1.0f;
        m_simulator.synthesizer().setAudioParameters(audio);

        for (int i = 0; i < engine->getExhaustSystemCount(); ++i) {
            ImpulseResponse *response = engine->getExhaustSystem(i)->getImpulseResponse();
            const wav_io::Pcm16 impulse = wav_io::readMono16(response->getFilename());
            m_simulator.synthesizer().initializeImpulseResponse(
                impulse.samples.data(),
                static_cast<unsigned int>(impulse.samples.size()),
                static_cast<float>(response->getVolume()),
                i);
        }

        std::srand(1337);
        m_simulator.startAudioRenderingThread();
        m_started = true;
    }

    ~OfflineSession() {
        if (m_started) {
            m_simulator.endAudioRenderingThread();
        }
        m_simulator.destroy();
    }

    std::vector<int16_t> render(
        double seconds,
        double throttle,
        bool ignition,
        bool starter,
        bool dyno,
        double dynoRpm,
        std::vector<double> *rpmTrace = nullptr)
    {
        m_engine->setSpeedControl(std::clamp(throttle, 0.0, 1.0));
        m_engine->getIgnitionModule()->m_enabled = ignition;
        m_simulator.m_starterMotor.m_enabled = starter;
        m_simulator.m_dyno.m_enabled = dyno;
        m_simulator.m_dyno.m_hold = dyno;
        m_simulator.m_dyno.m_rotationSpeed = units::rpm(std::max(0.0, dynoRpm));
        m_simulator.m_dyno.m_maxTorque = units::torque(50000, units::ft_lb);

        constexpr double frameSeconds = 0.02;
        const int frames = std::max(1, static_cast<int>(std::ceil(seconds / frameSeconds)));
        std::vector<int16_t> result;
        result.reserve(static_cast<size_t>(frames * frameSeconds * m_sampleRate));
        std::vector<int16_t> frame(static_cast<size_t>(m_sampleRate / 20 + 64));
        for (int frameIndex = 0; frameIndex < frames; ++frameIndex) {
            m_simulator.startFrame(frameSeconds);
            while (m_simulator.simulateStep()) { }
            m_simulator.endFrame();
            m_simulator.synthesizer().waitProcessed();
            const int read = m_simulator.readAudioOutput(
                static_cast<int>(frame.size()), frame.data());
            result.insert(result.end(), frame.begin(), frame.begin() + read);
            if (rpmTrace != nullptr) rpmTrace->push_back(m_engine->getRpm());
        }
        return result;
    }

    double rpm() const { return m_engine->getRpm(); }

private:
    Engine *m_engine;
    int m_sampleRate;
    PistonEngineSimulator m_simulator;
    bool m_started = false;
};

double median(std::vector<double> values) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const size_t middle = values.size() / 2;
    return values.size() % 2 == 0
        ? 0.5 * (values[middle - 1] + values[middle])
        : values[middle];
}

std::vector<int> makeRpmGrid(int idle, int redline, int count) {
    count = std::clamp(count, 5, 12);
    const int maximum = std::max(idle + 300, static_cast<int>(redline * 0.92));
    std::vector<int> result;
    result.reserve(count);
    for (int index = 0; index < count; ++index) {
        const double t = static_cast<double>(index) / (count - 1);
        const double shaped = std::pow(t, 0.9);
        const int rpm = static_cast<int>(std::lround((idle + (maximum - idle) * shaped) / 50.0) * 50);
        if (result.empty() || rpm > result.back()) result.push_back(rpm);
    }
    return result;
}

void applyGlobalGain(
    std::vector<int16_t> &start,
    std::vector<int16_t> &shutdown,
    std::vector<GeneratedState> &states,
    double &gain)
{
    int peak = 1;
    auto inspect = [&peak](const std::vector<int16_t> &samples) {
        for (const int16_t sample : samples) peak = std::max(peak, std::abs(static_cast<int>(sample)));
    };
    inspect(start);
    inspect(shutdown);
    for (const GeneratedState &state : states) inspect(state.loop.samples);
    gain = std::min(6.0, 0.92 * 32767.0 / peak);

    auto scale = [gain](std::vector<int16_t> &samples) {
        for (int16_t &sample : samples) {
            sample = static_cast<int16_t>(std::clamp(
                static_cast<int>(std::lround(sample * gain)), -32768, 32767));
        }
    };
    scale(start);
    scale(shutdown);
    for (GeneratedState &state : states) scale(state.loop.samples);
}

void writeMetadata(
    const GeneratorOptions &options,
    const Engine &engine,
    int idleRpm,
    double gain,
    const std::vector<GeneratedState> &states)
{
    std::ofstream output(options.output / "EngineAudioBank.json", std::ios::trunc);
    output << std::fixed << std::setprecision(5);
    output << "{\n";
    output << "  \"schemaVersion\": 1,\n";
    output << "  \"moduleId\": \"" << jsonEscape(options.moduleId) << "\",\n";
    output << "  \"engineName\": \"" << jsonEscape(
        options.engineName.empty() ? engine.getName() : options.engineName) << "\",\n";
    output << "  \"sourceEngineName\": \"" << jsonEscape(engine.getName()) << "\",\n";
    output << "  \"sourcePreset\": \"" << jsonEscape(options.preset.filename().string()) << "\",\n";
    output << "  \"sampleRate\": " << options.sampleRate << ",\n";
    output << "  \"idleRpm\": " << idleRpm << ",\n";
    output << "  \"minRpm\": " << states.front().rpm << ",\n";
    output << "  \"maxRpm\": " << states.back().rpm << ",\n";
    output << "  \"globalGain\": " << gain << ",\n";
    output << "  \"startClip\": \"start.wav\",\n";
    output << "  \"shutdownClip\": \"shutdown.wav\",\n";
    output << "  \"states\": [\n";
    for (size_t index = 0; index < states.size(); ++index) {
        const GeneratedState &state = states[index];
        output << "    { \"rpm\": " << state.rpm
            << ", \"load\": " << state.load
            << ", \"clip\": \"" << state.relativePath
            << "\", \"measuredRpm\": " << state.measuredRpm
            << ", \"loopScore\": " << state.loop.score
            << ", \"seamError\": " << state.loop.seamError << " }";
        output << (index + 1 < states.size() ? ",\n" : "\n");
    }
    output << "  ]\n";
    output << "}\n";
}

} // namespace

GeneratorOptions parseOptions(int argc, char **argv) {
    GeneratorOptions options;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        auto next = [&]() -> std::string {
            if (index + 1 >= argc) throw std::runtime_error("Missing value for " + argument);
            return argv[++index];
        };
        if (argument == "--preset") options.preset = next();
        else if (argument == "--runtime-root") options.runtimeRoot = next();
        else if (argument == "--output") options.output = next();
        else if (argument == "--entry") options.entry = next();
        else if (argument == "--name") options.engineName = next();
        else if (argument == "--module-id") options.moduleId = next();
        else if (argument == "--sample-rate") options.sampleRate = std::stoi(next());
        else if (argument == "--idle-rpm") options.fallbackIdleRpm = std::stoi(next());
        else if (argument == "--force-idle-rpm") options.forcedIdleRpm = std::stoi(next());
        else if (argument == "--rpm-points") options.rpmPointCount = std::stoi(next());
        else if (argument == "--stabilize") options.stabilizeSeconds = std::stod(next());
        else if (argument == "--capture") options.captureSeconds = std::stod(next());
        else if (argument == "--start-crank") options.startCrankSeconds = std::stod(next());
        else if (argument == "--start-catch") options.startCatchSeconds = std::stod(next());
        else if (argument == "--start-settle") options.startSettleSeconds = std::stod(next());
        else if (argument == "--rpms") {
            for (const std::string &value : split(next(), ',')) options.explicitRpms.push_back(std::stoi(value));
        }
        else if (argument == "--loads") {
            options.loads.clear();
            for (const std::string &value : split(next(), ',')) options.loads.push_back(std::stod(value));
        }
        else if (argument == "--probe") options.probeOnly = true;
        else throw std::runtime_error("Unknown argument: " + argument);
    }
    if (options.preset.empty() || options.runtimeRoot.empty()) {
        throw std::runtime_error("--preset and --runtime-root are required");
    }
    if (!options.probeOnly && (options.output.empty() || options.moduleId.empty())) {
        throw std::runtime_error("--output and --module-id are required for generation");
    }
    options.sampleRate = std::clamp(options.sampleRate, 22050, 96000);
    options.startCrankSeconds = std::clamp(options.startCrankSeconds, 0.1, 5.0);
    options.startCatchSeconds = std::clamp(options.startCatchSeconds, 0.1, 5.0);
    options.startSettleSeconds = std::clamp(options.startSettleSeconds, 1.0, 12.0);
    options.loads.erase(std::remove_if(options.loads.begin(), options.loads.end(), [](double value) {
        return value < 0.0 || value > 1.0;
    }), options.loads.end());
    if (options.loads.empty()) throw std::runtime_error("At least one load in range 0..1 is required");
    return options;
}

int runGenerator(const GeneratorOptions &sourceOptions) {
    GeneratorOptions options = sourceOptions;
    options.preset = fs::absolute(options.preset);
    options.runtimeRoot = fs::absolute(options.runtimeRoot);
    if (!options.output.empty()) options.output = fs::absolute(options.output);
    fs::current_path(options.runtimeRoot);

    const fs::path wrapper = options.runtimeRoot / "engine_audio_main.mr";
    {
        std::ofstream output(wrapper, std::ios::trunc);
        output << "import \"engine_sim.mr\"\n";
        output << "import \"" << options.preset.generic_string() << "\"\n";
        if (options.entry == "top-level") { }
        else if (options.entry == "main") output << "main()\n";
        else output << "set_engine(" << options.entry << "())\n";
    }

    es_script::Compiler compiler;
    compiler.initialize();
    if (!compiler.compile(wrapper.string())) {
        compiler.destroy();
        throw std::runtime_error("Preset compilation failed; see "
            + (options.runtimeRoot / "error_log.log").string());
    }
    const es_script::Compiler::Output compiled = compiler.execute();
    compiler.destroy();
    Engine *engine = compiled.engine;
    if (engine == nullptr) throw std::runtime_error("Preset did not create an engine");

    std::cout << "ENGINE_NAME=" << engine->getName() << "\n";
    std::cout << "CYLINDERS=" << engine->getCylinderCount() << "\n";
    std::cout << "REDLINE_RPM=" << units::toRpm(engine->getRedline()) << "\n";
    std::cout << "SIMULATION_HZ=" << engine->getSimulationFrequency() << "\n";
    if (options.probeOnly) return 0;

    Vehicle *vehicle = compiled.vehicle != nullptr ? compiled.vehicle : createDefaultVehicle();
    Transmission *transmission = compiled.transmission != nullptr
        ? compiled.transmission : createDefaultTransmission();
    engine->calculateDisplacement();
    OfflineSession session(engine, vehicle, transmission, options.sampleRate);

    std::cout << "CAPTURE_START\n";
    std::vector<int16_t> start;
    auto append = [&start](std::vector<int16_t> &&part) {
        start.insert(start.end(), part.begin(), part.end());
    };
    append(session.render(
        options.startCrankSeconds,
        0.0,
        false,
        true,
        false,
        0.0));
    append(session.render(
        options.startCatchSeconds,
        0.08,
        true,
        true,
        false,
        0.0));
    // Keep recording well after the starter releases. The runtime overlaps
    // this stable tail with the idle loop, so the hand-off happens only after
    // the real engine has completed its catch-and-rundown transient.
    append(session.render(
        options.startSettleSeconds,
        0.0,
        true,
        false,
        false,
        0.0));

    std::vector<double> idleTrace;
    session.render(2.0, 0.0, true, false, false, 0.0, &idleTrace);
    if (idleTrace.size() > 25) idleTrace.erase(idleTrace.begin(), idleTrace.end() - 25);
    const double detectedIdle = median(idleTrace);
    const int redline = static_cast<int>(std::lround(units::toRpm(engine->getRedline())));
    int idleRpm = options.forcedIdleRpm > 0
        ? options.forcedIdleRpm
        : options.fallbackIdleRpm;
    if (options.forcedIdleRpm <= 0
        && detectedIdle >= 250.0
        && detectedIdle <= redline * 0.65) {
        idleRpm = static_cast<int>(std::lround(detectedIdle / 25.0) * 25);
    }
    std::cout << "IDLE_RPM=" << idleRpm << " detected=" << detectedIdle
        << (options.forcedIdleRpm > 0 ? " forced=true" : " forced=false") << "\n";

    std::vector<int> rpms = options.explicitRpms.empty()
        ? makeRpmGrid(idleRpm, redline, options.rpmPointCount)
        : options.explicitRpms;
    std::sort(rpms.begin(), rpms.end());
    rpms.erase(std::unique(rpms.begin(), rpms.end()), rpms.end());
    for (int &rpm : rpms) rpm = std::clamp(rpm, idleRpm, static_cast<int>(redline * 0.96));

    std::vector<GeneratedState> states;
    for (const int rpm : rpms) {
        for (const double load : options.loads) {
            std::cout << "CAPTURE rpm=" << rpm << " load=" << load << "\n";
            session.render(options.stabilizeSeconds, load, true, false, true, rpm);
            std::vector<double> trace;
            std::vector<int16_t> stable = session.render(
                options.captureSeconds, load, true, false, true, rpm, &trace);
            GeneratedState state;
            state.rpm = rpm;
            state.load = load;
            state.measuredRpm = median(trace);
            state.loop = buildSeamlessLoop(stable, options.sampleRate, state.measuredRpm);
            const int loadPercent = static_cast<int>(std::lround(load * 100));
            std::ostringstream relative;
            relative << "rpm_" << std::setw(4) << std::setfill('0') << rpm
                << "/load_" << std::setw(3) << loadPercent << ".wav";
            state.relativePath = relative.str();
            states.push_back(std::move(state));
        }
    }

    // Return to unloaded idle before cutting ignition so shutdown doesn't start from max RPM/load.
    session.render(options.stabilizeSeconds, 0.0, true, false, true, idleRpm);
    std::cout << "CAPTURE_SHUTDOWN\n";
    std::vector<int16_t> shutdown = session.render(
        3.0, 0.0, false, false, false, 0.0);
    double globalGain = 1.0;
    applyGlobalGain(start, shutdown, states, globalGain);

    fs::create_directories(options.output);
    wav_io::writeMono16(options.output / "start.wav", options.sampleRate, start);
    wav_io::writeMono16(options.output / "shutdown.wav", options.sampleRate, shutdown);
    for (const GeneratedState &state : states) {
        wav_io::writeMono16(
            options.output / fs::path(state.relativePath),
            options.sampleRate,
            state.loop.samples);
    }
    writeMetadata(options, *engine, idleRpm, globalGain, states);
    std::cout << "BANK_READY=" << options.output.string() << "\n";
    return 0;
}
