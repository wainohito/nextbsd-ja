/* SPDX-License-Identifier: MIT */
/* Unload S2Idle for sure: kextunload can say it did when it did not. */
#include <sys/param.h>
#include <sys/linker.h>
#include <err.h>
#include <stdio.h>
#include <string.h>

int
main(void)
{
	struct kld_file_stat s;
	int id = 0;

	while ((id = kldnext(id)) > 0) {
		s.version = sizeof(s);
		if (kldstat(id, &s) != 0 || strcmp(s.name, "S2Idle") != 0)
			continue;
		if (kldunload(id) != 0)
			err(1, "S2Idle");
		puts("S2Idle unloaded");
		return (0);
	}
	puts("S2Idle was not loaded");
	return (0);
}
