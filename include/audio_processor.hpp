#pragma once

#include <sndfile.h>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class AudioProcessor {
public:
    using Matrix = std::vector<std::vector<double>>;

    // Select a range without decoding it. A zero channel mixes all input channels.
    bool loadAudioFile(const std::string& filename, double start = 0, double duration = -1,
                       int channel = 0);
    int getSampleRate() const { return file_ ? info_.samplerate : 0; }
    double seconds() const { return file_ ? double(count_) / info_.samplerate : 0; }

    // Decodes in blocks. A nonzero maxColumns bounds the returned matrix by
    // peak-pooling columns, otherwise every analysis frame is returned.
    Matrix computePower(int windowSize, int hopSize, std::size_t maxColumns = 0) const;
    Matrix computeSpectrogram(int windowSize = 2048, int hopSize = 512) const;

private:
    std::unique_ptr<SNDFILE, decltype(&sf_close)> file_{nullptr, sf_close};
    SF_INFO info_{};
    sf_count_t first_ = 0;
    sf_count_t count_ = 0;
    int channel_ = 0;
};
