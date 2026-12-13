"""End-to-end CLI checks. Decode the exported RGB PNG using only the standard library."""
from pathlib import Path
import math
import struct
import subprocess
import sys
import tempfile
import wave
import zlib


def read_png(path):
    buf = path.read_bytes()
    assert buf[:8] == b'\x89PNG\r\n\x1a\n'
    cursor, blocks = 8, []
    while cursor < len(buf):
        n, tag = struct.unpack_from('>I4s', buf, cursor)
        data = buf[cursor+8:cursor+8+n]
        crc, = struct.unpack_from('>I', buf, cursor+8+n)
        assert zlib.crc32(tag + data) == crc
        cursor += 12 + n
        if tag == b'IHDR':
            w, h, bits, mode, _, _, interlace = struct.unpack('>IIBBBBB', data)
            assert (bits, mode, interlace) == (8, 2, 0)
        if tag == b'IDAT':
            blocks.append(data)
        if tag == b'IEND':
            break
    assert tag == b'IEND' and cursor == len(buf)
    raw = zlib.decompress(b''.join(blocks))
    stride = 1 + 3*w
    assert len(raw) == stride*h
    rows = []
    for y in range(h):
        kind = raw[y*stride]
        row = bytearray(raw[y*stride+1:(y+1)*stride])
        prev = rows[-1] if rows else bytearray(3*w)
        assert kind <= 4
        if kind:
            for x in range(3*w):
                a, b, c = row[x-3] if x>=3 else 0, prev[x], prev[x-3] if x>=3 else 0
                if kind == 4:
                    p = a+b-c
                    da, db, dc = abs(p-a), abs(p-b), abs(p-c)
                    predictor = a if da <= db and da <= dc else b if db <= dc else c
                else:
                    predictor = a if kind == 1 else b if kind == 2 else (a+b)//2
                row[x] = (row[x] + predictor) & 255
        rows.append(row)
    return rows


def run(*args, ok=True):
    r = subprocess.run([sys.argv[1], *map(str, args)], capture_output=True, text=True)
    assert (r.returncode == 0) == ok, (args, r.stdout, r.stderr)
    return r.stdout


def write(path, count, tone):
    with wave.open(str(path), 'wb') as wav:
        wav.setparams((2, 2, 48000, 0, 'NONE', 'NONE'))
        samples = bytearray()
        for i in range(count):
            v = int(26000*math.sin(math.tau*tone(i)*i/48000))
            samples.extend(struct.pack('<hh', v, v))
        wav.writeframes(samples)


def main():
    if not __debug__:
        raise RuntimeError("Run tests with Python assertions enabled")
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        src, out = root/'tones.WAV', root/'plots'
        write(src, 96000, lambda i: 440 if i < 48000 else 880)
        write(root/'silent.wav', 48, lambda i: 0)
        run(root, out, '-l', 'A2', '-u', 'A6', '-n', 8192)
        assert (out/'silent.png').is_file()
        rows = read_png(out/'tones.png')
        assert len(rows) == 762 and len(rows[0]) == 1560*3
        for x, hz in [(450,440), (1170,880)]:
            level = [sum(row[3*x:3*x+3]) for row in rows[76:696]]
            peak = level.index(max(level))
            assert max(level) > 500
            assert abs(peak - 619*math.log2(1760/hz)/4) <= 3, (hz, peak)
        run(src, root/'fast.png', '-l', 'A2', '-u', 'A6', '-n', 8192, '--fast-png')
        assert read_png(root/'fast.png') == rows
        silent = read_png(out/'silent.png')
        assert max(sum(r[900:903]) for r in silent[76:696]) < 200
        run(src, root/'end.png', '-e', 2, '-d', 1)
        run(src, root/'start.png', '-b', 1, '-d', 1)
        assert (root/'end.png').read_bytes() == (root/'start.png').read_bytes()
        for args in [('-s',0), ('-s',96000), ('-n',501), ('-l',0), ('-u','nan'),
                     ('-l','C7','-u','C4'), ('-b',10), ('-b',0,'-e',1,'-d',1)]:
            run(src, out, *args, ok=False)
        run(root/'missing.wav', out, ok=False)
        print('Verified lossless fast mode, PNG integrity, 440 and 880 Hz, short silence, time ranges and errors.')


if __name__ == '__main__':
    main()
