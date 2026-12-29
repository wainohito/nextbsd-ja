/*-
 * Copyright (C) 2012-2016 Intel Corporation
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <sys/param.h>
#include <sys/systm.h>
#include <sys/buf.h>
#include <sys/bus.h>
#include <sys/conf.h>
#include <sys/proc.h>
#include <sys/smp.h>
#include <vm/vm.h>

#include <dev/pci/pcireg.h>
#include <dev/pci/pcivar.h>

#include "nvme_private.h"

static int    nvme_pci_probe(device_t);
static int    nvme_pci_attach(device_t);
static int    nvme_pci_detach(device_t);
static int    nvme_pci_suspend(device_t);
static int    nvme_pci_resume(device_t);

static int nvme_ctrlr_setup_interrupts(struct nvme_controller *ctrlr);

static device_method_t nvme_pci_methods[] = {
	/* Device interface */
	DEVMETHOD(device_probe,     nvme_pci_probe),
	DEVMETHOD(device_attach,    nvme_pci_attach),
	DEVMETHOD(device_detach,    nvme_pci_detach),
	DEVMETHOD(device_suspend,   nvme_pci_suspend),
	DEVMETHOD(device_resume,    nvme_pci_resume),
	DEVMETHOD(device_shutdown,  nvme_shutdown),
	DEVMETHOD_END
};

static driver_t nvme_pci_driver = {
	"nvme",
	nvme_pci_methods,
	sizeof(struct nvme_controller),
};

DRIVER_MODULE(applenvme, pci, nvme_pci_driver, NULL, NULL);
MODULE_VERSION(applenvme, 1);
MODULE_DEPEND(applenvme, pci, 1, 1, 1);

static struct _pcsid
{
	uint32_t	devid;
	int		match_subdevice;
	uint16_t	subdevice;
	const char	*desc;
	uint32_t	quirks;
} pci_ids[] = {
	{ 0x2001106b,		0, 0, "Apple S1X NVMe Controller (one command at a time)" },
#ifdef APPLENVME_TEST
	{ 0x00101b36,		0, 0, "applenvme test (QEMU NVMe)" },
#endif
	{ 0x00000000,		0, 0, NULL  }
};

static int
nvme_match(uint32_t devid, uint16_t subdevice, struct _pcsid *ep)
{
	if (devid != ep->devid)
		return 0;

	if (!ep->match_subdevice)
		return 1;

	if (subdevice == ep->subdevice)
		return 1;
	else
		return 0;
}

static int
nvme_pci_probe (device_t device)
{
	struct nvme_controller *ctrlr = DEVICE2SOFTC(device);
	struct _pcsid	*ep;
	uint32_t	devid;
	uint16_t	subdevice;

	devid = pci_get_devid(device);
	subdevice = pci_get_subdevice(device);
	ep = pci_ids;

	while (ep->devid) {
		if (nvme_match(devid, subdevice, ep))
			break;
		++ep;
	}
	if (ep->devid)
		ctrlr->quirks = ep->quirks;

	if (ep->desc) {
		device_set_desc(device, ep->desc);
		return (BUS_PROBE_SPECIFIC);
	}


	return (ENXIO);
}

static int
nvme_ctrlr_allocate_bar(struct nvme_controller *ctrlr)
{
	int error;

	ctrlr->resource_id = PCIR_BAR(0);
	ctrlr->msix_table_resource_id = -1;
	ctrlr->msix_table_resource = NULL;
	ctrlr->msix_pba_resource_id = -1;
	ctrlr->msix_pba_resource = NULL;

	/*
	 * Using RF_ACTIVE will set the Memory Space bit in the PCI command register.
	 * The remaining BARs will get mapped in before they've been programmed with
	 * an address.  To avoid this we'll not set this flag and instead call
	 * bus_activate_resource() after all the BARs have been programmed.
	 */
	ctrlr->resource = bus_alloc_resource_any(ctrlr->dev, SYS_RES_MEMORY,
	    &ctrlr->resource_id, 0);

	if (ctrlr->resource == NULL) {
		nvme_printf(ctrlr, "unable to allocate pci resource\n");
		return (ENOMEM);
	}

	/*
	 * The NVMe spec allows for the MSI-X tables to be placed behind
	 *  BAR 4 and/or 5, separate from the control/doorbell registers.
	 */

	ctrlr->msix_table_resource_id = pci_msix_table_bar(ctrlr->dev);
	ctrlr->msix_pba_resource_id = pci_msix_pba_bar(ctrlr->dev);

	if (ctrlr->msix_table_resource_id >= 0 &&
	    ctrlr->msix_table_resource_id != ctrlr->resource_id) {
		ctrlr->msix_table_resource = bus_alloc_resource_any(ctrlr->dev,
		    SYS_RES_MEMORY, &ctrlr->msix_table_resource_id, 0);
		if (ctrlr->msix_table_resource == NULL) {
			nvme_printf(ctrlr, "unable to allocate msi-x table resource\n");
			return (ENOMEM);
		}
	}
	if (ctrlr->msix_pba_resource_id >= 0 &&
	    ctrlr->msix_pba_resource_id != ctrlr->resource_id &&
	    ctrlr->msix_pba_resource_id != ctrlr->msix_table_resource_id) {
		ctrlr->msix_pba_resource = bus_alloc_resource_any(ctrlr->dev,
		    SYS_RES_MEMORY, &ctrlr->msix_pba_resource_id, 0);
		if (ctrlr->msix_pba_resource == NULL) {
			nvme_printf(ctrlr, "unable to allocate msi-x pba resource\n");
			return (ENOMEM);
		}
	}

	error = bus_activate_resource(ctrlr->dev, ctrlr->resource);
	if (error) {
		nvme_printf(ctrlr, "unable to activate pci resource: %d\n", error);
		return (error);
	}
	if (ctrlr->msix_table_resource != NULL) {
		error = bus_activate_resource(ctrlr->dev, ctrlr->msix_table_resource);
		if (error) {
			nvme_printf(ctrlr, "unable to activate msi-x table resource: %d\n",
			    error);
			return (error);
		}
	}
	if (ctrlr->msix_pba_resource != NULL) {
		error = bus_activate_resource(ctrlr->dev, ctrlr->msix_pba_resource);
		if (error) {
			nvme_printf(ctrlr, "unable to activate msi-x pba resource: %d\n",
			    error);
			return (error);
		}
	}

	return (0);
}

