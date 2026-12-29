/* SPDX-License-Identifier: MIT */
/*
 * applebtuart: the Bluetooth of the MacBook8,1 (12-inch, Early 2015) and the
 * MacBook10,1 (12-inch, 2017).
 *
 * A Broadcom BCM4350C0 (ACPI BCM2E7C) on the Intel Wildcat Point-LP UART
 * 8086:9ce3, or Sunrise Point-LP 8086:9d27 in the 2017 one.  This is an attachment for FreeBSD's uart(4) that also publishes
 * dev.uart.N.bluetooth, in the form NextBSD's bluetoothd and btuart look for
 * (they were made for the Raspberry Pi 5).
 *
 * What is particular to these machines, found out on the 2015 one under Linux:
 *  - 2015 only: PCH GPIO 36 switches the UART between Bluetooth (high) and the SSD's
 *    debug port.
 *  - The chip does not answer if BT_WAKE is low when it is powered up:
 *    BTLP(0) goes before BTPU, and BTLP(1) is never called.
 *  - The chip talks at 3,000,000 bit/s from the start and refuses the command
 *    that changes the speed.  The line stays at that speed whatever the tty is
 *    set to; max_speed says 115200 so that btuart does not try to change it.
 */
#include "opt_acpi.h"

#include <sys/param.h>
#include <sys/systm.h>
#include <sys/bus.h>
#include <sys/kernel.h>
#include <sys/lock.h>
#include <sys/module.h>
#include <sys/mutex.h>
#include <sys/rman.h>
#include <sys/sysctl.h>
#include <machine/bus.h>
#include <machine/cpufunc.h>
#include <machine/resource.h>

#include <contrib/dev/acpica/include/acpi.h>
#include <dev/acpica/acpivar.h>
#include <dev/ic/ns16550.h>
#include <dev/pci/pcireg.h>
#include <dev/pci/pcivar.h>
#include <dev/uart/uart.h>
#include <dev/uart/uart_cpu.h>
#include <dev/uart/uart_bus.h>
#include <dev/uart/uart_dev_ns8250.h>

#include "uart_if.h"
#include "btadv.h"

#define	BT_SPEED	3000000
#define	BT_RCLK		48000000
#define	BT_PATH		"\\_SB.PCI0.URT0.BLTH"
#define	MCR_AUTOFLOW	0x20

#ifndef APPLEBT_TEST
/* LPSS private registers, from lpss_base */
#define	LPSS_CLK	0x00
#define	 LPSS_CLK_EN		0x00000001
#define	 LPSS_CLK_UPDATE	0x80000000
#define	 LPSS_CLK_MN(m, n)	(((m) << 1) | ((n) << 16))
#define	LPSS_RESETS	0x04
#define	 LPSS_RESETS_OFF	0x00000003
#define	LPSS_TX_OVF	0x20
#define	 LPSS_TX_OVF_MASK	0x00000002

/* Both clocks come out at BT_RCLK. */
static const struct applebt_model {
	uint32_t	devid;
	const char	*desc;
	bus_size_t	lpss_base;
	uint32_t	clk_mn;
	bool		wildcat;	/* GPIO 36 switch, TX overflow mask */
} applebt_models[] = {
	{ 0x9ce38086, "MacBook8,1 Bluetooth UART", 0x800,
	    LPSS_CLK_MN(12, 25), true },	/* of 100 MHz */
	{ 0x9d278086, "MacBook10,1 Bluetooth UART", 0x200,
	    LPSS_CLK_MN(2, 5), false },		/* of 120 MHz */
};
#endif

struct applebt_softc {
	struct ns8250_softc	ns8250;		/* first */
	struct btadv		adv;		/* under sc_hwmtx */
	int			power;
};

