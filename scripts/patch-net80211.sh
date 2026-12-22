#!/usr/bin/env python3
# Patch esp32 core net80211 blob: ieee80211_raw_frame_sanity_check
# rejects deauth/auth/disassoc raw frames (esp_wifi_80211_tx -> 0x102).
# Replaces the function entry with "movi.n a2,0; retw.n" (always accept).
# Idempotent; rerun after every esp32 core update.
import glob, os, shutil, subprocess, sys, tempfile

def find_core():
    if len(sys.argv) > 1:
        return sys.argv[1]
    roots = [os.path.expanduser('~/.arduino15')] + \
            [os.path.expanduser(p) for p in glob.glob('/home/*/.arduino15')]
    cands = []
    for r in roots:
        cands += glob.glob(os.path.join(r, 'packages/esp32/hardware/esp32/*'))
    cands = [c for c in cands if os.path.isdir(c)]
    assert cands, 'esp32 core not found (pass core dir as argv[1])'
    return sorted(cands)[-1]

CORE = find_core()   # .../packages/esp32/hardware/esp32/<ver>
PKG = os.path.dirname(os.path.dirname(os.path.dirname(CORE)))  # .../packages/esp32
TC = glob.glob(os.path.join(PKG, 'tools/xtensa-esp32-elf-gcc/*/bin'))
assert TC, 'xtensa toolchain not found under ' + PKG
BIN = sorted(TC)[-1]
AR = os.path.join(BIN, 'xtensa-esp32-elf-ar')
RE = os.path.join(BIN, 'xtensa-esp32-elf-readelf')
LIB = os.path.join(CORE, 'tools/sdk/esp32/lib/libnet80211.a')

tmp = tempfile.mkdtemp()
shutil.copy(LIB, os.path.join(tmp, 'lib.a'))
subprocess.run([AR, 'x', 'lib.a', 'ieee80211_output.o'], cwd=tmp, check=True)
o = os.path.join(tmp, 'ieee80211_output.o')

# symbol value inside its section (readelf -sW)
val = None
for l in subprocess.run([RE, '-sW', o], capture_output=True, text=True).stdout.splitlines():
    f = l.split()
    if len(f) > 7 and f[-1] == 'ieee80211_raw_frame_sanity_check' and 'FUNC' in l:
        val = int(f[1], 16)
assert val is not None, 'symbol not found'

# section file offset (readelf -SW, column Off)
off = None
for l in subprocess.run([RE, '-SW', o], capture_output=True, text=True).stdout.splitlines():
    if '.text.ieee80211_raw_frame_sanity_check ' in l:
        off = int(l.split()[4], 16)
        break
assert off is not None, 'section not found'

data = bytearray(open(o, 'rb').read())
e = off + val
if data[e:e+4] == bytes([0x0c, 0x02, 0x1d, 0xf0]):
    print('already patched')
else:
    assert data[e:e+3] == bytes([0x36, 0x81, 0x00]), 'unexpected prologue at entry'
    data[e:e+4] = bytes([0x0c, 0x02, 0x1d, 0xf0])  # movi.n a2,0 ; retw.n
    open(o, 'wb').write(data)
    subprocess.run([AR, 'r', 'lib.a', 'ieee80211_output.o'], cwd=tmp, check=True)
    shutil.copy(os.path.join(tmp, 'lib.a'), LIB)
    print('patched at', hex(e))
shutil.rmtree(tmp)
print('done:', LIB)