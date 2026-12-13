# Musical Spectrum

**简体中文** · [English](README.en.md) · [下载](https://github.com/Humgic/musical-spectrum/releases/latest) · [性能实测](docs/performance.md) · [构建与测试](https://github.com/Humgic/musical-spectrum/actions/workflows/ci.yml)

把录音转成带音名刻度的频谱图。用 `-l C2 -u C9` 框出七个八度，用 `-b 1.5 -d 4` 截取一个乐句，或用 `--channel 2` 单独检查立体声录音的右声道。

![8 秒的示例频谱图。开头三个 A 音等距上行，中间是调频琶音，右侧有一条直线扫频。](docs/octaves.png)

[试听 Octaves（WAV）](https://github.com/Humgic/musical-spectrum/releases/download/v3.2.0/octaves.wav) · [合成脚本](examples/octaves.py) · [查看原图](docs/octaves.png)

图中前三个音分别是 220、440、880 Hz。每次频率翻倍，纵向距离相同。1.5 秒后，调频琶音在基频上方产生一组边带。5.5 秒开始的指数扫频横跨四个八度，在对数频率轴上画出一条直线。

## 安装与使用

通过 [Homebrew](https://github.com/Humgic/homebrew-spectrum) 安装稳定版。命令 `msa` 和 `spectrum_analyzer` 指向同一个程序。

```sh
brew tap humgic/spectrum
brew install humgic/spectrum/spectrum
msa --version
```

如果 Homebrew 提示配方尚未受信任，请先查看[安装配方](https://github.com/Humgic/homebrew-spectrum/blob/main/Formula/spectrum.rb)。确认后运行 `brew trust --formula humgic/spectrum/spectrum`，再重复安装命令。

```sh
# 截取 1.5 到 5.5 秒，查看 A2 到 C7 之间的谐波
msa take.flac phrase.png -b 1.5 -e 5.5 -l A2 -u C7 -n 8192

# 查看右声道，避免左右声道相加时反相信号抵消
msa stereo.wav right.png --channel 2

# 批量生成图片，降低 PNG 压缩强度
msa samples/ plots/ --fast-png
```

| 参数 | 含义 | 默认值 |
| --- | --- | --- |
| `-b`、`-e`、`-d` | 起点、终点、时长（秒），最多指定两项 | 整段录音 |
| `-l`、`-u` | 频率上下限，接受 `C#4`、`Db4` 或 `440` | 20–20,000 Hz，上限不超过采样率的一半 |
| `-n` | FFT 长度，64 至 32,768 之间的 2 的幂 | 2,048 |
| `-s` | 每秒目标分析帧数，步长取整到采样点 | 100 |
| `--channel` | 选择单个声道，从 1 开始编号 | 各声道取平均 |
| `--fast-png` | 减少压缩时间，像素不变，文件通常更大 | 关闭 |

在 48 kHz 下，2,048 点窗口覆盖约 43 ms，相邻频点相距 23.44 Hz。换成 8,192 点后，频点间距缩至 5.86 Hz，窗口加长到约 171 ms。分析低音谐波时可以用长窗，观察鼓点时可以用短窗。提高 `-s` 只会缩短两次分析之间的时间。

目录模式仅扫描一层，识别 WAV、FLAC、OGG、OGA、AIF、AIFF、MP3、Opus 和 AU。实际解码能力取决于 libsndfile。程序会先检查去掉扩展名后是否重名，忽略英文字母大小写。若有冲突，整批停止写入。已有的同名 PNG 会被替换，请使用独立的输出目录。

## 从源码复现示例

需要 C++17、CMake 3.16+、双精度 FFTW3、libsndfile 和 libpng 1.6+。示例和测试使用 Python 3.8+ 标准库。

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

## 实现与验证

[分块解码](src/audio_processor.cpp) → [周期 Hann 窗与实数 FFT](include/real_fft.hpp) → [对数频率轴与 PNG](src/spectrogram.cpp)

程序每次读取 8,192 帧音频，保留跨块窗口所需的样本。每段录音复用同一个 FFTW 计划。分析帧数超过 1,440 列时，每列逐频点保留最大功率，让短暂的声音在整曲视图中仍然可见。颜色对应 −90 至 0 dBFS。

在同一台 Linux 主机上处理 10 分钟的 48 kHz 单声道测试信号时，峰值常驻内存从 **130.8 MiB 降至 19.4 MiB**，两次输出的 PNG 逐字节一致。[测量条件、FFT 误差和耗时](docs/performance.md)

安装 GoogleTest（macOS 的 `googletest` 或 Debian 的 `libgtest-dev`）后，可运行以下检查。[分块测试](tests/test_stream.cpp)逐频点比对整段信号参考值，[端到端测试](tests/test_cli.py)解码 PNG 并核对音高、声道、时间范围与压缩结果。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DBUILD_BENCHMARKS=ON
cmake --build build --parallel
(cd build && ctest --output-on-failure)
python3 benchmarks/report.py build
python3 benchmarks/memory.py build/msa
```

[MIT 许可证](LICENSE) · [版本记录](https://github.com/Humgic/musical-spectrum/releases)