static int
applebt_uart_attach(struct uart_softc *sc)
{
	struct ns8250_softc *ns = (struct ns8250_softc *)sc;
	int error;

	error = ns8250_bus_attach(sc);
	if (error != 0)
		return (error);
	/* RTS/CTS by the UART itself; setsig keeps this bit. */
	ns->mcr |= MCR_AUTOFLOW;
	uart_setreg(&sc->sc_bas, REG_MCR, ns->mcr);
	uart_barrier(&sc->sc_bas);
	sc->sc_hwiflow = 1;
	sc->sc_hwoflow = 1;
	return (0);
}

static int
applebt_uart_ioctl(struct uart_softc *sc, int request, intptr_t data)
{
	/* ns8250's way writes a register this UART does not have. */
	if (request == UART_IOCTL_IFLOW || request == UART_IOCTL_OFLOW)
		return (0);
	return (ns8250_bus_ioctl(sc, request, data));
}

static int
applebt_uart_param(struct uart_softc *sc, int baudrate, int databits,
    int stopbits, int parity)
{
	return (ns8250_bus_param(sc, BT_SPEED, 8, 1, UART_PARITY_NONE));
}

static int
applebt_uart_receive(struct uart_softc *sc)
{
	struct applebt_softc *bt = (struct applebt_softc *)sc;
	struct uart_bas *bas = &sc->sc_bas;
	int xc;
	uint8_t lsr;

	uart_lock(sc->sc_hwmtx);
	lsr = uart_getreg(bas, REG_LSR);
	while (lsr & LSR_RXRDY) {
		if (uart_rx_full(sc)) {
			/* Leave the rest in the FIFO: RTS holds the chip. */
			break;
		}
		xc = btadv_rx(&bt->adv, uart_getreg(bas, REG_DATA) & 0xff);
		if (lsr & LSR_FE)
			xc |= UART_STAT_FRAMERR;
		if (lsr & LSR_PE)
			xc |= UART_STAT_PARERR;
		uart_rx_put(sc, xc);
		lsr = uart_getreg(bas, REG_LSR);
	}
	uart_unlock(sc->sc_hwmtx);
	return (0);
}

static kobj_method_t applebt_uart_methods[] = {
	KOBJMETHOD(uart_attach,		applebt_uart_attach),
	KOBJMETHOD(uart_detach,		ns8250_bus_detach),
	KOBJMETHOD(uart_flush,		ns8250_bus_flush),
	KOBJMETHOD(uart_getsig,		ns8250_bus_getsig),
	KOBJMETHOD(uart_ioctl,		applebt_uart_ioctl),
	KOBJMETHOD(uart_ipend,		ns8250_bus_ipend),
	KOBJMETHOD(uart_param,		applebt_uart_param),
	KOBJMETHOD(uart_probe,		ns8250_bus_probe),
	KOBJMETHOD(uart_receive,	applebt_uart_receive),
	KOBJMETHOD(uart_setsig,		ns8250_bus_setsig),
	KOBJMETHOD(uart_transmit,	ns8250_bus_transmit),
	KOBJMETHOD(uart_txbusy,		ns8250_bus_txbusy),
	KOBJMETHOD(uart_grab,		ns8250_bus_grab),
	KOBJMETHOD(uart_ungrab,		ns8250_bus_ungrab),
	KOBJMETHOD_END
};

static struct uart_class applebt_uart_class = {
	"applebtuart",
	applebt_uart_methods,
	sizeof(struct applebt_softc),
	.uc_ops = &uart_ns8250_ops,
	.uc_range = 8,
	.uc_rclk = BT_RCLK,
	.uc_rshift = 2,
	.uc_riowidth = 4
};

#ifndef APPLEBT_TEST
static const struct applebt_model *
applebt_model(device_t dev)
{
	u_int i;

	for (i = 0; i < nitems(applebt_models); i++)
		if (pci_get_devid(dev) == applebt_models[i].devid)
			return (&applebt_models[i]);
	return (NULL);
}

