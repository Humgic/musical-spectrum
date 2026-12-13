# Musical Spectrum

[简体中文](README.md) · **English**　 /　 [Signal generator](examples/octaves.py) · [Benchmarks](docs/performance.md) · [Homebrew](https://github.com/Humgic/homebrew-spectrum) · [MIT](LICENSE)

Turn a recording or a directory of samples into pitch-labelled PNG spectrograms. Select a phrase in seconds and set the frequency range in notes or hertz. Equal distances on the vertical axis correspond to equal musical intervals.

![Actual CLI output showing reference tones at 220, 440 and 880 Hz followed by FM notes and a four-octave sweep.](docs/octaves.png)

**Octaves · 8 seconds**　The first three notes are A3, A4 and A5. The arpeggio introduces FM sidebands. At 5.5 seconds a logarithmic sweep starts at 220 Hz and climbs four octaves in a straight line. The commands below produce this image.

## Build and reproduce the plot

Use the current `main` branch with a C++17 compiler, CMake 3.16+, double-precision FFTW3, libsndfile and libpng 1.6+. The signal generator uses the Python 3 standard library.

```sh
# macOS
brew install cmake fftw libsndfile libpng
```

```sh
# Debian / Ubuntu
sudo apt-get install build-essential cmake libfftw3-dev libsndfile1-dev libpng-dev python3
```

Run from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel
python3 examples/octaves.py build/octaves.wav
./build/msa build/octaves.wav build/octaves.png -l C2 -u C9 -s 160 -n 8192
```

`msa` is a short name for `spectrum_analyzer`. See the [Homebrew tap](https://github.com/Humgic/homebrew-spectrum) for the current branch installation. Historical source archives and tags predate the corrected analysis path.

## Analyze a recording

```sh
./build/msa take.flac phrase.png -b 1.5 -d 5 -l A2 -u C7
./build/msa samples/ plots/ --fast-png
```

| Option | Meaning | Default |
| --- | --- | --- |
| `-b`, `-e`, `-d` | Start, end and duration in seconds. Supply at most two. | Whole file |
| `-l`, `-u` | Lower and upper bounds, e.g. `C#4`, `Db4` or `440` | 20–20,000 Hz, capped at Nyquist |
| `-s` | Target analysis frames per second, rounded to an integer sample hop | 100 |
| `-n` | FFT length, powers of two from 64 to 32,768 | 2,048 |
| `--fast-png` | Write larger, losslessly compressed PNGs more quickly | Off |

Use a longer window for bass harmonics and a shorter window for transients. Increasing the frame rate gives more closely spaced observations. Bin spacing remains the sample rate divided by the FFT length.

Channels are averaged before analysis, so opposite phases can cancel. Directory mode scans one level for WAV, FLAC, OGG, OGA, AIF, AIFF, MP3, Opus and AU files. Codec support depends on libsndfile. A directory output uses the input stem plus `.png`. Choose a fresh output folder to avoid overwriting existing images.

## Implementation and checks

[Reading and framing](src/audio_processor.cpp) → [Real FFT](include/real_fft.hpp) → [Pitch axis and rendering](src/spectrogram.cpp)

Each stream reuses a periodic Hann window and a real-input FFT plan. For long clips, the renderer keeps the maximum power per bin within each display column. The scale spans −90 to 0 dBFS.

On one Linux host, 6,000 windowed frames took **33.82 ms** to transform and convert to power, against **56.13 ms** with a reused complex FFT plan. [Methods, error bounds and full render timings](docs/performance.md)

With GoogleTest and Python 3 installed, run the [unit tests](tests/test_main.cpp), [PNG checks](tests/test_cli.py) and [timing harness](benchmarks/report.py).

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON
cmake --build build --parallel
(cd build && ctest --output-on-failure)
python3 benchmarks/report.py build
```

[Release history](https://github.com/Humgic/musical-spectrum/releases) · [MIT license](LICENSE)
