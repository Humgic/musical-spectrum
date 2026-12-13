# Musical Spectrum

**简体中文** · [English](README.en.md)　 /　 [示例信号](examples/octaves.py) · [性能实测](docs/performance.md) · [Homebrew](https://github.com/Humgic/homebrew-spectrum) · [MIT](LICENSE)

把一段录音或一整个采样目录转换成带音名刻度的频谱图。用 `-l C2 -u C9` 框出七个八度，或用秒数截取一个乐句。横轴是时间，纵轴按音高排列，相隔一个八度的两个频率在图上的距离始终相等。

![程序实际输出。前三个音为 A3、A4、A5，中段是调频音色，右侧为跨四个八度的上行扫频。](docs/octaves.png)

**Octaves · 8 秒**　前 1.5 秒依次是 220、440 和 880 Hz。中段的短音使用调频合成。5.5 秒处开始的指数扫频在对数频率轴上是一条直线。上图由下面的命令直接生成。

## 从源码生成第一张图

当前实现位于 `main`。需要 C++17、CMake 3.16+、双精度 FFTW3、libsndfile 和 libpng 1.6+。示例脚本仅使用 Python 3 标准库。

```sh
# macOS
brew install cmake fftw libsndfile libpng
```

```sh
# Debian / Ubuntu
sudo apt-get install build-essential cmake libfftw3-dev libsndfile1-dev libpng-dev python3
```

在仓库根目录运行以下命令。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --parallel
python3 examples/octaves.py build/octaves.wav
./build/msa build/octaves.wav build/octaves.png -l C2 -u C9 -s 160 -n 8192
```

`msa` 与 `spectrum_analyzer` 指向同一个可执行文件。直接使用 Homebrew 时请看[当前分支的安装方式](https://github.com/Humgic/homebrew-spectrum)。旧标签和历史源码压缩包不含这次修复。

## 分析自己的录音

```sh
# 单个文件，截取从 1.5 秒开始的 5 秒
./build/msa take.flac phrase.png -b 1.5 -d 5 -l A2 -u C7

# 批量转换当前目录的音频，输出到单独的目录
./build/msa samples/ plots/ --fast-png
```

| 参数 | 用途 | 默认值 |
| --- | --- | --- |
| `-b`、`-e`、`-d` | 开始、结束、持续时间，单位为秒。最多给两项 | 全曲 |
| `-l`、`-u` | 音名或 Hz，如 `C#4`、`Db4`、`440` | 20–20,000 Hz，上限受采样率限制 |
| `-s` | 每秒目标分析帧数，按整采样点取步长 | 100 |
| `-n` | FFT 长度，64 至 32,768 之间的 2 的幂 | 2,048 |
| `--fast-png` | 降低 PNG 压缩强度，像素保持一致 | 关闭 |

看低音的谐波可以增大 `-n`，看鼓点瞬态可以缩短窗口。提高 `-s` 会让相邻分析帧靠得更近，频率分辨率仍由采样率和窗口长度决定。

多声道音频先取各声道的算术平均，反相内容可能抵消。目录模式只扫描一层，支持的扩展名包括 WAV、FLAC、OGG、AIFF、MP3、Opus 和 AU，实际解码能力取决于本机 libsndfile。输出使用原文件名加 `.png`，请选用独立目录以免覆盖同名旧图。

## 计算与验证

[读取与分帧](src/audio_processor.cpp) → [实数 FFT](include/real_fft.hpp) → [音高刻度与 PNG](src/spectrogram.cpp)

使用周期 Hann 窗和可复用的实数 FFT 计划。长录音的每一帧都参与计算，同一显示列内按频点保留最大功率。颜色对应单边幅度的 dBFS 标度，范围为 −90 至 0 dBFS。

在一次 Linux 单线程测试中，6,000 帧的加窗、变换和功率计算耗时中位数为 **33.82 ms**，复用计划的复数 FFT 为 **56.13 ms**。读写文件、绘图和压缩另计。[基准方法、误差与完整出图耗时](docs/performance.md)

安装 GoogleTest 后可以运行[单元测试](tests/test_main.cpp)和[端到端测试](tests/test_cli.py)。后者会回读 PNG 并检查频率位置、时间范围和两种压缩方式的像素一致性。

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON
cmake --build build --parallel
(cd build && ctest --output-on-failure)
python3 benchmarks/report.py build
```

[历史版本](https://github.com/Humgic/musical-spectrum/releases) · [MIT 许可证](LICENSE)
