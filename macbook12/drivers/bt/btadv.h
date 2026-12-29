/* SPDX-License-Identifier: MIT */
/*
 * The Bluetooth chip's bytes, one at a time, on their way to the host (H4).
 *
 * The ROM firmware of the MacBook8,1's BCM4350C0 sets bits 4 and 5 of the
 * event type in many LE Advertising Reports (0x10, 0x13, 0x14, 0x20 ...),
 * and hosts drop such reports.  btadv_rx() returns the byte to pass on: the
 * same byte, except for those types.
 */
#ifndef BTADV_H
#define BTADV_H

struct btadv {
	unsigned int	hdr;		/* header bytes still to come */
	unsigned int	left;		/* payload bytes still to come */
	unsigned int	pos;		/* index in the packet, type byte = 0 */
	unsigned int	rep;		/* index in an advertising report */
	unsigned int	replen;		/* that report's data length */
	unsigned int	nrep;		/* reports still to come */
	unsigned char	type;
	unsigned char	adv;		/* 1: LE Meta event; 2: advertising report */
};

static inline unsigned char
btadv_rx(struct btadv *s, unsigned char c)
{
	if (s->hdr == 0 && s->left == 0) {	/* the packet type */
		s->pos = 0;
		s->adv = 0;
		s->type = c;
		s->hdr = c == 4 ? 2 : c == 2 ? 4 : c == 3 ? 3 : 0;
		return (c);
	}
	s->pos++;
	if (s->hdr > 0) {
		s->hdr--;
		if (s->type == 4 && s->pos == 1)
			s->adv = c == 0x3e;
		else if (s->type == 2 && s->pos == 3)
			s->left = c;
		else if (s->type == 2 && s->pos == 4)
			s->left |= (unsigned int)c << 8;
		else if (s->hdr == 0)		/* events and SCO */
			s->left = c;
		return (c);
	}
	s->left--;
	if (s->adv == 0)
		return (c);
	if (s->pos == 3) {			/* the LE subevent */
		s->adv = c == 0x02 ? 2 : 0;
		return (c);
	}
	if (s->pos == 4) {
		s->nrep = c;
		s->rep = 0;
		return (c);
	}
	if (s->nrep == 0)
		return (c);
	/* type, address type, address (6), data length, data, RSSI */
	if (s->rep == 0) {
		if (c > 4 && (c & 0xc8) == 0 && (c & 0x07) <= 4)
			c &= 0x07;
	} else if (s->rep == 8)
		s->replen = c;
	if (s->rep >= 9 && s->rep == 9 + s->replen) {
		s->rep = 0;
		s->nrep--;
	} else
		s->rep++;
	return (c);
}

#endif
