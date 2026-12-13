# Measuring the real-input FFT

[中文首页](../README.md) · [English overview](../README.en.md) · [C++ comparison](../benchmarks/fft.cpp) · [Run the report](../benchmarks/report.py)

## What changed

The [earlier CLI](https://github.com/Humgic/musical-spectrum/blob/1e6213da02f7e937f0601c5ba240cad97ebb03c9/src/main.cpp) allocated a spectrum matrix and passed it to the renderer without filling its FFT bins. Its separate audio processor created a complex FFT plan inside the frame loop. Timing that CLI would compare different work.

The repaired path decodes the selected interval, averages channels and centers a periodic Hann window on each analysis position. At the file edges, missing samples are zero-padded. The [transform](../include/real_fft.hpp) precomputes the scaled window, allocates aligned buffers and builds one FFTW plan per stream. A real-valued frame has a conjugate-symmetric spectrum. The transform returns the needed half directly.

For an even window of length N there are N/2 + 1 unique bins. Squared magnitudes are kept in linear units during peak pooling. DC and Nyquist receive their own normalization because they have no mirrored partner. The [renderer](../src/spectrogram.cpp) converts power to dBFS for color mapping. These changes reduce constant work while retaining FFT complexity of O(N log N).

## Single-thread frame comparison

Each method used the same 6,000 overlapping frames of 2,048 samples, a 480-sample hop and double-precision FFTW with `FFTW_ESTIMATE`. Each trial includes windowing, the transform and 1,025 output power values per frame. Audio decoding, plot generation and PNG compression are excluded. Both reusable plans are created before timing.

| Method | Median per 6,000 frames | Time relative to real input |
| --- | ---: | ---: |
| Complex input, allocate and plan per frame | 102.828 ms | 3.04× |
| Complex input, reused plan and buffers | 56.130 ms | 1.66× |
| Real input, reused plan and buffers | 33.821 ms | 1.00× |

The largest absolute difference in normalized linear power between the two reused plans was **2.78 × 10⁻¹⁶** across 6,150,000 comparisons per run. The program rejects non-finite differences and errors above 10⁻¹². The comparison measures this implementation against two complex-input baselines. A library already using real-input transforms can have different results.

## Complete render

The [eight-second example](../examples/octaves.py) uses an 8,192-sample window and 160 analysis frames per second. These are wall times from process launch to exit, including WAV input and PNG output. Both modes produced identical decoded RGB pixels.

| Encoder mode | Median | PNG bytes |
| --- | ---: | ---: |
| Default | 334.1 ms | 388,151 |
| `--fast-png` | 205.1 ms | 512,722 |

The fast setting changes only lossless compression. It saved about 39% of elapsed time on this signal and increased file size by about 32%. Content and host load matter.

## Reproduce

The reference run used a Linux x86-64 environment reporting Intel Xeon Platinum 8370C, GCC 14.2, CMake Release (`-O3`), FFTW 3.3.10 and libpng 1.6.48. No thread pool or CPU-specific compiler flags were enabled. The [raw measurements](timings.txt) show variation across runs.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DBUILD_BENCHMARKS=ON
cmake --build build --parallel
python3 benchmarks/report.py build
```

The report collects seven rotated trials per method in each of five processes, then takes the median of 35 observations per method. It generates the WAV outside the timed region and alternates the two PNG modes, discarding one warm-up for each before recording seven renders per mode. Measurements are specific to this host. Use the same commands to compare another machine.
