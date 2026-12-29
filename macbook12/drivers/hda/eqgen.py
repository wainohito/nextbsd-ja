#!/usr/bin/env python3
"""Print eq_table.h: the speaker EQ as fixed-point biquads (RBJ cookbook)."""
import math
R = 44100.0
B = [('HS', 20, .707, 10), ('HP', 134, .707, 0), ('HP', 137, .707, 0),
     ('PK', 258, .79, 4), ('PK', 365, 5.05, -2), ('PK', 1800, 2.32, -3.5),
     ('HS', 265, 1.65, -3), ('PK', 875, .62, -10), ('PK', 12800, .56, -14),
     ('PK', 3000, .96, -5), ('PK', 4870, 2.96, -4)]


def biquad(t, f, q, g):
    A = 10 ** (g / 40); w = 2 * math.pi * f / R
    c = math.cos(w); al = math.sin(w) / (2 * q); sa = 2 * math.sqrt(A) * al
    if t == 'HP':
        b = [(1 + c) / 2, -(1 + c), (1 + c) / 2]; a = [1 + al, -2 * c, 1 - al]
    elif t == 'PK':
        b = [1 + al * A, -2 * c, 1 - al * A]; a = [1 + al / A, -2 * c, 1 - al / A]
    else:
        b = [A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c),
             A * ((A + 1) + (A - 1) * c - sa)]
        a = [(A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c),
             (A + 1) - (A - 1) * c - sa]
    return [x / a[0] for x in b] + [a[1] / a[0], a[2] / a[0]]


if __name__ == '__main__':
    print("""/* Made by eqgen.py: the EQ of thomas-shirley/macbook8.1-speaker-driver at
 * 44.1 kHz, biquads {b0, b1, b2, a1, a2}, times 2^27. */
static const int32_t eq_coef[][5] = {""")
    for b in B:
        v = biquad(*b)
        assert max(map(abs, v)) < 15.9
        print("\t{ " + ", ".join(str(round(x * 2 ** 27)) for x in v) +
              " },\t/* %s %g Hz %+g dB */" % (b[0], b[1], b[3]))
    print("};")
