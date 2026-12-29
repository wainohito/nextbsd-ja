/* SPDX-License-Identifier: BSD-2-Clause */
/* tone [-r] [-b BEEPS] [-d DEV] SECONDS [HZ_LEFT HZ_RIGHT AMPLITUDE]: play sines; -r: record and print levels */
#include <sys/soundcard.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int
main(int argc, char **argv)
{
	const char *dev = "/dev/dsp"; int rec = 0, beeps = 0, c, fd, v; static int16_t b[2048];
	while ((c = getopt(argc, argv, "rb:d:")) != -1) if (c == 'r') rec = 1; else if (c == 'b') beeps = atoi(optarg); else if (c == 'd') dev = optarg; else return 1;
	argc -= optind; argv += optind;
	double s = argc > 0 ? atof(argv[0]) : 1, l = argc > 1 ? atof(argv[1]) : 440, r = argc > 2 ? atof(argv[2]) : l, a = argc > 3 ? atof(argv[3]) : 6000;
	if ((fd = open(dev, rec ? O_RDONLY : O_WRONLY)) < 0) { perror(dev); return 1; }
	v = AFMT_S16_LE; ioctl(fd, SNDCTL_DSP_SETFMT, &v); v = 2; ioctl(fd, SNDCTL_DSP_CHANNELS, &v); v = 48000; ioctl(fd, SNDCTL_DSP_SPEED, &v);
	for (long n = 0, end = s * 48000; n < end; n += 1024) {
		if (rec) {
			double e = 0; if (read(fd, b, sizeof(b)) != sizeof(b)) { perror("read"); return 1; }
			for (int i = 0; i < 2048; i++) e += (double)b[i] * b[i];
			if (n / 1024 % 12 == 0) printf("%.1f ", sqrt(e / 2048));
		} else {
			/* beeps: a second of silence, then 0.25 s on, 0.25 s off */
			int on = beeps == 0 || (n >= 48000 && (n - 48000) / 24000 < beeps && (n - 48000) % 24000 < 12000);
			for (int i = 0; i < 1024; i++) { if (!on) { b[2*i] = b[2*i+1] = 0; continue; } b[2*i] = lrint(a * sin(2 * M_PI * l * (n + i) / v)); b[2*i+1] = lrint(a * sin(2 * M_PI * r * (n + i) / v)); }
			if (write(fd, b, sizeof(b)) != sizeof(b)) { perror("write"); return 1; }
		}
	}
	if (rec) puts(""); else ioctl(fd, SNDCTL_DSP_SYNC, 0);
	return 0;
}
