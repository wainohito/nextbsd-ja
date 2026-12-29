/* SPDX-License-Identifier: MIT */
/*
 * s2idled: at boot, turns S3 off, allows deep CPU idle (C3) and loads
 * S2Idle.kext; afterwards turns the display on after each sleep (powerd does
 * not know there was one) and logs what the sleep took from the battery.
 * Lid sleep is on while /usr/local/etc/s2idle.lid exists. After a panic the
 * message buffer goes to the partition /usr/local/etc/s2idle.panicdisk names
 * (freebsd-swap, up to 1 MB, used for nothing else), if there is that file.
 * Only for the 12-inch MacBooks; on anything else it does nothing.
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <err.h>
#include <fcntl.h>
#include <kenv.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define	KEXT	"/usr/local/share/nextbsd-sleep-macbook/S2Idle.kext"
#define	PANICFILE "/usr/local/etc/s2idle.panicdisk"	/* names a partition */
#define	PANICLOG "/var/log/s2idle-panic.log"
#define	LIDFILE	"/usr/local/etc/s2idle.lid"

extern char **environ;

static void
say(const char *what, int v)
{
	struct timeval tv;

	gettimeofday(&tv, NULL);
	printf("%jd %s %d\n", (intmax_t)tv.tv_sec, what, v);
	fflush(stdout);
}

static int
get(const char *name)
{
	int v;
	size_t len = sizeof(v);

	return (sysctlbyname(name, &v, &len, NULL, 0) == 0 ? v : -1);
}

static void
run(const char *path, const char *a, const char *b, const char *c)
{
	char *argv[] = { __DECONST(char *, path), __DECONST(char *, a),
	    __DECONST(char *, b), __DECONST(char *, c), NULL };
	pid_t pid;
	int st;

	if (posix_spawn(&pid, path, NULL, NULL, argv, environ) != 0) {
		warn("%s", path);
		return;
	}
	waitpid(pid, &st, 0);
}

/* What the last panic left, added to a file; then the mark is wiped. */
static void
panicked(const char *disk)
{
	static char buf[4096 * 122];
	char path[64];
	FILE *f;
	ssize_t n;
	int fd;

	snprintf(path, sizeof(path), "/dev/%s", disk);
	if ((fd = open(path, O_RDWR)) < 0)
		return;
	n = read(fd, buf, sizeof(buf));
	if (n > 4096 && strncmp(buf, "S2IDLE PANIC", 12) == 0 &&
	    (f = fopen(PANICLOG, "a")) != NULL) {
		say("the last run ended in a panic", 1);
		for (ssize_t i = 0; i < n; i++)
			if (buf[i] != '\0')
				putc(buf[i], f);
		fclose(f);
		memset(buf, 0, 4096);
		if (pwrite(fd, buf, 4096, 0) != 4096)
			warn("%s", path);
	}
	close(fd);
}

static bool
macbook12(void)
{
	char m[KENV_MVALLEN + 1] = "";

	return (kenv(KENV_GET, "smbios.system.product", m, sizeof(m)) > 0 &&
	    (strcmp(m, "MacBook8,1") == 0 || strcmp(m, "MacBook9,1") == 0 ||
	    strcmp(m, "MacBook10,1") == 0));
}

int
main(void)
{
	const char none[] = "NONE";
	struct stat sb;
	char disk[32] = "";
	FILE *f;
	int batt, count, lid, n, tick, want;

	if (!macbook12()) {
		say("not a 12-inch MacBook, nothing to do", 0);
		for (;;)
			pause();
	}
	if (sysctlbyname("hw.acpi.suspend_state", NULL, NULL, none,
	    sizeof(none)) != 0)
		warn("suspend_state");
	if (sysctlbyname("hw.acpi.cpu.cx_lowest", NULL, NULL, "C3", 3) != 0)
		warn("cx_lowest");
	/* Not twice: kextload counts, and unloading would then take two. */
	if (get("hw.s2idle.count") < 0)
		run("/usr/sbin/kextload", KEXT, NULL, NULL);
	if ((f = fopen(PANICFILE, "r")) != NULL) {
		if (fscanf(f, "%31s", disk) == 1) {
			panicked(disk);
			if (sysctlbyname("hw.s2idle.panicdisk", NULL, NULL,
			    disk, strlen(disk) + 1) != 0)
				warn("panicdisk %s", disk);
		}
		fclose(f);
	}
	count = get("hw.s2idle.count");
	say("started, sleeps", count);
	batt = get("hw.acpi.battery.life");
	for (tick = 1;; sleep(1), tick++) {
		n = get("hw.s2idle.count");
		if (n < 0)
			continue;
		want = stat(LIDFILE, &sb) == 0;
		lid = get("hw.s2idle.lid");
		if (lid != want) {
			if (sysctlbyname("hw.s2idle.lid", NULL, NULL, &want,
			    sizeof(want)) != 0)
				warn("lid");
			/* lid=0 puts S3 back as it found it: NONE here. */
			say("lid sleep", want);
		}
		if (n != count) {
			count = n;
			say("woke, sleeps", n);
			run("/usr/bin/caffeinate", "-u", "-t", "3");
			say("  slept seconds", get("hw.s2idle.last_seconds"));
			say("  battery % before", batt);
			batt = get("hw.acpi.battery.life");
			say("  battery % after", batt);
		} else if (tick % 60 == 0) {
			batt = get("hw.acpi.battery.life");
		}
	}
}
