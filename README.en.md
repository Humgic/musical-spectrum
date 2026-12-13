# Musical Spectrum

[简体中文](README.md) · **English** · [Download](https://github.com/Humgic/musical-spectrum/releases/latest) · [Benchmarks](docs/performance.md) · [Build and test](https://github.com/Humgic/musical-spectrum/actions/workflows/ci.yml)

Render pitch-labelled PNG spectrograms from a recording or a directory of samples. Frame seven octaves with `-l C2 -u C9`, isolate a phrase with `-b 1.5 -d 4`, or inspect the right channel of a stereo recording with `--channel 2`.

![Three equally spaced A notes, an FM arpeggio and a rising sweep on a logarithmic pitch axis.](docs/octaves.png)

[Listen to Octaves (WAV)](https://github.com/Humgic/musical-spectrum/releases/download/v3.2.0/octaves.wav) · [Generate the signal](examples/octaves.py) · [Full-size plot](docs/octaves.png)

The first three notes double in frequency from 220 to 440 to 880 Hz. Each octave covers the same vertical distance. At 1.5 seconds the FM arpeggio adds sidebands. At 5.5 seconds an exponential sweep climbs four octaves in a straight line.

## Install and run

Install the stable version from the [Homebrew tap](https://github.com/Humgic/homebrew-spectrum). Both `msa` and `spectrum_analyzer` run the same program.

```sh
brew tap humgic/spectrum
brew install humgic/spectrum/spectrum
msa --version
```

If Homebrew requests trust, review the [formula](https://github.com/Humgic/homebrew-spectrum/blob/main/Formula/spectrum.rb), run `brew trust --formula humgic/spectrum/spectrum` and retry the install.

```sh
# Inspect harmonics from 1.5 to 5.5 seconds
msa take.flac phrase.png -b 1.5 -e 5.5 -l A2 -u C7 -n 8192

# Isolate the right channel to avoid phase cancellation
msa stereo.wav right.png --channel 2

# Render a sample directory with faster lossless compression
msa samples/ plots/ --fast-png
```

| Option | Meaning | Default |
| --- | --- | --- |
| `-b`, `-e`, `-d` | Start, end and duration in seconds. Supply at most two. | Whole recording |
| `-l`, `-u` | Lower and upper bounds, e.g. `C#4`, `Db4` or `440` | 20–20,000 Hz, capped at Nyquist |
| `-n` | FFT length, a power of two from 64 to 32,768 | 2,048 |
| `-s` | Target analysis frames per second, rounded to an integer sample hop | 100 |
| `--channel` | Select one input channel, numbered from 1 | Average all channels |
| `--fast-png` | Spend less time compressing identical pixels, usually producing larger files | Off |

At 48 kHz, a 2,048-sample window covers about 43 ms with 23.44 Hz between FFT bins. An 8,192-sample window covers about 171 ms with 5.86 Hz between bins. Try the longer window for bass harmonics and the shorter one for drum transients. Raising `-s` places observations closer together in time.

Directory mode scans one level for WAV, FLAC, OGG, OGA, AIF, AIFF, MP3, Opus and AU. Decoding depends on libsndfile. Files with matching stems, ignoring ASCII case, stop the batch before any images are written. Use a separate output folder because existing PNGs with matching names are replaced.

## Build and reproduce the plot

Use a C++17 compiler, CMake 3.16+, double-precision FFTW3, libsndfile and libpng 1.6+. The example and tests use the Python 3.8+ standard library.

```sh
# macOS
brew install cmake fftw libsndfile libpng

# Debian / Ubuntu
sudo apt-get install build-essential cmake libfftw3-dev libsndfile1-dev libpng-dev python3
```

```sh
git clone https://github.com/Humgic/musical-spectrum.git
cd musical-spectrum
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
python3 examples/octaves.py build/octaves.wav
./build/msa build/octaves.wav build/octaves.png -l C2 -u C9 -s 160 -n 8192
```

## Implementation and verification

[Block decoding](src/audio_processor.cpp) → [Periodic Hann window and real FFT](include/real_fft.hpp) → [Pitch axis and PNG](src/spectrogram.cpp)

The decoder reads 8,192 audio frames at a time and carries the window overlap across blocks. Each recording uses one FFTW plan. For plots with more analysis frames than the 1,440 available columns, each column retains the peak power per bin so brief events remain visible. Colors span −90 to 0 dBFS.

On a Linux host, streaming reduced peak resident memory from **130.8 to 19.4 MiB** for a ten-minute, 48 kHz mono signal. Both renders produced byte-identical PNGs. [Method, FFT errors and timings](docs/performance.md)

Install GoogleTest (`googletest` on Homebrew or `libgtest-dev` on Debian) before running the checks below. The [streaming tests](tests/test_stream.cpp) compare individual bins with a full-buffer reference. The [CLI test](tests/test_cli.py) decodes the PNGs to verify pitches, channels, time ranges and lossless compression.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON
cmake --build build --parallel
(cd build && ctest --output-on-failure)
python3 benchmarks/report.py build
python3 benchmarks/memory.py build/msa
```

[MIT license](LICENSE) · [Releases](https://github.com/Humgic/musical-spectrum/releases)
