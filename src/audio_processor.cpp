#include "audio_processor.hpp"
#include "real_fft.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace {
constexpr sf_count_t blockSize = 8192;

void downmix(const float* input, float* output, sf_count_t frames, int channels, int channel) {
    for (sf_count_t f = 0; f < frames; ++f, input += channels) {
        double sample = 0;
        if (channel) {
            sample = input[channel - 1];
        } else {
            for (int c = 0; c < channels; ++c) sample += input[c];
            sample /= channels;
        }
        output[f] = std::isfinite(sample) ? static_cast<float>(sample) : 0.0f;
    }
}
} // namespace

bool AudioProcessor::loadAudioFile(const std::string& filename, double start, double duration,
                                   int channel) {
    file_.reset();
    if (!std::isfinite(start) || start < 0 || !std::isfinite(duration) ||
        (duration <= 0 && duration != -1))
        throw std::invalid_argument("Invalid time range");

    SF_INFO info{};
    decltype(file_) file(sf_open(filename.c_str(), SFM_READ, &info), sf_close);
    if (!file || info.frames <= 0 || info.samplerate <= 0 || info.channels <= 0) return false;
    if (channel < 0 || channel > info.channels)
        throw std::invalid_argument("Channel out of range for " + std::to_string(info.channels) +
                                    "-channel input");

    const double length = double(info.frames) / info.samplerate;
    if (start >= length) throw std::invalid_argument("Start is outside the recording");
    const sf_count_t first = std::llround(start * info.samplerate);
    sf_count_t count = info.frames - first;
    if (duration > 0 && duration < length - start)
        count = std::min(count, static_cast<sf_count_t>(std::llround(duration * info.samplerate)));
    if (count < 1) throw std::invalid_argument("Selected interval contains no samples");

    first_ = first;
    count_ = count;
    info_ = info;
    channel_ = channel;
    file_ = std::move(file);
    return true;
}

AudioProcessor::Matrix AudioProcessor::computePower(int n, int hop, std::size_t maxColumns) const {
    if (!file_) throw std::runtime_error("No audio loaded");
    if (hop < 1) throw std::invalid_argument("Hop must be positive");
    if ((first_ || info_.seekable) && sf_seek(file_.get(), first_, SEEK_SET) != first_)
        throw std::runtime_error("Cannot seek to requested time");

    RealFFT fft(n);
    const std::size_t frames = 1 + (count_ - 1) / hop;
    const auto cols = maxColumns ? std::min(frames, maxColumns) : frames;
    Matrix result(cols, std::vector<double>(fft.bins(), 0.0));
    std::vector<double> scratch(fft.bins());
    std::vector<float> input(blockSize * info_.channels);
    const sf_count_t half = n / 2;
    // Before each read, mono[0..n) holds the previous n samples. The initial
    // zeros and the final half-window of zeros belong to the selection edges.
    std::vector<float> mono(n + blockSize + half, 0.0f);
    std::size_t frame = 0;
    for (sf_count_t offset = 0; offset < count_;) {
        const auto want = std::min(blockSize, count_ - offset);
        const auto got = sf_readf_float(file_.get(), input.data(), want);
        if (sf_error(file_.get()) != SF_ERR_NO_ERROR)
            throw std::runtime_error(sf_strerror(file_.get()));
        if (got <= 0) throw std::runtime_error("Unexpected end of audio");
        downmix(input.data(), mono.data() + n, got, info_.channels, channel_);
        const bool last = offset + got == count_;
        if (last) std::fill_n(mono.data() + n + got, half, 0.0f);

        while (frame < frames) {
            // Center the window at frame * hop. Wait until its right half is
            // available, even if the window spans several decoder blocks.
            const auto center = static_cast<sf_count_t>(frame) * hop;
            const auto start = center - offset + half;
            if (!last && start > got) break;
            const float* samples = mono.data() + start;
            if (cols == frames) {
                fft.power(samples, result[frame].data());
            } else {
                fft.power(samples, scratch.data());
                auto& dest = result[frame * cols / frames];
                for (int i = 0; i < fft.bins(); ++i) dest[i] = std::max(dest[i], scratch[i]);
            }
            ++frame;
        }
        if (!last) std::memmove(mono.data(), mono.data() + got, n * sizeof(float));
        offset += got;
    }
    return result;
}

AudioProcessor::Matrix AudioProcessor::computeSpectrogram(int n, int hop) const {
    auto matrix = computePower(n, hop);
    for (auto& frame : matrix)
        for (auto& p : frame) p = 10.0 * std::log10(std::max(1e-24, p));
    return matrix;
}