static ACPI_STATUS
applebt_acpi(const char *method, int arg)
{
	ACPI_OBJECT o;
	ACPI_OBJECT_LIST l = { 1, &o };
	char path[64];

	o.Type = ACPI_TYPE_INTEGER;
	o.Integer.Value = arg;
	snprintf(path, sizeof(path), "%s.%s", BT_PATH, method);
	return (AcpiEvaluateObject(NULL, path, arg < 0 ? NULL : &l, NULL));
}

/* PCH GPIO 36 high: the UART goes to Bluetooth. */
static void
applebt_select(device_t dev)
{
	uint32_t v, n;
	int base, reg;

	if (!applebt_model(dev)->wildcat)
		return;
	if (ACPI_FAILURE(acpi_GetInteger(NULL, "\\GPBS", &base)) ||
	    base <= 0 || base > 0xfc00) {
		device_printf(dev, "no GPIO base; UART switch left alone\n");
		return;
	}
	reg = base + 0x100 + 8 * 36;
	v = inl(reg);
	n = (v | 0x80000001) & ~0x4;	/* GPIO, output, high */
	if (n != v)
		outl(reg, n);
	device_printf(dev, "GPIO 36: %08x -> %08x\n", v, n);
}

/* Power, clock and reset of the UART itself. */
static int
applebt_clock(device_t dev)
{
	const struct applebt_model *m = applebt_model(dev);
	struct resource *r;
	bus_size_t b = m->lpss_base;
	int rid = PCIR_BAR(0);

	pci_set_powerstate(dev, PCI_POWERSTATE_D0);
	r = bus_alloc_resource_any(dev, SYS_RES_MEMORY, &rid, RF_ACTIVE);
	if (r == NULL)
		return (ENXIO);
	bus_write_4(r, b + LPSS_RESETS, LPSS_RESETS_OFF);
	bus_write_4(r, b + LPSS_CLK, m->clk_mn);
	bus_write_4(r, b + LPSS_CLK, m->clk_mn | LPSS_CLK_EN |
	    LPSS_CLK_UPDATE);
	if (m->wildcat)
		bus_write_4(r, b + LPSS_TX_OVF, LPSS_TX_OVF_MASK);
	DELAY(100);
	/* The firmware leaves flow control on; ns8250's probe refuses that. */
	bus_write_4(r, REG_MCR << 2, 0);
	bus_release_resource(dev, SYS_RES_MEMORY, rid, r);
	return (0);
}
#endif

static int
applebt_set_power(device_t dev, int on)
{
	struct applebt_softc *bt = device_get_softc(dev);
	struct uart_softc *sc = &bt->ns8250.base;

#ifndef APPLEBT_TEST
	ACPI_STATUS st;

	if (on) {
		st = applebt_acpi("BTLP", 0);
		if (ACPI_FAILURE(st))
			device_printf(dev, "BTLP: %s\n",
			    AcpiFormatException(st));
	}
	st = applebt_acpi(on ? "BTPU" : "BTPD", -1);
	if (ACPI_FAILURE(st)) {
		device_printf(dev, "%s: %s\n", on ? "BTPU" : "BTPD",
		    AcpiFormatException(st));
		return (EIO);
	}
#endif
	/* The next byte starts a packet. */
	uart_lock(sc->sc_hwmtx);
	memset(&bt->adv, 0, sizeof(bt->adv));
	uart_unlock(sc->sc_hwmtx);
	bt->power = on;
	if (on)
		pause("btpwr", hz / 5);
	return (0);
}

