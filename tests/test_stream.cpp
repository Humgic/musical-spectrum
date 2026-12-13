#include "audio_processor.hpp"
#include "real_fft.hpp"
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <random>
#include <utility>
#include <vector>

namespace {
class StreamTest : public ::testing::Test {
protected:
    static constexpr int rate = 48000;
    std::filesystem::path dir, path;
    std::vector<float> samples;

    void SetUp() override {
        const auto id = std::to_string(std::random_device{}());
        dir = std::filesystem::temp_directory_path() / ("msa-test-" + id);
        ASSERT_TRUE(std::filesystem::create_directory(dir));
        path = dir / "signal.wav";
        // A nonperiodic sequence with impulses straddling decoder boundaries.
        std::mt19937 rng(17);
        samples.resize(3 * 8192 + 53);
        for (auto& v : samples) v = float(double(rng()) / rng.max() - 0.5);
        for (int i : {0, 8191, 8192, 16383, 16384, 24575, 24576}) samples[i] = 1.0f;
        samples.back() = -1.0f;

        SF_INFO info{};
        info.samplerate = rate;
        info.channels = 1;
        info.format = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
        SNDFILE* out = sf_open(path.string().c_str(), SFM_WRITE, &info);
        ASSERT_NE(out, nullptr);
        const auto count = static_cast<sf_count_t>(samples.size());
        EXPECT_EQ(sf_writef_float(out, samples.data(), count), count);
        ASSERT_EQ(sf_close(out), 0);
    }

    void TearDown() override {
        if (!path.empty()) {
            std::filesystem::remove(path);
            std::filesystem::remove(dir);
        }
    }

    // Independent reference: gather one centered window per hop from a full
    // array. No decoder blocks or overlap copies are used here.
    AudioProcessor::Matrix reference(int first, int count, int n, int hop) const {
        RealFFT fft(n);
        std::vector<float> window(n);
        AudioProcessor::Matrix output;
        for (int center = 0; center < count; center += hop) {
            for (int i = 0; i < n; ++i) {
                const int index = center - n / 2 + i;
                window[i] = index >= 0 && index < count ? samples[first + index] : 0.0f;
            }
            output.emplace_back(fft.bins());
            fft.power(window.data(), output.back().data());
        }
        return output;
    }
};

TEST_F(StreamTest, MatchesReferenceAcrossBlocksAndRepeatedReads) {
    AudioProcessor audio;
    ASSERT_TRUE(audio.loadAudioFile(path.string()));
    for (auto [n, hop] : {std::pair{64, 97}, {2048, 480}, {4096, 16385},
                          {16384, 8192}, {32768, 1579}}) {
        SCOPED_TRACE(n);
        const auto wanted = reference(0, static_cast<int>(samples.size()), n, hop);
        const auto actual = audio.computePower(n, hop);
        ASSERT_EQ(actual.size(), wanted.size());
        double error = 0;
        for (std::size_t f = 0; f < wanted.size(); ++f) {
            ASSERT_EQ(actual[f].size(), wanted[f].size());
            for (std::size_t b = 0; b < wanted[f].size(); ++b) {
                const double delta = std::abs(wanted[f][b] - actual[f][b]);
                ASSERT_TRUE(std::isfinite(delta));
                error = std::max(error, delta);
            }
        }
        EXPECT_LT(error, 1e-12);
    }
}

TEST_F(StreamTest, PoolsEveryFrameWithinTheSelectedRange) {
    constexpr int first = 137, count = 16555, n = 1024, hop = 127, cols = 7;
    AudioProcessor audio;
    ASSERT_TRUE(audio.loadAudioFile(path.string(), double(first) / rate, double(count) / rate));
    EXPECT_DOUBLE_EQ(audio.seconds(), double(count) / rate);
    const auto all = reference(first, count, n, hop);
    AudioProcessor::Matrix expected(cols, std::vector<double>(n / 2 + 1));
    for (std::size_t i = 0; i < all.size(); ++i) {
        auto& column = expected[i * cols / all.size()];
        for (std::size_t b = 0; b < column.size(); ++b)
            column[b] = std::max(column[b], all[i][b]);
    }
    EXPECT_EQ(audio.computePower(n, hop, cols), expected);
}

TEST_F(StreamTest, PadsSingleSampleAndClearsStateAfterFailedOpen) {
    AudioProcessor audio;
    ASSERT_TRUE(audio.loadAudioFile(path.string(), 0, 1.0 / rate));
    EXPECT_EQ(audio.computePower(32768, 480), reference(0, 1, 32768, 480));
    EXPECT_THROW(audio.computePower(128, 0), std::invalid_argument);
    EXPECT_FALSE(audio.loadAudioFile((dir / "missing.wav").string()));
    EXPECT_EQ(audio.getSampleRate(), 0);
    EXPECT_EQ(audio.seconds(), 0.0);
    EXPECT_THROW(audio.computePower(128, 64), std::runtime_error);
}
} // namespace
