#pragma once

#include <cstddef>
#include <string>
#include <vector>

class AudioProcessor {
public:
    using Matrix = std::vector<std::vector<double>>;
    bool loadAudioFile(const std::string& filename, double start = 0, double duration = -1);
    int getSampleRate() const { return sampleRate; }
    double seconds() const { return sampleRate ? double(audioData.size()) / sampleRate : 0; }

    // Peak-pool only when a plot has fewer columns than analysis frames.
    Matrix computePower(int windowSize, int hopSize, std::size_t maxColumns = 0) const;
    Matrix computeSpectrogram(int windowSize = 2048, int hopSize = 512) const;

private:
    std::vector<float> audioData;
    int sampleRate = 0;
};
