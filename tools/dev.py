#!/usr/bin/env python3
"""Drive the timer over USB serial: dev.py PORT cmd... ; 'shot FILE.png' saves a screenshot."""
import sys, time, zlib, struct, serial

def png(path, w, h, raw):
    rows = bytearray()
    for y in range(h):
        rows.append(0)
        for x in range(w):
            v = raw[(y * w + x) * 2] | (raw[(y * w + x) * 2 + 1] << 8)
            r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
            rows += bytes(((r * 527 + 23) >> 6, (g * 259 + 33) >> 6, (b * 527 + 23) >> 6))
    def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(rows), 6)) + chunk(b'IEND', b''))

s = serial.Serial(sys.argv[1], 115200, timeout=0.2)
for arg in sys.argv[2:]:
    if arg.startswith('sleep '):
        time.sleep(float(arg.split()[1])); continue
    if arg.startswith('log '):
        end = time.time() + float(arg.split()[1])
        while time.time() < end:
            d = s.read(4096)
            if d: sys.stdout.write(d.decode(errors='replace'))
        continue
    s.reset_input_buffer()
    if arg.startswith('shot'):
        out = arg.split()[1]
        s.write(b'shot\n')
        buf = b''; end = time.time() + 10
        while b'SHOT ' not in buf and time.time() < end: buf += s.read(4096)
        i = buf.index(b'SHOT '); j = buf.index(b'\n', i)
        w, h = map(int, buf[i+5:j].split()); data = buf[j+1:]
        while len(data) < w * h * 2 and time.time() < end: data += s.read(65536)
        png(out, w, h, data[:w*h*2]); print('saved', out)
    else:
        s.write((arg + '\n').encode()); time.sleep(0.3)
        d = s.read(4096)
        if d: sys.stdout.write(d.decode(errors='replace'))
