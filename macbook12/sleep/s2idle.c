/* SPDX-License-Identifier: MIT */
/*
 * s2idle: a light sleep without S3, as NextSpace-J has on the same Macs.
 *
 * Stops the processes, suspends a few devices (the display, the keyboard), waits until the lid
 * opens, and undoes it all. Clocks, CPUs, the EC, the disk and USB stay on.
 *
 *   hw.s2idle.lid=1        sleep when the lid closes (off at first). Also turns
 *                          S3 off (hw.acpi.suspend_state=NONE), or the system
 *                          would enter it at the same time; 0 puts it back
 *   hw.s2idle.devices=     what to suspend, in this order; missing ones are
 *                          passed over
 *   hw.s2idle.keep=        devices not even told of the sleep. Wi-Fi: it would
 *                          detach, which can bring the kernel down
 *   hw.s2idle.panicdisk=P  after a panic write the message buffer to partition
 *                          P (freebsd-swap, up to 1 MB; its contents are lost)
 *   hw.s2idle.run=S        sleep now, for at most S seconds
 *   hw.s2idle.settle=MS    time for the devices before the processes go on
 *   hw.s2idle.watchdog=S   restart if going to sleep or waking takes longer
 *   hw.s2idle.poll=1       look at the lid while awake too (no lid interrupt)
 *   hw.s2idle.{count,last_seconds,last_wake,last_error,stage}   results
 *
 * Every step is also noted in the message buffer.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/bus.h>
#include <sys/callout.h>
#include <sys/conf.h>
#include <sys/eventhandler.h>
#include <sys/kernel.h>
#include <sys/kerneldump.h>
#include <sys/kthread.h>
#include <sys/limits.h>
#include <sys/lock.h>
#include <sys/malloc.h>
#include <sys/module.h>
#include <sys/msgbuf.h>
#include <sys/mutex.h>
#include <sys/power.h>
#include <sys/proc.h>
#include <sys/reboot.h>
#include <sys/smp.h>
#include <sys/stdarg.h>
#include <sys/syscallsubr.h>
#include <sys/sysctl.h>
#include <vm/vm.h>
#include <vm/pmap.h>
#include <geom/geom.h>
#include <machine/bus.h>
#include <machine/cpu.h>
#include <machine/cpufunc.h>
#include <contrib/dev/acpica/include/acpi.h>
#include <dev/acpica/acpivar.h>

#define	S2_MAXDEV	16

enum { S2_AWAKE, S2_STOPPING, S2_SUSPENDING, S2_ASLEEP, S2_RESUMING,
    S2_CONTINUING };

static struct mtx s2_mtx;
static int s2_chan;			/* only its address is used */
static struct proc *s2_proc;
static struct callout s2_wdog;
static eventhandler_tag s2_lidtag, s2_btntag;
static device_t s2_done[S2_MAXDEV];
static int s2_ndone;
/* Under s2_mtx. */
static bool s2_exit, s2_lidreq, s2_button, s2_event;
static int s2_runreq;
/* Settings and results. */
static int s2_hang, s2_lid, s2_poll, s2_settle = 800, s2_wdsecs = 60;
static int s2_count, s2_secs, s2_error, s2_stage;
static char s2_devices[128] = "vgapci0,spi0", s2_wake[16] = "none";
static char s2_keep[64] = "brcmfmac0", s2_disk[32], *s2_page;
static struct g_kerneldump s2_kd;
static eventhandler_tag s2_paniktag;

static void __printflike(1, 2)
note(const char *fmt, ...)
{
	char buf[160];
	struct timeval tv;
	va_list ap;
	int n;

	/* Not printf(): the console may be the display that is off. */
	microuptime(&tv);
	n = snprintf(buf, sizeof(buf), "s2idle %jd.%03ld: ",
	    (intmax_t)tv.tv_sec, tv.tv_usec / 1000);
	va_start(ap, fmt);
	vsnprintf(buf + n, sizeof(buf) - n - 1, fmt, ap);
	va_end(ap);
	strlcat(buf, "\n", sizeof(buf));
	msgbuf_addstr(msgbufp, -1, buf, 0);
}

