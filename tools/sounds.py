"""Packs the game's sounds into build/sounds.dat: each mp3 in assets/sound decoded by ffmpeg to
22050 Hz mono, peak-normalised and squeezed to IMA ADPCM (4 bits a sample). Layout: "AHS1", a count,
then (offset, samples) per sound, then the data. Order: music, bounce, ohno, crunch, chime, bounce2, bounce3.
Usage: sounds.py REPO_DIR"""
import os, struct, subprocess, sys
NAMES = ["music", "bounce", "ohno", "crunch", "chime", "bounce2", "bounce3"]
STEP = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,
        157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,
        1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
        10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
IDX = [-1,-1,-1,-1,2,4,6,8]

def encode(samples):
    pred, idx, out, hi = 0, 0, bytearray(), None
    for s in samples:
        step = STEP[idx]; d = s - pred; code = 0
        if d < 0: code = 8; d = -d
        diff = step >> 3
        if d >= step: code |= 4; d -= step; diff += step
        if d >= step >> 1: code |= 2; d -= step >> 1; diff += step >> 1
        if d >= step >> 2: code |= 1; diff += step >> 2
        pred = max(-32768, min(32767, pred - diff if code & 8 else pred + diff))
        idx = max(0, min(88, idx + IDX[code & 7]))
        if hi is None: hi = code
        else: out.append(hi | code << 4); hi = None
    if hi is not None: out.append(hi)
    return bytes(out)

root = sys.argv[1]
out_path = os.path.join(root, "build", "sounds.dat")
srcs = [os.path.join(root, "assets", "sound", n + ".mp3") for n in NAMES]
if os.path.exists(out_path) and os.path.getmtime(out_path) > max(map(os.path.getmtime, srcs + [__file__])):
    sys.exit(0)
blobs = []
for path in srcs:
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "1", "-ar", "22050", "-f", "s16le", "-"],
                         check=True, capture_output=True).stdout
    pcm = struct.unpack("<%dh" % (len(raw) // 2), raw[:len(raw) // 2 * 2])
    if os.path.basename(path).startswith("crunch"):  # take the hiss off the crunch's top end
        sm, y = [], 0.0
        for v in pcm:
            y += 0.7 * (v - y)
            sm.append(y)
        pcm = sm
    if os.path.basename(path).startswith("bounce"):  # soften the bounces: no click at the start, fewer harsh highs
        sm, y, fade = [], 0.0, 88  # 4 ms fade-in; one-pole low-pass near 3 kHz
        for k, v in enumerate(pcm):
            y += 0.58 * (v - y)
            sm.append(y * min(1.0, k / fade))
        pcm = sm
    peak = max(1, max(abs(v) for v in pcm))
    g = 30000 / peak
    blobs.append((len(pcm), encode([int(v * g) for v in pcm])))
os.makedirs(os.path.dirname(out_path), exist_ok=True)
head = b"AHS1" + struct.pack("<I", len(blobs))
off = len(head) + 8 * len(blobs)
table = b""
for n, data in blobs:
    table += struct.pack("<II", off, n); off += len(data)
with open(out_path, "wb") as f:
    f.write(head + table + b"".join(d for _, d in blobs))
print("sounds", off)
