"""Independent integer fixture oracle; no production headers or device access."""
N = 300
T = 123456789
F = 65535


def mix(a, b, w):
    return (a * (F - w) + b * w + 32767) // F


def noise(seed, i, k):
    x = (seed ^ (i * 0x9e3779b9) ^ ((k & 0xffffffff) * 0x85ebca6b) ^ ((k >> 32) * 0xc2b2ae35)) & 0xffffffff
    x = ((x ^ (x >> 16)) * 0x7feb352d) & 0xffffffff
    x = ((x ^ (x >> 15)) * 0x846ca68b) & 0xffffffff
    return (x ^ (x >> 16)) >> 16


def logical(n, g, mirror):
    groups = list(reversed(range((n + g - 1) // g)))
    if mirror:
        groups = [min(i, len(groups) - 1 - i) for i in groups]
    return [i for i in groups for _ in range(g)][:n]


frame = [(0, 0, 0)] * N
for i, k in enumerate(logical(117, 7, True)):
    weight = (k * F + 4) // 8
    frame[i + 3] = (F - weight, 0, weight)
for i, k in enumerate(logical(159, 8, False)):
    tick, rem = divmod(T, 100000)
    weight = mix(noise(42, k, tick), noise(42, k, tick + 1), rem * F // 100000)
    frame[i + 141] = (0, F - weight, weight)
frame = [tuple((mix(0, c, 231 * 257) + 128) // 257 for c in p) for p in frame]
dynamic = sum(sum(p) for p in frame) * 20000
factor = min((1000000 - 30000) * 255 * F // dynamic, (900000 - 35000) * 255 * F // dynamic, F)
frame = [tuple(c * factor // F for c in p) for p in frame]
numerator = 35000 * 255 + sum(sum(p) for p in frame) * 20000
checksum = 14695981039346656037
for p in frame:
    for c in p:
        checksum = ((checksum ^ c) * 1099511628211) & ((1 << 64) - 1)
result = (checksum, (numerator + 254) // 255, factor)
assert result == (0x3eddbd750b7b18b1, 879236, 11336), result
print(f"independent fixture: checksum={checksum:016x} current={result[1]} factor={factor}")
