#pragma once

#include <fftw3.h>
#include <cmath>
#include <memory>
#include <new>
#include <stdexcept>
#include <vector>

// One aligned, reusable double-precision transform for one analysis stream.
// The periodic Hann coefficients include the single-sided amplitude scale.
class RealFFT {
public:
    explicit RealFFT(int size)
        : n_(checked(size)), window_(n_),
          input_(fftw_alloc_real(n_), fftw_free),
          output_(fftw_alloc_complex(n_ / 2 + 1), fftw_free),
          plan_(nullptr, fftw_destroy_plan) {
        if (!input_ || !output_) throw std::bad_alloc();
        plan_.reset(fftw_plan_dft_r2c_1d(n_, input_.get(), output_.get(), FFTW_ESTIMATE));
        if (!plan_) throw std::runtime_error("FFTW could not create a real transform");
        const double tau = 2.0 * std::acos(-1.0);
        for (int i = 0; i < n_; ++i)
            window_[i] = (2.0 / n_) * (1.0 - std::cos(tau * i / n_));
    }

    int bins() const { return n_ / 2 + 1; }

    // The input must contain n samples. The FFTW result lives until the next frame.
    const fftw_complex* transform(const float* samples) {
        double* dst = input_.get();
        for (int i = 0; i < n_; ++i) dst[i] = samples[i] * window_[i];
        fftw_execute(plan_.get());
        return output_.get();
    }

    // Linear power. DC and Nyquist have no mirrored partner.
    void power(const float* samples, double* dst) {
        const auto* z = transform(samples);
        for (int i = 0; i < bins(); ++i)
            dst[i] = z[i][0] * z[i][0] + z[i][1] * z[i][1];
        dst[0] *= 0.25;
        dst[n_ / 2] *= 0.25;
    }

private:
    static int checked(int n) {
        if (n < 4 || n % 2 != 0) throw std::invalid_argument("Expected an even FFT size >= 4");
        return n;
    }
    int n_;
    std::vector<double> window_;
    std::unique_ptr<double, decltype(&fftw_free)> input_;
    std::unique_ptr<fftw_complex, decltype(&fftw_free)> output_;
    std::unique_ptr<fftw_plan_s, decltype(&fftw_destroy_plan)> plan_;
};
