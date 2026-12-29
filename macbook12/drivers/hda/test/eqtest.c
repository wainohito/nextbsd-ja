/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Compare the integer EQ with floating point, over frequencies and at full scale.
 * cc -O2 -I.. -o eqtest eqtest.c -lm && ./eqtest */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "eq.h"

int
main(void)
{
	static const double f[] = { 30, 60, 100, 134, 200, 300, 500, 1000, 2000, 4000, 8000, 12000, 16000, 20000 };
	double worst = 0;
	int bad = 0;

	for (unsigned i = 0; i < sizeof(f) / sizeof(f[0]); i++) {
		struct eq e; double z[EQ_BANDS][2] = {{0}}, si = 0, so = 0, peak = 0;
		memset(&e, 0, sizeof(e));
		for (int n = 0; n < 44100; n++) {
			int16_t in[2], out[4]; double x;
			in[0] = lrint(8000 * sin(2 * M_PI * f[i] * n / 44100)); in[1] = -in[0];
			eq_convert(&e, true, in, out, 1, 4);
			x = in[0];
			for (unsigned b = 0; b < EQ_BANDS; b++) {
				double c[5], y; for (int k = 0; k < 5; k++) c[k] = eq_coef[b][k] / 134217728.0;
				y = c[0] * x + z[b][0]; z[b][0] = c[1] * x - c[3] * y + z[b][1]; z[b][1] = c[2] * x - c[4] * y; x = y;
			}
			if (fabs(x) < 32767 && fabs(x - out[0]) > worst) worst = fabs(x - out[0]);
			if (out[2] != out[0] || out[3] != out[1]) bad++;
			if (n > 22050) { si += (double)in[0] * in[0]; so += (double)out[0] * out[0]; if (fabs(x) > peak) peak = fabs(x); }
		}
		printf("%6.0f Hz  %+6.1f dB\n", f[i], 10 * log10(so / si));
	}
	/* full-scale noise and square waves: no overflow, and quiet afterwards */
	struct eq e; memset(&e, 0, sizeof(e)); int last = 0;
	for (int n = 0; n < 400000; n++) {
		int16_t v = n >= 300000 ? 0 : (n / 300) % 2 ? 32767 : -32768, in[2] = { v, n < 300000 ? rand() : 0 }, out[4];
		eq_convert(&e, true, in, out, 1, 4);
		if (n > 399000) last |= abs(out[0]) | abs(out[1]);
	}
	printf("largest difference %.2f of 32768, wrong copies %d, left after silence %d\n", worst, bad, last);
	return (worst > 2 || bad || last > 1);
}