/* nvme_attach() of nvme.c, with this module's own nvme_ctrlr.c. */
static int
applenvme_attach(device_t dev)
{
	struct nvme_controller	*ctrlr = DEVICE2SOFTC(dev);
	int			status;

	status = nvme_ctrlr_construct(ctrlr, dev);
	if (status != 0) {
		nvme_ctrlr_destruct(ctrlr, dev);
		return (status);
	}
	ctrlr->config_hook.ich_func = nvme_ctrlr_start_config_hook;
	ctrlr->config_hook.ich_arg = ctrlr;
	if (config_intrhook_establish(&ctrlr->config_hook) != 0)
		return (ENOMEM);
	return (0);
}

static int
nvme_pci_attach(device_t dev)
{
	struct nvme_controller*ctrlr = DEVICE2SOFTC(dev);
	int status;

	ctrlr->dev = dev;
	status = nvme_ctrlr_allocate_bar(ctrlr);
	if (status != 0)
		goto bad;
	pci_enable_busmaster(dev);
	status = nvme_ctrlr_setup_interrupts(ctrlr);
	if (status != 0)
		goto bad;
	status = applenvme_attach(dev);
	if (status == 0)
		return (0);
bad:
	if (ctrlr->resource != NULL) {
		bus_release_resource(dev, SYS_RES_MEMORY,
		    ctrlr->resource_id, ctrlr->resource);
	}

	if (ctrlr->msix_table_resource != NULL) {
		bus_release_resource(dev, SYS_RES_MEMORY,
		    ctrlr->msix_table_resource_id, ctrlr->msix_table_resource);
	}

	if (ctrlr->msix_pba_resource != NULL) {
		bus_release_resource(dev, SYS_RES_MEMORY,
		    ctrlr->msix_pba_resource_id, ctrlr->msix_pba_resource);
	}

	if (ctrlr->tag)
		bus_teardown_intr(dev, ctrlr->res, ctrlr->tag);

	if (ctrlr->res)
		bus_release_resource(dev, SYS_RES_IRQ,
		    rman_get_rid(ctrlr->res), ctrlr->res);

	if (ctrlr->msi_count > 0)
		pci_release_msi(dev);

	return status;
}

static int
nvme_pci_detach(device_t dev)
{
	struct nvme_controller*ctrlr = DEVICE2SOFTC(dev);
	int rv;

	/* nvme_detach() of nvme.c, with this module's own nvme_ctrlr.c. */
	config_intrhook_drain(&ctrlr->config_hook);
	nvme_ctrlr_destruct(ctrlr, dev);
	rv = 0;
	if (ctrlr->msi_count > 0)
		pci_release_msi(dev);
	pci_disable_busmaster(dev);
	return (rv);
}

static int
nvme_ctrlr_setup_shared(struct nvme_controller *ctrlr, int rid)
{
	int error;

	ctrlr->num_io_queues = 1;
	ctrlr->rid = rid;
	ctrlr->res = bus_alloc_resource_any(ctrlr->dev, SYS_RES_IRQ,
	    &ctrlr->rid, RF_SHAREABLE | RF_ACTIVE);
	if (ctrlr->res == NULL) {
		nvme_printf(ctrlr, "unable to allocate shared interrupt\n");
		return (ENOMEM);
	}

	error = bus_setup_intr(ctrlr->dev, ctrlr->res,
	    INTR_TYPE_MISC | INTR_MPSAFE, NULL, nvme_ctrlr_shared_handler,
	    ctrlr, &ctrlr->tag);
	if (error) {
		nvme_printf(ctrlr, "unable to setup shared interrupt\n");
		return (error);
	}

	return (0);
}

static int
nvme_ctrlr_setup_interrupts(struct nvme_controller *ctrlr)
{
	/* One vector for the admin queue and the one I/O queue. */
	ctrlr->msi_count = min(pci_msi_count(ctrlr->dev), 1);
	if (ctrlr->msi_count > 0 &&
	    pci_alloc_msi(ctrlr->dev, &ctrlr->msi_count) != 0) {
		nvme_printf(ctrlr, "unable to allocate MSI\n");
		ctrlr->msi_count = 0;
	}
	return (nvme_ctrlr_setup_shared(ctrlr, ctrlr->msi_count > 0 ? 1 : 0));
}

static int
nvme_pci_suspend(device_t dev)
{
	struct nvme_controller	*ctrlr;

	ctrlr = DEVICE2SOFTC(dev);
	return (nvme_ctrlr_suspend(ctrlr));
}

static int
nvme_pci_resume(device_t dev)
{
	struct nvme_controller	*ctrlr;

	ctrlr = DEVICE2SOFTC(dev);
	return (nvme_ctrlr_resume(ctrlr));
}