static void
s2_bark(void *arg __unused)
{
	note("WATCHDOG: stuck in stage %d, restarting", s2_stage);
	outb(0xcf9, 0x2);
	outb(0xcf9, 0x6);
	DELAY(500000);
	cpu_reset();
}

static void
s2_guard(bool on)
{
	if (on && s2_wdsecs > 0)
		/* Not on CPU 0, where most of the work is. */
		callout_reset_sbt_on(&s2_wdog, s2_wdsecs * SBT_1S, 0, s2_bark,
		    NULL, mp_maxid >= 1 ? 1 : 0, C_DIRECT_EXEC);
	else
		callout_drain(&s2_wdog);
}

/* 1 open, 0 closed, -1 no lid or no answer. */
static int
s2_lidstate(void)
{
	devclass_t dc = devclass_find("acpi_lid");
	device_t dev = dc != NULL ? devclass_get_device(dc, 0) : NULL;
	int v;

	if (dev == NULL || !device_is_attached(dev) ||
	    ACPI_FAILURE(acpi_GetInteger(acpi_get_handle(dev), "_LID", &v)))
		return (-1);
	return (v != 0);
}

static void
s2_lidevent(void *arg __unused, int open)
{
	mtx_lock(&s2_mtx);
	if (!open && s2_lid)
		s2_lidreq = true;
	s2_event = true;
	wakeup(&s2_chan);
	mtx_unlock(&s2_mtx);
}

static void
s2_btnevent(void *arg __unused, int type __unused)
{
	mtx_lock(&s2_mtx);
	s2_button = s2_event = true;
	wakeup(&s2_chan);
	mtx_unlock(&s2_mtx);
}

static device_t
s2_find(const char *name)
{
	char cls[32];
	size_t n = strlen(name);
	devclass_t dc;
	int unit;

	while (n > 0 && name[n - 1] >= '0' && name[n - 1] <= '9')
		n--;
	if (n == 0 || n >= sizeof(cls) || name[n] == '\0')
		return (NULL);
	memcpy(cls, name, n);
	cls[n] = '\0';
	unit = (int)strtol(name + n, NULL, 10);
	dc = devclass_find(cls);
	return (dc != NULL ? devclass_get_device(dc, unit) : NULL);
}

/* As every handler's entry begins; subr_eventhandler.c keeps it to itself. */
struct s2_entry {
	struct eventhandler_entry ee;
	void (*func)(void *);
};

/* EVENTHANDLER_INVOKE() for void (*)(void *), but passing over s2_keep. */
static void
s2_tell(const char *event)
{
	char list[sizeof(s2_keep)], *p = list, *name;
	struct eventhandler_list *el;
	struct eventhandler_entry *ep;
	device_t kept[4];
	int i, n = 0;

	strlcpy(list, s2_keep, sizeof(list));
	while ((name = strsep(&p, ", ")) != NULL && n < 4)
		if (*name != '\0' && (kept[n] = s2_find(name)) != NULL)
			n++;
	/* Locked when found, as _EVENTHANDLER_INVOKE() wants it. */
	if ((el = eventhandler_find_list(event)) == NULL)
		return;
	el->el_runcount++;
	TAILQ_FOREACH(ep, &el->el_entries, ee_link) {
		if (ep->ee_priority == EHE_DEAD_PRIORITY)
			continue;
		for (i = 0; i < n && ep->ee_arg != kept[i]; i++)
			;
		if (i < n) {
			note("%s: not to %s", event,
			    device_get_nameunit(kept[i]));
			continue;
		}
		EHL_UNLOCK(el);
		((struct s2_entry *)ep)->func(ep->ee_arg);
		EHL_LOCK(el);
	}
	if (--el->el_runcount == 0)
		eventhandler_prune_list(el);
	EHL_UNLOCK(el);
}

