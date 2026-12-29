/* SPDX-License-Identifier: MIT */
/*
 * nbkeys: brightness, keyboard light and volume keys of a MacBook's built-in
 * keyboard. NextBSD's desktop has nothing that acts on them yet.
 * Only listens (no grab), so the desktop still sees every key.
 */
#include <sys/types.h>
#include <sys/backlight.h>
#include <sys/ioctl.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <dev/evdev/input.h>
#include <err.h>
#include <fcntl.h>
#include <glob.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define SCREEN	"/dev/backlight/intel_backlight*"
#define KEYS	"/dev/backlight/atopcase*"

extern char **environ;

static int
find_keyboard(void)
{
	char path[32], name[80];
	int fd, i;

	for (i = 0; i < 32; i++) {
		snprintf(path, sizeof(path), "/dev/input/event%d", i);
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0)
			continue;
		memset(name, 0, sizeof(name));
		if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0 &&
		    strcmp(name, "Apple MacBook Keyboard") == 0)
			return (fd);
		close(fd);
	}
	return (-1);
}

/*
 * Smaller steps where it is dark; the screen never goes fully off.
 * The keyboard driver up to 20261230 always reports 0, so last keeps what
 * was set here.
 */
static void
light(const char *pattern, int dir, int min)
{
	const char *path;
	glob_t g;
	static int last;
	struct backlight_props p;
	int fd, step, v;

	/* The number depends on the model. */
	if (glob(pattern, 0, NULL, &g) != 0) {
		warnx("%s: none", pattern);
		return;
	}
	path = g.gl_pathv[0];
	if ((fd = open(path, O_RDWR | O_CLOEXEC)) < 0) {
		warn("%s", path);
		globfree(&g);
		return;
	}
	memset(&p, 0, sizeof(p));
	if (ioctl(fd, BACKLIGHTGETSTATUS, &p) < 0)
		warn("%s: get", path);
	else {
		v = p.brightness;
		if (min == 0 && v == 0)
			v = last;
		step = v < 10 || (v == 10 && dir < 0) ? 2 : 6;
		v += dir * step;
		p.brightness = v < min ? min : v > 100 ? 100 : v;
		p.nlevels = 0;
		if (ioctl(fd, BACKLIGHTUPDATESTATUS, &p) < 0)
			warn("%s: set", path);
		else if (min == 0)
			last = p.brightness;
	}
	close(fd);
	globfree(&g);
}

static void
volume(const char *arg)
{
	const char *argv[] = { "mixer", arg, NULL };
	posix_spawn_file_actions_t fa;
	pid_t pid;
	int st;

	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
	if (posix_spawn(&pid, "/usr/sbin/mixer", &fa, NULL,
	    __DECONST(char **, argv), environ) == 0)
		waitpid(pid, &st, 0);
	else
		warnx("cannot run mixer");
	posix_spawn_file_actions_destroy(&fa);
}

int
main(int argc, char **argv)
{
	struct input_event ev;
	int fd, one = 1, direct = 12, verbose = argc > 1 && strcmp(argv[1], "-v") == 0;

	setvbuf(stdout, NULL, _IOLBF, 0);
	/* F1-F12 are the media keys, and Fn gives F1-F12, as on macOS. */
	if (argc < 2 || strcmp(argv[1], "-n") != 0)
		if (sysctlbyname("hw.hid.hkbd.apple_fn_mode", NULL, NULL, &one,
		    sizeof(one)) != 0)
			warn("hw.hid.hkbd.apple_fn_mode");
	/*
	 * Keys straight from each keyboard (8) and mouse (4). Through kbdmux
	 * (2), the default, they become AT scancodes, which these keys lack.
	 */
	if (sysctlbyname("kern.evdev.rcpt_mask", NULL, NULL, &direct,
	    sizeof(direct)) != 0)
		warn("kern.evdev.rcpt_mask");
	for (;;) {
		while ((fd = find_keyboard()) < 0)
			sleep(3);
		while (read(fd, &ev, sizeof(ev)) == sizeof(ev)) {
			if (ev.type != EV_KEY || ev.value == 0)
				continue;
			if (verbose && ev.code > 88)
				printf("key %d\n", ev.code);
			switch (ev.code) {
			case KEY_BRIGHTNESSDOWN: light(SCREEN, -1, 1); break;
			case KEY_BRIGHTNESSUP: light(SCREEN, 1, 1); break;
			case KEY_KBDILLUMDOWN: light(KEYS, -1, 0); break;
			case KEY_KBDILLUMUP: light(KEYS, 1, 0); break;
			case KEY_VOLUMEDOWN: volume("vol=-5%"); break;
			case KEY_VOLUMEUP: volume("vol=+5%"); break;
			case KEY_MUTE:
				if (ev.value == 1)
					volume("vol.mute=toggle");
				break;
			}
		}
		close(fd);
		sleep(1);
	}
}