static int
applebt_power_sysctl(SYSCTL_HANDLER_ARGS)
{
	device_t dev = arg1;
	struct applebt_softc *bt = device_get_softc(dev);
	int error, on;

	on = bt->power;
	error = sysctl_handle_int(oidp, &on, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	return (applebt_set_power(dev, on != 0));
}

static int
applebt_probe(device_t dev)
{
	struct uart_softc *sc = device_get_softc(dev);
	int error;

#ifdef APPLEBT_TEST
	/* QEMU's pci-serial */
	if (pci_get_devid(dev) != 0x00021b36)
		return (ENXIO);
	sc->sc_class = &applebt_uart_class;
	error = uart_bus_probe(dev, 0, 0, BT_RCLK, PCIR_BAR(0), 0, 0);
#else
	if (applebt_model(dev) == NULL ||
	    ACPI_FAILURE(AcpiGetHandle(NULL, BT_PATH, &(ACPI_HANDLE){ NULL })))
		return (ENXIO);
	error = applebt_clock(dev);
	if (error != 0)
		return (error);
	sc->sc_class = &applebt_uart_class;
	error = uart_bus_probe(dev, 2, 4, BT_RCLK, PCIR_BAR(0), 0,
	    UART_F_BUSY_DETECT);
#endif
	if (error > 0)
		return (error);
#ifdef APPLEBT_TEST
	device_set_desc(dev, "Bluetooth UART (test)");
#else
	device_set_desc(dev, applebt_model(dev)->desc);
#endif
	return (BUS_PROBE_SPECIFIC);
}

static int
applebt_attach(device_t dev)
{
	struct sysctl_ctx_list *ctx;
	struct sysctl_oid *tree;
	int error;

	error = uart_bus_attach(dev);
	if (error != 0)
		return (error);
#ifndef APPLEBT_TEST
	applebt_select(dev);
#endif
	(void)applebt_set_power(dev, 1);

	ctx = device_get_sysctl_ctx(dev);
	tree = SYSCTL_ADD_NODE(ctx,
	    SYSCTL_CHILDREN(device_get_sysctl_tree(dev)), OID_AUTO,
	    "bluetooth", CTLFLAG_RD | CTLFLAG_MPSAFE, NULL,
	    "Bluetooth controller on this UART");
	SYSCTL_ADD_PROC(ctx, SYSCTL_CHILDREN(tree), OID_AUTO, "power",
	    CTLTYPE_INT | CTLFLAG_RW | CTLFLAG_MPSAFE, dev, 0,
	    applebt_power_sysctl, "I", "Controller power");
	SYSCTL_ADD_CONST_STRING(ctx, SYSCTL_CHILDREN(tree), OID_AUTO,
	    "bdaddr", CTLFLAG_RD, "", "Empty: the chip has its own address");
	SYSCTL_ADD_INT(ctx, SYSCTL_CHILDREN(tree), OID_AUTO, "max_speed",
	    CTLFLAG_RD, SYSCTL_NULL_INT_PTR, 115200,
	    "Not to be changed by btuart; the line is at 3000000");
	/* Last: this is what bluetoothd looks for. */
	SYSCTL_ADD_CONST_STRING(ctx, SYSCTL_CHILDREN(tree), OID_AUTO,
	    "compat", CTLFLAG_RD, "brcm,bcm4350c0-bt", "Controller");
	return (0);
}

static int
applebt_detach(device_t dev)
{
	(void)applebt_set_power(dev, 0);
	return (uart_bus_detach(dev));
}

static int
applebt_resume(device_t dev)
{
#ifndef APPLEBT_TEST
	(void)applebt_clock(dev);
	applebt_select(dev);
#endif
	return (uart_bus_resume(dev));
}

static device_method_t applebt_methods[] = {
	DEVMETHOD(device_probe,		applebt_probe),
	DEVMETHOD(device_attach,	applebt_attach),
	DEVMETHOD(device_detach,	applebt_detach),
	DEVMETHOD(device_resume,	applebt_resume),
	DEVMETHOD_END
};

static driver_t applebt_driver = {
	uart_driver_name,
	applebt_methods,
	sizeof(struct applebt_softc),
};

DRIVER_MODULE(applebtuart, pci, applebt_driver, NULL, NULL);
MODULE_VERSION(applebtuart, 1);
MODULE_DEPEND(applebtuart, pci, 1, 1, 1);
MODULE_DEPEND(applebtuart, acpi, 1, 1, 1);