/* After a panic: a line of text, then the message buffer as it is. */
static void
s2_panicked(void *arg __unused, int howto __unused)
{
	struct dumperinfo *di = &s2_kd.di;
	size_t n, off, size = msgbufp->msg_size;
	int error;

	if (!KERNEL_PANICKED() || s2_disk[0] == '\0' || di->dumper == NULL)
		return;
	if ((off_t)size + 2 * PAGE_SIZE > di->mediasize)
		size = di->mediasize - 2 * PAGE_SIZE;
	dumping++;
	memset(s2_page, 0, PAGE_SIZE);
	snprintf(s2_page, PAGE_SIZE, "S2IDLE PANIC stage %d size %zu wseq %u: %s\n",
	    s2_stage, size, msgbufp->msg_wseq,
	    panicstr != NULL ? panicstr : "?");
	error = di->dumper(di->priv, s2_page, di->mediaoffset, PAGE_SIZE);
	for (off = 0; error == 0 && off < size; off += PAGE_SIZE) {
		n = MIN(PAGE_SIZE, size - off);
		memset(s2_page, 0, PAGE_SIZE);
		memcpy(s2_page, msgbufp->msg_ptr + off, n);
		error = di->dumper(di->priv, s2_page,
		    di->mediaoffset + PAGE_SIZE + off, PAGE_SIZE);
	}
	if (error == 0)
		(void)di->dumper(di->priv, NULL, 0, 0);
	dumping--;
}

static void
s2_orphan(struct g_consumer *cp __unused)
{
	s2_disk[0] = '\0';
}

static struct g_class s2_class = {
	.name = "S2IDLE",
	.version = G_VERSION,
	.orphan = s2_orphan,
};
DECLARE_GEOM_CLASS(s2_class, g_s2idle);

