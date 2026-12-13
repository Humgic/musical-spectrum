#pragma once

#include <string>
#include <vector>

class Spectrogram {
public:
    static constexpr int plotWidth = 1440;
    struct Config {
        double start_time = 0.0;
        double duration = -1.0;
        int samples_per_sec = 100;
        double min_freq = 20.0;
        double max_freq = 20000.0;
        int fft_size = 2048;
        bool fast_png = false;
        int channel = 0;
    };
    // Columns contain nonnegative, one-sided linear power from AudioProcessor.
    void generateSpectrogram(const std::vector<std::vector<double>>& specData,
                             const std::string& outputFile, int sampleRate,
                             const Config& config) const;
};
