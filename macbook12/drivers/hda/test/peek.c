/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Look at the running codec and controller of the MacBook8,1 through /dev/mem (root).
 * peek dump | peek sd | peek v NID VERB VAL ... | peek fmt HEX | peek mic HZ SECONDS */
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define BAR 0xc1814000UL
static volatile uint8_t *r; static int mem;
#define R32(o) (*(volatile uint32_t *)(r + (o)))
#define R16(o) (*(volatile uint16_t *)(r + (o)))
#define R8(o) (*(volatile uint8_t *)(r + (o)))
static uint32_t cmd(uint32_t nid, uint32_t verb, uint32_t val)
{
	int i;
	for (i = 0; i < 1000 && (R16(0x68) & 1); i++) usleep(10);
	R16(0x68) = 2; R32(0x60) = nid << 20 | (verb < 0x10 ? verb << 16 : verb << 8) | val; R16(0x68) = 3;
	for (i = 0; i < 1000; i++) { if ((R16(0x68) & 3) == 2) return R32(0x64); usleep(10); }
	return 0xdeadbeef;
}
static uint32_t par(int n, int p) { return cmd(n, 0xf00, p); }
int main(int c, char **v)
{
	if (c > 1 && !strcmp(v[1], "mic")) {
		double f = atof(v[2]), s = atof(v[3]), a = 0, b = 0, e = 0; int fd = open("/dev/dsp", O_RDONLY), x; long n = 0; static int16_t q[2048];
		x = AFMT_S16_LE; ioctl(fd, SNDCTL_DSP_SETFMT, &x); x = 2; ioctl(fd, SNDCTL_DSP_CHANNELS, &x); x = 48000; ioctl(fd, SNDCTL_DSP_SPEED, &x);
		while (n < s * 48000 && read(fd, q, sizeof(q)) == sizeof(q)) for (int i = 0; i < 1024; i++, n++) { double t = q[2*i]; a += t * cos(2*M_PI*f*n/48000); b += t * sin(2*M_PI*f*n/48000); e += t*t; }
		printf("mic: %.0f Hz %.2f, all %.1f\n", f, 2*hypot(a, b)/n, sqrt(e/n)); return 0;
	}
	mem = open("/dev/mem", O_RDWR); r = mmap(0, 0x4000, PROT_READ|PROT_WRITE, MAP_SHARED, mem, BAR);
	if (r == MAP_FAILED) { perror("mmap"); return 1; }
	if (c > 1 && !strcmp(v[1], "v")) for (int i = 2; i + 2 < c; i += 3) { uint32_t n = strtoul(v[i],0,16), w = strtoul(v[i+1],0,16), y = strtoul(v[i+2],0,16); printf("%02x %03x %04x -> %08x\n", n, w, y, cmd(n, w, y)); }
	else if (c > 2 && !strcmp(v[1], "fmt")) {	/* the running output stream's format */
		for (int i = 4; i < 8; i++) { int o = 0x80 + i * 0x20; if (!(R8(o) & 2)) continue;
			R8(o) &= ~2; usleep(200); R16(o + 0x12) = strtoul(v[2], 0, 16); R8(o) |= 2; printf("out%d fmt %04x\n", i, R16(o + 0x12)); }
	} else if (c > 1 && !strcmp(v[1], "sd")) {
		int in = R16(0) >> 8 & 15, out = R16(0) >> 12;
		printf("GCAP %04x GCTL %08x STATESTS %04x INTCTL %08x\n", R16(0), R32(8), R16(0xe), R32(0x20));
		for (int i = 0; i < in + out; i++) { int o = 0x80 + i * 0x20; if (!(R8(o) & 2)) continue;
			uint64_t bd = R32(o+0x18) | (uint64_t)R32(o+0x1c) << 32;
			printf("%s%d CTL %02x%02x%02x STS %02x LPIB %u CBL %u LVI %u FIFOS %u FMT %04x BDL %jx\n", i < in ? "in" : "out", i, R8(o+2), R8(o+1), R8(o), R8(o+3), R32(o+4), R32(o+8), R16(o+0xc), R16(o+0x10), R16(o+0x12), (uintmax_t)bd);
			char *p = mmap(0, 4096, PROT_READ, MAP_SHARED, mem, bd & ~4095UL); uint32_t *b = (uint32_t *)(p + (bd & 4095));
			for (int k = 0; k < 2; k++) printf("  bdl %08x%08x len %u flags %x\n", b[k*4+1], b[k*4], b[k*4+2], b[k*4+3]);
			uint64_t d = b[0] | (uint64_t)b[1] << 32; int16_t *s = (int16_t *)((char *)mmap(0, 8192, PROT_READ, MAP_SHARED, mem, d & ~4095UL) + (d & 4095)); int pk = 0;
			for (int k = 0; k < 1024; k++) if (abs(s[k]) > pk) pk = abs(s[k]);
			printf("  peak %d:", pk); for (int k = 0; k < 16; k++) printf(" %d", s[k]); puts(""); }
	} else {
		static const int nid[] = { 1, 2, 6, 0xa, 0x10, 0x19, 0x1d, 0x24 };
		for (unsigned i = 0; i < 8; i++) { int n = nid[i]; printf("%02x wcaps %08x power %08x stream %02x fmt %04x digi %08x pinctl %02x conn %x eapd %x ampout %02x/%02x caps %08x/%08x pincap %08x\n", n, par(n,9), cmd(n,0xf05,0), cmd(n,0xf06,0), cmd(n,0xa,0), cmd(n,0xf0d,0), cmd(n,0xf07,0), cmd(n,0xf01,0), cmd(n,0xf0c,0), cmd(n,0xb,0xa000), cmd(n,0xb,0x8000), par(n,0x12), par(n,0xd), par(n,0xc)); }
		printf("gpio data %x enable %x dir %x wake %x | tdm %x proc %x\ncoef", cmd(1,0xf15,0), cmd(1,0xf16,0), cmd(1,0xf17,0), cmd(1,0xf18,0), cmd(0x24,0xff0,0), cmd(0x24,0xf03,0));
		for (int i = 0; i < 0x51; i++) { cmd(0x24, 5, i); printf(" %02x=%04x", i, cmd(0x24, 0xc, 0)); } puts("");
	}
	return 0;
}
