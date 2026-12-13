# Memory and FFT measurements

[中文首页](../README.md) · [English overview](../README.en.md) · [Raw timings](timings.txt)

## Streaming a recording

The CLI converts 8,192 interleaved audio frames at a time into a mono buffer. It retains the last FFT window across reads. An analysis frame is evaluated as soon as its right edge is available. Only the ends of the selected interval are zero-padded. This also works when the FFT window exceeds the decoder block size.

The [memory harness](../benchmarks/memory.py) generates 16-bit, 48 kHz mono WAV files containing a 440 Hz sine wave. It launches a new process for each input and records peak resident memory with `wait4`. Both lengths use a 2,048-point FFT, a 480-sample hop and the same 1,440-column plot. Each cell below represents one process. For each duration the two versions produced identical PNG bytes.

| Duration | [Full-buffer reader](https://github.com/Humgic/musical-spectrum/blob/a0556aa9f0c64dfffeda3d5b7d45b6c40fab30e7/src/audio_processor.cpp) | [Streaming reader](../src/audio_processor.cpp) |
| --- | ---: | ---: |
| 30 seconds | 24.8 MiB | 19.4 MiB |
| 10 minutes | 130.8 MiB | 19.4 MiB |

With a fixed FFT length and channel count, the CLI's largest analysis allocation is bounded by the plot width. For 2,048 samples it stores up to 1,440 × 1,025 doubles, about 11.3 MiB of power values. The image, decoder, FFT buffers and runtime account for additional memory. Library callers who request all columns with `maxColumns = 0` still allocate a matrix proportional to duration.

[Stream tests](../tests/test_stream.cpp) compare the block reader with independently gathered centered windows, including a single sample, impulses at block boundaries, hops larger than one block and a 32,768-point window.

## Single-thread transforms

[RealFFT](../include/real_fft.hpp) precomputes a periodic Hann window with its coherent-gain correction, allocates aligned buffers and reuses an FFTW plan. Each frame produces N/2 + 1 powers. DC and Nyquist have no mirrored partner, so their amplitudes are halved before squaring, or equivalently their powers are multiplied by 0.25. The renderer pools peaks in linear power before converting them to dBFS.

The [comparison](../benchmarks/fft.cpp) processes 6,000 overlapping frames per trial with a 2,048-point window, 480-sample hop and double-precision FFTW using `FFTW_ESTIMATE`. It times windowing, transformation and all 1,025 power values per frame. Reusable plans are constructed before timing. The per-frame baseline also includes allocation and planning. Five processes each rotate the methods through seven trials, yielding 35 observations per row.

| Method | Median time per 6,000 frames | Relative time |
| --- | ---: | ---: |
| Complex input, allocate and plan per frame | 49.486 ms | 2.94× |
| Complex input, reused plan | 29.370 ms | 1.75× |
| Real input, reused plan | 16.828 ms | 1.00× |

The largest absolute discrepancy between reused complex and real plans was **2.78 × 10⁻¹⁶** in normalized linear power across 6,150,000 bin comparisons per process. The benchmark rejects non-finite errors or values above 10⁻¹².

## Complete render

The [Octaves example](../examples/octaves.py) lasts eight seconds and uses an 8,192-sample FFT at 160 analysis frames per second. The [report](../benchmarks/report.py) alternates the two PNG modes and discards one warm-up per mode. Each median covers seven launches, from process creation through decoding, analysis and writing the PNG. Fixture generation is excluded.

| Encoder | Median time | PNG bytes |
| --- | ---: | ---: |
| Default | 151.8 ms | 388,151 |
| `--fast-png` | 77.1 ms | 512,722 |

The faster setting trades compression ratio for time. The [CLI test](../tests/test_cli.py) checks decoded RGB equality.

## Reproduce

The test ran on Linux x86-64 with an AMD EPYC 9V74, GCC 14.2, CMake Release (`-O3`), FFTW 3.3.10, libsndfile 1.2.2 and libpng 1.6.48. No CPU-specific compiler flags or thread pool were used. Timings vary with host load, processor and library builds.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_BENCHMARKS=ON
cmake --build build --parallel
python3 benchmarks/report.py build
python3 benchmarks/memory.py build/msa
```

To compare both readers from a full clone, use the same compiler and dependencies for both builds. The memory harness checks byte equality as well as reporting each process's peak RSS.

```sh
git worktree add --detach build/baseline-src a0556aa9f0c64dfffeda3d5b7d45b6c40fab30e7
cmake -S build/baseline-src -B build/baseline -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/baseline --parallel
python3 benchmarks/memory.py build/baseline/msa build/msa
git worktree remove build/baseline-src
```
