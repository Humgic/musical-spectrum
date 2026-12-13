"""Measure peak RSS on two generated PCM files with the same FFT and image size."""
import argparse
import math
import os
from pathlib import Path
import struct
import sys
import tempfile
import wave


def render(executable, source, output):
    args = [str(executable), str(source), str(output), "-n", "2048", "-s", "100"]
    pid = os.posix_spawn(args[0], args, os.environ)
    _, status, usage = os.wait4(pid, 0)
    if status != 0 or not output.is_file():
        raise RuntimeError(f"{executable} failed to render {source.name}")
    # ru_maxrss is in bytes on macOS and KiB on Linux.
    return usage.ru_maxrss / (1024 ** 2 if sys.platform == "darwin" else 1024)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executables", nargs="+", type=Path, help="One or more paths to msa")
    args = parser.parse_args()
    rate = 48000
    tone = struct.pack(f"<{rate}h", *(
        round(20000 * math.sin(math.tau * 440 * i / rate)) for i in range(rate)))
    with tempfile.TemporaryDirectory() as directory:
        for seconds in (30, 600):
            source = Path(directory) / "tone.wav"
            with wave.open(str(source), "wb") as wav:
                wav.setparams((1, 2, rate, 0, "NONE", "NONE"))
                for _ in range(seconds):
                    wav.writeframesraw(tone)
            reference = None
            for index, executable in enumerate(args.executables):
                output = source.with_name(f"plot-{index}.png")
                peak = render(executable.resolve(), source, output)
                print(f"{executable}: {seconds} s, peak RSS {peak:.1f} MiB", flush=True)
                image = output.read_bytes()
                if reference is not None and image != reference:
                    raise RuntimeError("PNG bytes differ between executables")
                reference = image


if __name__ == "__main__":
    main()
