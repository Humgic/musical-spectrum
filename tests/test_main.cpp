#include "note_utils.hpp"
#include "real_fft.hpp"
#include "spectrogram.hpp"
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <vector>

TEST(Pitch, EqualTemperament) {
    EXPECT_DOUBLE_EQ(noteToFreq("A3"), 220.0);
    EXPECT_DOUBLE_EQ(noteToFreq("A4"), 440.0);
    EXPECT_DOUBLE_EQ(noteToFreq("A5"), 880.0);
    EXPECT_NEAR(noteToFreq("C4"), 261.625565, 1e-6);
    EXPECT_NEAR(noteToFreq("C#4"), 277.182631, 1e-6);
    EXPECT_DOUBLE_EQ(noteToFreq("C#4"), noteToFreq("Db4"));
    EXPECT_DOUBLE_EQ(noteToFreq("B#3"), noteToFreq("C4"));
    EXPECT_NEAR(noteToFreq("C-1"), 8.175799, 1e-6);
}

TEST(Pitch, RejectsMalformedInput) {
    for (auto name : {"", "A", "C#", "C##4", "H4", "Db4x", "A16", "A-2", "A999999999999"})
        EXPECT_THROW(noteToFreq(name), std::invalid_argument) << name;
}

TEST(SpectrogramTest, RejectsInconsistentDataBeforeWriting) {
    const Spectrogram plot;
    EXPECT_THROW(plot.generateSpectrogram({}, "", 48000, {}), std::invalid_argument);
    EXPECT_THROW(plot.generateSpectrogram({{0, 0}, {0}}, "", 48000, {}), std::invalid_argument);
    EXPECT_THROW(plot.generateSpectrogram({{0, 0}}, "", 8000, {}), std::invalid_argument);
}

TEST(RealFFTTest, ResolvesBinCenteredSineAndResetsOnSilence) {
    constexpr int n = 2048;
    RealFFT fft(n);
    std::vector<float> signal(n);
    std::vector<double> power(fft.bins());
    for (int i=0; i<n; ++i)
        signal[i] = float(0.5 * std::sin(2.0 * std::acos(-1.0) * 32 * i / n));
    fft.power(signal.data(), power.data());
    EXPECT_EQ(std::max_element(power.begin(),power.end()) - power.begin(), 32);
    EXPECT_NEAR(power[32], 0.25, 1e-7);
    std::fill(signal.begin(), signal.end(), 0.0f);
    fft.power(signal.data(), power.data());
    EXPECT_EQ(*std::max_element(power.begin(),power.end()), 0.0);
}

TEST(RealFFTTest, DCAndNyquistAreNotDoubled) {
    RealFFT fft(128);
    std::vector<float> signal(128, 1.0f);
    std::vector<double> power(fft.bins());
    fft.power(signal.data(),power.data());
    EXPECT_NEAR(power.front(), 1.0, 1e-12);
    for (int i=1; i<128; i+=2) signal[i] = -1.0f;
    fft.power(signal.data(),power.data());
    EXPECT_NEAR(power.back(), 1.0, 1e-12);
}

TEST(RealFFTTest, RejectsOddSizes) {
    EXPECT_THROW(RealFFT{127}, std::invalid_argument);
}
