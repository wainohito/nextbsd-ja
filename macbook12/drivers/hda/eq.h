/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Stereo S16 -> what the MacBook8,1's speakers want: EQ, and each side twice
 * (FL FR RL RR). Integer only; also built in userland by test/eqtest.c.
 */
#include "eq_table.h"

#define	EQ_BANDS	(sizeof(eq_coef) / sizeof(eq_coef[0]))
#define	EQ_FRAC		27
#define	EQ_UP		12	/* extra bits for the samples in between */

struct eq {
	int64_t	z[2][EQ_BANDS][2];
};

static inline int16_t
eq_sample(struct eq *e, int ch, int16_t in)
{
	int64_t x = (int64_t)in * (1 << EQ_UP), y;
	unsigned int i;

	for (i = 0; i < EQ_BANDS; i++) {	/* transposed direct form II */
		const int32_t *c = eq_coef[i];
		int64_t *z = e->z[ch][i];

		y = (c[0] * x + z[0] + (1 << (EQ_FRAC - 1))) >> EQ_FRAC;
		z[0] = c[1] * x - c[3] * y + z[1];
		z[1] = c[2] * x - c[4] * y;
		x = y;
	}
	x = (x + (1 << (EQ_UP - 1))) >> EQ_UP;
	return (x > 32767 ? 32767 : x < -32768 ? -32768 : x);
}

static inline void
eq_convert(struct eq *e, bool on, const int16_t *in, int16_t *out,
    unsigned int frames, unsigned int outch)
{
	unsigned int c;

	for (; frames > 0; frames--, in += 2, out += outch)
		for (c = 0; c < 2; c++) {
			out[c] = on ? eq_sample(e, c, in[c]) : in[c];
			if (outch == 4)
				out[c + 2] = out[c];
		}
}
