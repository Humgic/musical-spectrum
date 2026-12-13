#include "audio_processor.hpp"
#include "real_fft.hpp"
#include <sndfile.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>

bool AudioProcessor::loadAudioFile(const std::string& filename, double start, double duration) {
    audioData.clear();
    sampleRate = 0;
    if (!std::isfinite(start) || start < 0 || !std::isfinite(duration) ||
        (duration <= 0 && duration != -1))
        throw std::invalid_argument("Invalid time range");

    SF_INFO info{};
    std::unique_ptr<SNDFILE, decltype(&sf_close)> file(
        sf_open(filename.c_str(), SFM_READ, &info), sf_close);
    if (!file || info.frames <= 0 || info.samplerate <= 0 || info.channels <= 0) return false;
    const double length = double(info.frames) / info.samplerate;
    if (start >= length) throw std::invalid_argument("Start is outside the recording");
    const sf_count_t first = std::llround(start * info.samplerate);
    sf_count_t count = info.frames - first;
    if (duration > 0 && duration < length - start)
        count = std::min(count, static_cast<sf_count_t>(std::llround(duration * info.samplerate)));
    if (count < 1) throw std::invalid_argument("Selected interval contains no samples");
    if (first && sf_seek(file.get(), first, SEEK_SET) != first)
        throw std::runtime_error("Cannot seek to requested time");

    constexpr sf_count_t block = 8192;
    std::vector<float> buffer(std::size_t(block) * info.channels);
    while (count > 0) {
        auto got = sf_readf_float(file.get(), buffer.data(), std::min(block, count));
        if (got <= 0) break;
        const auto offset = audioData.size();
        audioData.resize(offset + got);
        for (sf_count_t f = 0; f < got; ++f) {
            double sum = 0;
            for (int ch = 0; ch < info.channels; ++ch) sum += buffer[f * info.channels + ch];
            audioData[offset + f] = std::isfinite(sum) ? float(sum / info.channels) : 0.0f;
        }
        count -= got;
    }
    if (sf_error(file.get()) != SF_ERR_NO_ERROR)
        throw std::runtime_error(sf_strerror(file.get()));
    if (audioData.empty()) return false;
    sampleRate = info.samplerate;
    return true;
}

AudioProcessor::Matrix AudioProcessor::computePower(int n, int hop, std::size_t maxColumns) const {
    if (audioData.empty()) throw std::runtime_error("No audio loaded");
    if (hop < 1) throw std::invalid_argument("Hop must be positive");
    RealFFT fft(n);
    const std::size_t frames = 1 + (audioData.size() - 1) / hop;
    const auto cols = maxColumns ? std::min(frames, maxColumns) : frames;
    Matrix result(cols, std::vector<double>(fft.bins(), 0.0));
    std::vector<float> edge(n);
    std::vector<double> scratch(fft.bins());
    const auto half = std::size_t(n / 2);
    for (std::size_t f = 0; f < frames; ++f) {
        const auto center = f * hop;
        const float* samples;
        if (center >= half && audioData.size() - center >= half) {
            samples = audioData.data() + (center - half);
        } else {
            // Center the analysis at f * hop and zero-pad only the boundaries.
            const auto left = std::min(center, half);
            const auto right = std::min(audioData.size() - center, half);
            std::fill(edge.begin(), edge.end(), 0.0f);
            std::copy_n(audioData.data() + (center - left), left + right,
                        edge.data() + (half - left));
            samples = edge.data();
        }
        if (cols == frames) {
            fft.power(samples, result[f].data());
        } else {
            fft.power(samples, scratch.data());
            auto& dest = result[f * cols / frames];
            for (int i = 0; i < fft.bins(); ++i) dest[i] = std::max(dest[i], scratch[i]);
        }
    }
    return result;
}

AudioProcessor::Matrix AudioProcessor::computeSpectrogram(int n, int hop) const {
    auto matrix = computePower(n, hop);
    for (auto& frame : matrix)
        for (auto& p : frame) p = 10.0 * std::log10(std::max(1e-24, p));
    return matrix;
}
