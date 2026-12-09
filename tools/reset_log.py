import serial, sys, time
s = serial.Serial(sys.argv[1], 115200, timeout=0.2)
s.dtr = False; s.rts = True; time.sleep(0.1); s.rts = False
s.close(); time.sleep(1.5)
s = serial.Serial(sys.argv[1], 115200, timeout=0.2)
end = time.time() + float(sys.argv[2] if len(sys.argv) > 2 else 6)
while time.time() < end:
    d = s.read(4096)
    if d: sys.stdout.write(d.decode(errors='replace'))
