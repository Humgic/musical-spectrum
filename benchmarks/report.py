"""Run five independent FFT comparisons and time a complete CLI render."""
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[1]
build = Path(sys.argv[1] if len(sys.argv) > 1 else 'build').resolve()
samples = {}
for _ in range(5):
    report = subprocess.check_output([build / 'fft_bench'], text=True)
    print(report, end='', flush=True)
    for line in report.splitlines():
        if ' samples (ms) ' in line:
            name = line.split(' median ')[0]
            samples.setdefault(name, []).extend(map(float, line.split(' samples (ms) ')[1].split()))
print('Overall medians')
for name, times in samples.items():
    print(f'{name:15} {len(times)} trials  {statistics.median(times):.3f} ms'
          f'  {statistics.median(times)/statistics.median(samples["reused R2C"]):.2f}x R2C time')

with tempfile.TemporaryDirectory() as folder:
    src = Path(folder) / 'octaves.wav'
    subprocess.run([sys.executable, root / 'examples/octaves.py', src], check=True)
    samples = [[], []]
    for i in range(8):
        for j in range(2):
            mode = (i+j) % 2
            png = Path(folder) / f'{mode}.png'
            args = [build / 'spectrum_analyzer', src, png, '-l', 'C2', '-u', 'C9',
                    '-s', '160', '-n', '8192']
            if mode:
                args.append('--fast-png')
            start = time.perf_counter_ns()
            subprocess.run(args, check=True, stdout=subprocess.DEVNULL)
            elapsed = (time.perf_counter_ns() - start) / 1e6
            if i:  # Discard one warm-up for each mode.
                samples[mode].append(elapsed)
    for mode, title in enumerate(('Default', 'Fast PNG')):
        size = (Path(folder) / f'{mode}.png').stat().st_size
        print(f'{title:10} {statistics.median(samples[mode]):.1f} ms   {size} bytes')
