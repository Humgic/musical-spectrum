#include "audio_processor.hpp"
#include "note_utils.hpp"
#include "spectrogram.hpp"
#include "version.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace {
void help() {
    std::cout << R"(msa INPUT OUTPUT [options]
  INPUT     audio file or directory (non-recursive)
  OUTPUT    output directory, or a .png path for one file
  -b SEC    start time, default 0
  -e SEC    end time
  -d SEC    duration (use at most two of -b, -e, -d)
  -l NOTE   lower limit in Hz or note name, default 20
  -u NOTE   upper limit in Hz or note name, default 20000
  -s RATE   target analysis frames per second, default 100
  -n SIZE   FFT length, power of two from 64 to 32768, default 2048
  --channel N  select one channel, starting at 1 (default: average all)
  --fast-png   favor faster lossless output over smaller files
  -v, --version    show version
  -h, --help       show this text
Example  msa take.wav plots/ -b 2 -d 5 -l C3 -u C7
)";
}

double number(const std::string& s) {
    std::size_t used = 0;
    double x;
    try {
        x = std::stod(s, &used);
    } catch (const std::logic_error&) {
        throw std::invalid_argument("Invalid number " + s);
    }
    if (used != s.size() || !std::isfinite(x)) throw std::invalid_argument("Invalid number " + s);
    return x;
}

int positiveInt(const std::string& s) {
    double v = number(s);
    if (v < 1 || v > 1000000 || std::floor(v) != v)
        throw std::invalid_argument("Expected a positive integer, got " + s);
    return static_cast<int>(v);
}

double frequency(const std::string& s) {
    double value = (!s.empty() && s[0] >= 'A' && s[0] <= 'G') ? noteToFreq(s) : number(s);
    if (!std::isfinite(value) || value <= 0) throw std::invalid_argument("Invalid frequency " + s);
    return value;
}

Spectrogram::Config options(int argc, char** argv) {
    Spectrogram::Config cfg;
    std::optional<double> b, e, d;
    for (int i = 3; i < argc; ++i) {
        std::string opt = argv[i];
        if (opt == "--fast-png") { cfg.fast_png = true; continue; }
        auto value = [&]() -> std::string {
            if (++i >= argc) throw std::invalid_argument("Missing value for " + opt);
            return argv[i];
        };
        if (opt == "-b") b = number(value());
        else if (opt == "-e") e = number(value());
        else if (opt == "-d") d = number(value());
        else if (opt == "-s") cfg.samples_per_sec = positiveInt(value());
        else if (opt == "-n") cfg.fft_size = positiveInt(value());
        else if (opt == "-l") cfg.min_freq = frequency(value());
        else if (opt == "-u") cfg.max_freq = frequency(value());
        else if (opt == "--channel") cfg.channel = positiveInt(value());
        else throw std::invalid_argument("Unknown option " + opt);
    }
    if (b && e && d) throw std::invalid_argument("Use at most two of -b, -e and -d");
    if (e && d) b = *e - *d;
    cfg.start_time = b.value_or(0.0);
    if (e) d = *e - cfg.start_time;
    if (cfg.start_time < 0 || (d && (!std::isfinite(*d) || *d <= 0)))
        throw std::invalid_argument("Invalid time range");
    cfg.duration = d.value_or(-1.0);
    if (cfg.min_freq >= cfg.max_freq) throw std::invalid_argument("Upper bound must exceed lower bound");
    int n = cfg.fft_size;
    if (n < 64 || n > 32768 || (n & (n - 1))) throw std::invalid_argument("Invalid FFT size");
    return cfg;
}

std::string lowercase(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string ext(const fs::path& p) {
    return lowercase(p.extension().string());
}

void analyze(const fs::path& input, const fs::path& output, Spectrogram::Config cfg) {
    if (fs::is_symlink(output))
        throw std::invalid_argument("Refusing to write through an output symlink");
    if (fs::exists(output) && fs::equivalent(input, output))
        throw std::invalid_argument("Input and output refer to the same file");
    AudioProcessor audio;
    if (!audio.loadAudioFile(input.string(), cfg.start_time, cfg.duration, cfg.channel))
        throw std::runtime_error("Cannot decode audio or file is empty");
    const int rate = audio.getSampleRate();
    if (cfg.samples_per_sec > rate) throw std::invalid_argument("Analysis rate exceeds sample rate");
    const int hop = int(std::lround(double(rate) / cfg.samples_per_sec));
    cfg.max_freq = std::min(cfg.max_freq, 0.5 * rate);
    if (cfg.min_freq >= cfg.max_freq) throw std::invalid_argument("Range outside Nyquist limit");
    cfg.duration = audio.seconds();
    auto matrix = audio.computePower(cfg.fft_size, hop, Spectrogram::plotWidth);
    Spectrogram{}.generateSpectrogram(matrix, output.string(), rate, cfg);
    std::cout << input << " -> " << output << "  (" << rate << " Hz, "
              << cfg.duration << " s, " << cfg.fft_size << " FFT, " << hop << " hop)\n";
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1 && (std::string(argv[1]) == "-v" || std::string(argv[1]) == "--version")) {
            std::cout << "Musical Spectrum Analyzer " << SPECTRUM_VERSION << '\n';
            return 0;
        }
        if (argc > 1 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help")) {
            help();
            return 0;
        }
        if (argc < 3) { help(); return 1; }
        auto cfg = options(argc, argv);
        const fs::path input(argv[1]), output(argv[2]);
        const bool batch = fs::is_directory(input);
        std::vector<fs::path> files;
        if (batch) {
            const std::set<std::string> audio{
                ".wav", ".flac", ".ogg", ".oga", ".aif", ".aiff", ".mp3", ".opus", ".au"};
            for (auto& entry : fs::directory_iterator(input))
                if (entry.is_regular_file() && audio.count(ext(entry.path())))
                    files.push_back(entry.path());
            if (files.empty()) throw std::runtime_error("No matching audio files");
            std::sort(files.begin(), files.end());
        } else if (fs::is_regular_file(input)) files.push_back(input);
        else throw std::runtime_error("Input file or directory does not exist");

        const bool singlePng = ext(output) == ".png" && !fs::is_directory(output);
        if (batch && singlePng)
            throw std::invalid_argument("Directory input requires an output directory");
        if (batch) {
            // Preflight before creating any outputs, including on case-insensitive volumes.
            std::set<std::string> names;
            for (const auto& file : files) {
                auto name = file.stem().string() + ".png";
                if (!names.insert(lowercase(name)).second)
                    throw std::invalid_argument("Conflicting output name: " + name);
            }
        }
        const auto folder = singlePng ? output.parent_path() : output;
        if (!folder.empty()) fs::create_directories(folder);
        int failures = 0;
        for (const auto& path : files) {
            auto dest = singlePng ? output : folder / (path.stem().string() + ".png");
            try {
                analyze(path, dest, cfg);
            } catch (const std::exception& ex) {
                std::cerr << path << "  " << ex.what() << '\n';
                ++failures;
            }
        }
        return failures ? 1 : 0;
    } catch (const std::exception& ex) {
        std::cerr << "msa: " << ex.what() << '\n';
        return 1;
    }
}
