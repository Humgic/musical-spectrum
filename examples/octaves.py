"""Write an eight-second original test signal with only the Python standard library."""
import math
import struct
import sys
import wave

RATE = 48000
TAU = 2 * math.pi
audio = [0.0] * (8 * RATE)


def add(start, duration, note, gain, brightness):
    f = 440.0 * 2 ** ((note - 69) / 12)
    first = round(start * RATE)
    count = min(round(duration * RATE), len(audio) - first)
    for i in range(count):
        t = i / RATE
        phase = TAU * f * t
        edge = min(1.0, t / .009, (count - i) / (RATE * .065))
        env = math.sin(math.pi * edge / 2) ** 2
        index = brightness * math.exp(-5.5 * t)
        audio[first+i] += gain * env * math.exp(-1.8 * t) * math.sin(
            phase + index * math.sin(2 * phase))


# Reference A3, A4, A5. Then change the spectrum while keeping the notes related.
for beat, note in enumerate((57, 69, 81)):
    add(.5 * beat, .43, note, .65, 0)
for i, note in enumerate((57, 64, 71, 72, 76, 71, 69, 64, 53, 60, 67, 69, 72, 67, 64, 60)):
    add(1.5 + i * .25, .72, note, .28, .5 + .16 * (i % 8))
for i, note in enumerate((45, 41, 43)):
    add(1.5 + i * 2, 1.92, note, .31, .58)
for i in range(2 * RATE):
    t = i / RATE
    k = math.log(16) / 2
    phase = TAU * 220 * math.expm1(k * t) / k
    audio[round(5.5 * RATE)+i] += .28 * math.sin(math.pi*t/2) * math.sin(phase)
for i, note in enumerate((57, 64, 69, 71, 76)):
    add(7.5+i/32, .48, note, .16, 1.4)

scale = .95 * 32767 / max(abs(x) for x in audio)
with wave.open(sys.argv[1] if len(sys.argv) > 1 else 'octaves.wav', 'wb') as wav:
    wav.setparams((1, 2, RATE, 0, 'NONE', 'NONE'))
    wav.writeframes(struct.pack(f'<{len(audio)}h', *(round(v*scale) for v in audio)))
