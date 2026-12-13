// Single-thread comparison. Each method applies the same window and writes
// all N/2 + 1 power bins. Input generation, audio I/O and PNG encoding are excluded.
#include "real_fft.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <random>

namespace {
using Clock = std::chrono::steady_clock;
constexpr int n = 2048, frames = 6000, hop = 480, rounds = 7;
constexpr int bins = n / 2 + 1;
volatile double sink = 0;
class ComplexFFT {
    std::vector<double> window = std::vector<double>(n);
    std::unique_ptr<fftw_complex, decltype(&fftw_free)> in{fftw_alloc_complex(n), fftw_free};
    std::unique_ptr<fftw_complex, decltype(&fftw_free)> out{fftw_alloc_complex(n), fftw_free};
    std::unique_ptr<fftw_plan_s, decltype(&fftw_destroy_plan)> plan{nullptr, fftw_destroy_plan};
public:
    ComplexFFT() {
        setup();
        for (int i = 0; i < n; ++i)
            window[i] = (2.0 / n) * (1.0 - std::cos(2 * std::acos(-1.0) * i / n));
    }
    void setup() {
        if (!in || !out) throw std::bad_alloc();
        plan.reset(fftw_plan_dft_1d(n, in.get(), out.get(), FFTW_FORWARD, FFTW_ESTIMATE));
        if (!plan) throw std::runtime_error("Complex FFT plan failed");
    }
    void replanPower(const float* x, double* dst) {
        plan.reset();
        in.reset(fftw_alloc_complex(n));
        out.reset(fftw_alloc_complex(n));
        setup();
        power(x, dst);
    }
    void power(const float* x, double* dst) {
        for (int i = 0; i < n; ++i) {
            in.get()[i][0] = window[i] * x[i];
            in.get()[i][1] = 0;
        }
        fftw_execute(plan.get());
        auto* z = out.get();
        for (int i = 0; i < bins; ++i)
            dst[i] = z[i][0]*z[i][0] + z[i][1]*z[i][1];
        dst[0] *= .25;
        dst[bins - 1] *= .25;
    }
};
template<class F> double timed(F process, const std::vector<float>& samples) {
    std::array<double,bins> dst{};
    double check = 0;
    auto start = Clock::now();
    for (int f = 0; f < frames; ++f) {
        process(samples.data() + f * hop, dst.data());
        check += dst[f % bins];
    }
    auto end = Clock::now();
    sink = check;
    return std::chrono::duration<double,std::milli>(end-start).count();
}
} // namespace

int main() {
    std::mt19937 rng(42);
    std::vector<float> samples((frames - 1) * hop + n);
    for (std::size_t i=0; i<samples.size(); ++i)
        samples[i] = float(.6 * std::sin(2 * std::acos(-1.0) * 440 * i / 48000)
                           + .3 * (2.0 * rng() / rng.max() - 1));
    ComplexFFT complex, perFrame;
    RealFFT real(n);
    std::array<double,bins> x{}, y{};
    double error = 0;
    for (int f = 0; f < frames; ++f) {
        auto* input = samples.data() + f * hop;
        complex.power(input, x.data());
        real.power(input, y.data());
        for (int b=0; b<bins; ++b) {
            auto delta = std::abs(x[b]-y[b]);
            if (!std::isfinite(delta)) return 1;
            error = std::max(error, delta);
        }
    }
    std::cout << fftw_version << " | " << frames << " frames | " << n
              << " samples | max absolute power error " << error << '\n';
    if (error > 1e-12) return 1;

    std::array<std::array<double,rounds>,3> times{};
    // Replan only the complex baseline. Every method reuses Hann coefficients.
    auto replanned = [&](const float* s, double* dst) { perFrame.replanPower(s, dst); };
    for (int r=0; r<rounds; ++r) {
        for (int j=0; j<3; ++j) {
            int method = (r+j)%3;
            if (method==0) times[0][r]=timed(replanned,samples);
            if (method==1) times[1][r]=timed([&](auto* s, auto* d){complex.power(s,d);},samples);
            if (method==2) times[2][r]=timed([&](auto* s, auto* d){real.power(s,d);},samples);
        }
    }
    for (auto& t : times) std::sort(t.begin(),t.end());
    std::cout << std::fixed << std::setprecision(3);
    const char* labels[] = {"replanned C2C", "reused C2C", "reused R2C"};
    for (int i=0;i<3;++i) {
        auto median = times[i][rounds/2];
        std::cout << labels[i] << " median " << median << " ms, ratio to R2C "
                  << median / times[2][rounds/2] << "x, samples (ms)";
        for (double value : times[i]) std::cout << ' ' << value;
        std::cout << '\n';
    }
}