/* Once per load, which then stays: the partition is held open. */
static int
s2_setdisk(SYSCTL_HANDLER_ARGS)
{
	struct g_consumer *cp;
	struct g_geom *gp;
	struct g_provider *pp;
	char name[sizeof(s2_disk)];
	int error, len = sizeof(s2_kd);

	strlcpy(name, s2_disk, sizeof(name));
	error = sysctl_handle_string(oidp, name, sizeof(name), req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	if (s2_disk[0] != '\0')
		return (EBUSY);
	g_topology_lock();
	pp = g_provider_by_name(name);
	if (pp == NULL || pp->mediasize > 1024 * 1024) {
		g_topology_unlock();
		return (pp == NULL ? ENOENT : EINVAL);
	}
	gp = g_new_geomf(&s2_class, "s2idle");
	cp = g_new_consumer(gp);
	error = g_attach(cp, pp);
	if (error == 0) {
		error = g_access(cp, 1, 1, 1);
		if (error != 0)
			g_detach(cp);
	}
	if (error != 0) {
		g_destroy_consumer(cp);
		g_destroy_geom(gp);
		g_topology_unlock();
		return (error);
	}
	g_topology_unlock();
	s2_kd.offset = 0;
	s2_kd.length = OFF_MAX;
	error = g_io_getattr("GEOM::kerneldump", cp, &len, &s2_kd);
	if (error == 0 && (s2_kd.di.mediasize != pp->mediasize ||
	    s2_kd.di.mediaoffset == 0))
		error = EINVAL;
	if (error != 0) {
		g_topology_lock();
		g_access(cp, -1, -1, -1);
		g_detach(cp);
		g_destroy_consumer(cp);
		g_destroy_geom(gp);
		g_topology_unlock();
		return (error);
	}
	s2_page = contigmalloc(PAGE_SIZE, M_TEMP, M_WAITOK | M_ZERO, 0,
	    BUS_SPACE_MAXADDR_32BIT, PAGE_SIZE, 0);
	strlcpy(s2_disk, name, sizeof(s2_disk));
	return (0);
}

static int
s2_suspend(void)
{
	char list[sizeof(s2_devices)], *p = list, *name;
	device_t dev;
	int error;

	strlcpy(list, s2_devices, sizeof(list));
	while ((name = strsep(&p, ", ")) != NULL) {
		if (*name == '\0')
			continue;
		dev = s2_find(name);
		if (dev == NULL || !device_is_attached(dev) ||
		    s2_ndone == S2_MAXDEV) {
			note("no %s", name);
			continue;
		}
		note("suspend %s", name);
		error = BUS_SUSPEND_CHILD(device_get_parent(dev), dev);
		if (error != 0) {
			note("%s: error %d", name, error);
			return (error);
		}
		s2_done[s2_ndone++] = dev;
	}
	return (0);
}

/* Until the lid opens, the power button is pressed or the time is over. */
static const char *
s2_wait(int maxsecs, bool bylid)
{
	sbintime_t end = sbinuptime() + maxsecs * SBT_1S;
	const char *why = NULL;
	int closed = bylid, st;

	while (why == NULL) {
		st = s2_lidstate();
		if (st == 0)
			closed = 1;
		mtx_lock(&s2_mtx);
		if (s2_exit)
			why = "unload";
		else if (s2_button)
			why = "button";
		else if (closed && st != 0)	/* no answer: rather wake */
			why = st == 1 ? "lid" : "lid-error";
		else if (maxsecs > 0 && sbinuptime() >= end)
			why = "timeout";
		else if (!s2_event)
			/* The lid is read once a second, should no event come. */
			msleep_sbt(&s2_chan, &s2_mtx, PWAIT, "s2idle", SBT_1S,
			    SBT_1S / 10, 0);
		s2_event = false;
		mtx_unlock(&s2_mtx);
	}
	return (why);
}

static void
s2_sleep(int maxsecs, bool bylid)
{
	sbintime_t t0;
	const char *why;

	note("=== sleep %d, %s", s2_count + 1, bylid ? "lid" : "asked");
	s2_guard(true);
	s2_stage = S2_STOPPING;
	/* The disk stays on, but the battery may not last. */
	kern_sync(curthread);
	s2_tell("power_suspend_early");
	stop_all_proc();
	s2_tell("power_suspend");
	s2_stage = S2_SUSPENDING;
	s2_ndone = 0;
	bus_topo_lock();
	s2_error = s2_suspend();
	bus_topo_unlock();
	s2_guard(false);

	t0 = sbinuptime();
	if (s2_error == 0) {
		s2_stage = S2_ASLEEP;
		note("asleep");
		why = s2_wait(maxsecs, bylid);
	} else
		why = "error";
	s2_secs = (int)((sbinuptime() - t0) / SBT_1S);
	note("waking: %s, after %d s", why, s2_secs);

	s2_guard(true);
	s2_stage = S2_RESUMING;
	while (s2_hang)
		cpu_spinwait();		/* to try the watchdog */
	bus_topo_lock();
	while (s2_ndone > 0) {
		s2_ndone--;
		note("resume %s", device_get_nameunit(s2_done[s2_ndone]));
		BUS_RESUME_CHILD(device_get_parent(s2_done[s2_ndone]),
		    s2_done[s2_ndone]);
	}
	bus_topo_unlock();
	/*
	 * atopcase(4) is ready only half a second after its resume. libinput
	 * opens the trackpad again when the lid opens; too early, that fails
	 * for good.
	 */
	if (s2_settle > 0)
		pause_sbt("s2sett", s2_settle * SBT_1MS, 0, 0);
	s2_stage = S2_CONTINUING;
	resume_all_proc();
	s2_tell("power_resume");
	s2_guard(false);
	strlcpy(s2_wake, why, sizeof(s2_wake));
	s2_stage = S2_AWAKE;
	s2_count++;
	note("=== awake");
}

static void
s2_main(void *arg __unused)
{
	int last = 1, secs, st;
	bool bylid;

	for (;;) {
		mtx_lock(&s2_mtx);
		if (!s2_exit && !s2_lidreq && s2_runreq == 0)
			msleep(&s2_chan, &s2_mtx, PWAIT, "s2wait",
			    s2_poll ? hz : 0);
		if (s2_exit)
			break;
		bylid = s2_lidreq;
		secs = s2_runreq;
		s2_lidreq = s2_button = s2_event = false;
		s2_runreq = 0;
		mtx_unlock(&s2_mtx);
		if (s2_poll && !bylid) {
			st = s2_lidstate();
			bylid = st == 0 && last == 1 && s2_lid;
			if (st >= 0)
				last = st;
		}
		/* Opened again already? */
		if (bylid && s2_lidstate() != 0)
			bylid = false;
		if (!bylid && secs == 0)
			continue;
		s2_sleep(bylid ? 0 : secs, bylid);
		/* Shut again while waking: the event may have been missed. */
		last = 1;
		if (s2_lid && strcmp(s2_wake, "lid") == 0 &&
		    s2_lidstate() == 0) {
			mtx_lock(&s2_mtx);
			s2_lidreq = true;
			mtx_unlock(&s2_mtx);
		}
		if (strcmp(s2_wake, "lid") != 0 && s2_lidstate() == 0)
			last = 0;
	}
	mtx_unlock(&s2_mtx);
	kproc_exit(0);
}

static int
s2_run(SYSCTL_HANDLER_ARGS)
{
	int error, v = 0;

	error = sysctl_handle_int(oidp, &v, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	if (v < 1 || v > 86400)
		return (EINVAL);
	mtx_lock(&s2_mtx);
	s2_runreq = v;
	wakeup(&s2_chan);
	mtx_unlock(&s2_mtx);
	return (0);
}

static char s2_oldstate[8];

/* S3 out of the way, or back as it was. The caller holds no locks. */
static int
s2_blocks3(bool block)
{
	char none[] = "NONE";
	size_t len = sizeof(s2_oldstate) - 1;
	int error;

	if (block == (s2_oldstate[0] != '\0'))
		return (0);
	if (block) {
		error = kernel_sysctlbyname(curthread, "hw.acpi.suspend_state",
		    s2_oldstate, &len, none, sizeof(none), NULL, 0);
		if (error != 0)
			s2_oldstate[0] = '\0';
	} else {
		error = kernel_sysctlbyname(curthread, "hw.acpi.suspend_state",
		    NULL, NULL, s2_oldstate, strlen(s2_oldstate) + 1, NULL, 0);
		s2_oldstate[0] = '\0';
	}
	return (error);
}

static int
s2_setlid(SYSCTL_HANDLER_ARGS)
{
	int error, v = s2_lid;

	error = sysctl_handle_int(oidp, &v, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	error = s2_blocks3(v != 0);
	if (error != 0)
		return (error);
	mtx_lock(&s2_mtx);
	s2_lid = v != 0;
	mtx_unlock(&s2_mtx);
	return (0);
}

/* The thread waits without a time limit: tell it that polling is on. */
static int
s2_setpoll(SYSCTL_HANDLER_ARGS)
{
	int error, v = s2_poll;

	error = sysctl_handle_int(oidp, &v, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	mtx_lock(&s2_mtx);
	s2_poll = v != 0;
	wakeup(&s2_chan);
	mtx_unlock(&s2_mtx);
	return (0);
}

static SYSCTL_NODE(_hw, OID_AUTO, s2idle, CTLFLAG_RD | CTLFLAG_MPSAFE, 0,
    "Light sleep without S3");
SYSCTL_PROC(_hw_s2idle, OID_AUTO, run, CTLTYPE_INT | CTLFLAG_RW |
    CTLFLAG_MPSAFE, NULL, 0, s2_run, "I", "Sleep for at most this long");
SYSCTL_PROC(_hw_s2idle, OID_AUTO, poll, CTLTYPE_INT | CTLFLAG_RW |
    CTLFLAG_MPSAFE, NULL, 0, s2_setpoll, "I", "Look at the lid every second");
SYSCTL_PROC(_hw_s2idle, OID_AUTO, lid, CTLTYPE_INT | CTLFLAG_RW |
    CTLFLAG_MPSAFE, NULL, 0, s2_setlid, "I", "Sleep when the lid closes");
SYSCTL_STRING(_hw_s2idle, OID_AUTO, devices, CTLFLAG_RW, s2_devices,
    sizeof(s2_devices), "Devices to suspend");
SYSCTL_STRING(_hw_s2idle, OID_AUTO, keep, CTLFLAG_RW, s2_keep,
    sizeof(s2_keep), "Devices not told of the sleep");
SYSCTL_PROC(_hw_s2idle, OID_AUTO, panicdisk, CTLTYPE_STRING | CTLFLAG_RW |
    CTLFLAG_MPSAFE, NULL, 0, s2_setdisk, "A",
    "Partition for the message buffer after a panic");
SYSCTL_INT(_hw_s2idle, OID_AUTO, watchdog, CTLFLAG_RW, &s2_wdsecs, 0,
    "Restart if a transition takes longer, in seconds; 0 never");
SYSCTL_INT(_hw_s2idle, OID_AUTO, settle, CTLFLAG_RW, &s2_settle, 0,
    "Milliseconds between waking the devices and the processes");
SYSCTL_INT(_hw_s2idle, OID_AUTO, hang, CTLFLAG_RW, &s2_hang, 0,
    "Hang on waking on purpose");
SYSCTL_INT(_hw_s2idle, OID_AUTO, count, CTLFLAG_RD, &s2_count, 0, "Sleeps");
SYSCTL_INT(_hw_s2idle, OID_AUTO, last_seconds, CTLFLAG_RD, &s2_secs, 0,
    "Length of the last sleep");
SYSCTL_INT(_hw_s2idle, OID_AUTO, last_error, CTLFLAG_RD, &s2_error, 0,
    "Error of the last sleep");
SYSCTL_INT(_hw_s2idle, OID_AUTO, stage, CTLFLAG_RD, &s2_stage, 0,
    "0 awake");
SYSCTL_STRING(_hw_s2idle, OID_AUTO, last_wake, CTLFLAG_RD, s2_wake, 0,
    "What ended the last sleep");

static int
s2_modevent(module_t mod __unused, int type, void *data __unused)
{
	int error;

	switch (type) {
	case MOD_LOAD:
		mtx_init(&s2_mtx, "s2idle", NULL, MTX_DEF);
		callout_init(&s2_wdog, 1);
		error = kproc_create(s2_main, NULL, &s2_proc, 0, 0, "s2idle");
		if (error != 0) {
			mtx_destroy(&s2_mtx);
			return (error);
		}
		s2_paniktag = EVENTHANDLER_REGISTER(shutdown_final,
		    s2_panicked, NULL, SHUTDOWN_PRI_FIRST);
		s2_lidtag = EVENTHANDLER_REGISTER(acpi_lid_event, s2_lidevent,
		    NULL, EVENTHANDLER_PRI_ANY);
		s2_btntag = EVENTHANDLER_REGISTER(acpi_button_event,
		    s2_btnevent, NULL, EVENTHANDLER_PRI_ANY);
		return (0);
	case MOD_UNLOAD:
		if (s2_disk[0] != '\0')
			return (EBUSY);
		EVENTHANDLER_DEREGISTER(shutdown_final, s2_paniktag);
		(void)s2_blocks3(false);
		EVENTHANDLER_DEREGISTER(acpi_lid_event, s2_lidtag);
		EVENTHANDLER_DEREGISTER(acpi_button_event, s2_btntag);
		mtx_lock(&s2_mtx);
		s2_exit = true;
		wakeup(&s2_chan);
		/* kproc_exit() wakes those who wait for the process. */
		msleep(s2_proc, &s2_mtx, PWAIT, "s2exit", 10 * hz);
		mtx_unlock(&s2_mtx);
		pause("s2unl", hz / 10);
		callout_drain(&s2_wdog);
		mtx_destroy(&s2_mtx);
		return (0);
	default:
		return (EOPNOTSUPP);
	}
}
DEV_MODULE(s2idle, s2_modevent, NULL);
MODULE_VERSION(s2idle, 1);
