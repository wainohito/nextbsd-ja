/* SPDX-License-Identifier: GPL-2.0-or-later */
/*
 * Sound of the MacBook8,1 (12-inch, Early 2015): speakers, headphones and the
 * internal microphone on its Cirrus Logic CS4208. Used with applehdac.c.
 *
 * The speakers hang on converter 0x0a -> pin 0x1d as 4-channel TDM at 44.1 kHz,
 * behind amplifiers EFI sets up at power on. The register values and their order
 * are those of thomas-shirley/macbook8.1-speaker-driver (GPL-2.0-or-later), by
 * way of NextSpace-J's MacBook8.1 patches. Whatever the general hdaa(4) sets up
 * besides (input paths, digital outputs) can upset the codec's clock (coefficient
 * 0x1f: 0 is good, 0x400 a fault that stays until power off), so it isn't done.
 *
 * One playback channel goes to the speakers or, while something is plugged in,
 * to the headphones; the DMA buffer is the same in both cases.
 */
#include "opt_snd.h"

#include <dev/sound/pcm/sound.h>
#include <sys/taskqueue.h>

#include <dev/sound/pci/hda/hda_reg.h>
#include <dev/sound/pci/hda/hdac.h>

#include "mixer_if.h"
#include "eq.h"

#define	N_AFG		0x01
#ifdef APPLEHDA_TEST			/* QEMU's hda-duplex */
#define	CODEC_ID	0x1af40022
#define	N_SPK_DAC	0x02
#define	N_SPK_PIN	0x03
#define	N_HP_DAC	0x02
#define	N_HP_PIN	0x03
#define	N_ADC		0x04
#define	N_MIC_PIN	0x05
#define	OUTCH		2
#else
#define	CODEC_ID	0x10134208
#define	N_SPK_DAC	0x0a
#define	N_SPK_PIN	0x1d
#define	N_HP_DAC	0x02
#define	N_HP_PIN	0x10
#define	N_ADC		0x06
#define	N_MIC_PIN	0x19
#define	OUTCH		4
#endif
#define	N_VENDOR	0x24
#define	ADC_MIC		2		/* the internal microphone's input */

#define	RATE		44100
#define	FMT(ch)		(0x4000 | 0x10 | ((ch) - 1))	/* 44.1 kHz, 16 bit */
/*
 * The headphones' converter plays nothing of a 4-channel stream. Each stereo
 * sample is in the buffer twice for the speakers: that is 2 channels at 88.2 kHz.
 */
#ifdef APPLEHDA_TEST
#define	FMT_HP		FMT(2)
#else
#define	FMT_HP		(FMT(2) | 1 << 11)
#endif
#define	PLAYSZ		16384		/* stereo; the DMA buffer is larger */
#define	RECSZ		16384
#define	RATIO		(OUTCH / 2)

void	applehdac_stream_format(device_t, int, int, int);

struct cs_softc;
struct cs_chan {
	struct cs_softc	*sc;
	struct snd_dbuf	*b;
	struct pcm_channel *c;
	int		dir;		/* 1: play */
	int		sid;		/* stream number, 0: stopped */
	uint32_t	blksz, blkcnt;
	uint32_t	pos;		/* play: converted up to here */
};

struct cs_softc {
	device_t	dev, pcm;
	struct mtx	*lock;		/* the controller's */
	struct cs_chan	play, rec;
	int16_t		*soft;		/* what sound(4) writes to */
	bus_dma_tag_t	tag;
	bus_dmamap_t	map;
	int16_t		*dma;
	bus_addr_t	paddr;
	struct eq	eq;
	int		eq_on, headphones, plugged_hw;
	struct timeout_task jack;
	bool		going;
};

static uint32_t cs_fmts[] = { SND_FORMAT(AFMT_S16_LE, 2, 0), 0 };
static struct pcmchan_caps cs_caps = { RATE, RATE, cs_fmts, 0 };

static uint32_t
cmd(struct cs_softc *sc, int nid, uint32_t verb, uint32_t val)
{
	/* verb: 12 bits with 8 of value, or 4 bits with 16 of value */
	return (hda_command(sc->dev, (uint32_t)nid << 20 |
	    (verb < 0x10 ? verb << 16 : verb << 8) | val));
}

#define	V_FMT		0x2
#define	V_AMP		0x3
#define	V_COEF_SET	0x4
#define	V_COEF_IDX	0x5
#define	V_COEF_GET	0xc
#define	V_GET_FMT	0xa
#define	V_CONNSEL	0x701
#define	V_PROC		0x703
#define	V_POWER		0x705
#define	V_STREAM	0x706
#define	V_PINCTL	0x707
#define	V_DIGI1		0x70d
#define	V_GPIO_DATA	0x715
#define	V_GPIO_ENABLE	0x716
#define	V_GPIO_DIR	0x717
#define	V_GPIO_WAKE	0x718
#define	V_CHANNELS	0x72d
#define	V_TDM		0x7f0
#define	V_GET_STREAM	0xf06
#define	V_GET_SENSE	0xf09
#define	V_GET_DIGI	0xf0d
#define	V_GET_GPIO	0xf15
#define	V_GET_TDM	0xff0

static uint32_t
coef_get(struct cs_softc *sc, int idx)
{
	cmd(sc, N_VENDOR, V_COEF_IDX, idx);
	return (cmd(sc, N_VENDOR, V_COEF_GET, 0));
}

static void
coef(struct cs_softc *sc, int idx, int val)
{
	cmd(sc, N_VENDOR, V_COEF_IDX, idx);
	cmd(sc, N_VENDOR, V_COEF_SET, val);
}

/* The coefficients as EFI leaves them with its clock locked. */
static const uint16_t cs_coefs[][2] = {
	{ 0x00, 0x00c4 }, { 0x02, 0x003a }, { 0x03, 0x0baa }, { 0x04, 0x0c04 },
	{ 0x05, 0x1000 }, { 0x06, 0x9f9f }, { 0x07, 0x9f9f }, { 0x08, 0x1f1f },
	{ 0x09, 0x1f1f }, { 0x0a, 0x1f1f }, { 0x0b, 0x1f1f }, { 0x0c, 0x9f9f },
	{ 0x0d, 0x9f9f }, { 0x0e, 0x9f9f }, { 0x0f, 0x9f9f }, { 0x10, 0x1f1f },
	{ 0x11, 0x1f1f }, { 0x12, 0x1f1f }, { 0x13, 0x1f1f }, { 0x18, 0x0400 },
	{ 0x19, 0x0088 }, { 0x1a, 0x00f3 }, { 0x1b, 0x0002 }, { 0x1c, 0x0103 },
	{ 0x1d, 0x0bdf }, { 0x1e, 0x016d }, { 0x22, 0x0080 }, { 0x25, 0x0001 },
	{ 0x33, 0x0821 }, { 0x34, 0x3b21 }, { 0x36, 0x0034 },
};

static void
cs_coef_image(struct cs_softc *sc)
{
	int i;

	for (i = 0; i < nitems(cs_coefs); i++)
		coef(sc, cs_coefs[i][0], cs_coefs[i][1]);
	coef(sc, 0x40, 0x9999);		/* test mode on */
	coef(sc, 0x50, 0x00cb);
	coef(sc, 0x40, 0x0000);
}

static void
cs_say(struct cs_softc *sc, const char *when)
{
	device_printf(sc->dev, "%s: clock 0x%x (0 is good), coef1 0x%x, tdm %u, "
	    "gpio 0x%x, digital 0x%x, stream 0x%x\n", when, coef_get(sc, 0x1f),
	    coef_get(sc, 0x01), cmd(sc, N_VENDOR, V_GET_TDM, 0),
	    cmd(sc, N_AFG, V_GET_GPIO, 0), cmd(sc, N_SPK_DAC, V_GET_DIGI, 0),
	    cmd(sc, N_SPK_DAC, V_GET_STREAM, 0));
}

static void
cs_codec_init(struct cs_softc *sc)
{
	cs_say(sc, "as EFI left it");
	cmd(sc, N_AFG, V_POWER, 0);
	cmd(sc, N_VENDOR, V_PROC, 1);
	coef(sc, 0x22, 0x0080);
	coef(sc, 0x2a, 0x0000);
	coef(sc, 0x03, coef_get(sc, 0x03) & ~0xf000);
	coef(sc, 0x01, coef_get(sc, 0x01) & ~0x03ff);
	coef(sc, 0x00, coef_get(sc, 0x00) | 0x0004);
	cs_coef_image(sc);

	/* GPIO 0 is the speakers' mute; 4 and 5 (amplifier power) are EFI's */
	cmd(sc, N_AFG, V_GPIO_WAKE, 0x01);
	cmd(sc, N_AFG, V_GPIO_DIR, 0x01);
	cmd(sc, N_AFG, V_GPIO_ENABLE, 0x09);
	cmd(sc, N_VENDOR, V_TDM, 1);

	/* headphones: 0 dB, the volume is sound(4)'s */
	cmd(sc, N_HP_DAC, V_POWER, 0);
	cmd(sc, N_HP_DAC, V_AMP, 0xb000 | 0x7f);
	cmd(sc, N_HP_PIN, V_AMP, 0xb000 | 0x42);
	cmd(sc, N_HP_PIN, V_POWER, 0);		/* EFI leaves it in D3 */
	cmd(sc, N_HP_PIN, V_PINCTL, 0xc0);

	cmd(sc, N_SPK_PIN, V_CONNSEL, 0);
	cmd(sc, N_SPK_PIN, V_PINCTL, 0x40);
	cmd(sc, N_AFG, V_GPIO_DATA, 0x01);

	cmd(sc, N_MIC_PIN, V_PINCTL, 0x20);
	cmd(sc, N_ADC, V_CONNSEL, ADC_MIC);
	cs_say(sc, "set up");
}

/* Stream number, then the format if it's another one, as Linux does. */
static void
cs_converter(struct cs_softc *sc, int nid, int sid, int fmt)
{
	cmd(sc, nid, V_POWER, 0);
	cmd(sc, nid, V_STREAM, sid << 4);
	if (cmd(sc, nid, V_GET_FMT, 0) != fmt)
		cmd(sc, nid, V_FMT, fmt);
}

/* Point the running stream at the speakers or the headphones. */
static void
cs_route(struct cs_softc *sc)
{
	device_t up = device_get_parent(device_get_parent(sc->dev));
	int sid = sc->play.sid;

	mtx_assert(sc->lock, MA_OWNED);
	/* never the same stream on both: the speakers would stay silent */
	if (sc->headphones) {
		cmd(sc, N_SPK_DAC, V_STREAM, 0);
		cmd(sc, N_AFG, V_GPIO_DATA, 0x00);
		if (sid != 0) {
			applehdac_stream_format(up, 1, sid, FMT_HP);
			cs_converter(sc, N_HP_DAC, sid, FMT_HP);
		}
	} else {
		cmd(sc, N_HP_DAC, V_STREAM, 0);
		cmd(sc, N_AFG, V_GPIO_DATA, 0x01);
		if (sid != 0) {
			uint32_t d;

			cmd(sc, N_SPK_DAC, V_POWER, 0);
			d = cmd(sc, N_SPK_DAC, V_GET_DIGI, 0);
			if ((d & 1) == 0)
				cmd(sc, N_SPK_DAC, V_DIGI1, (d & 0xff) | 1);
			applehdac_stream_format(up, 1, sid, FMT(OUTCH));
			cs_converter(sc, N_SPK_DAC, sid, FMT(OUTCH));
			/* silent without: the format alone isn't enough */
			cmd(sc, N_SPK_DAC, V_CHANNELS, OUTCH - 1);
			cmd(sc, N_SPK_PIN, V_PINCTL, 0x40);
			cmd(sc, N_VENDOR, V_TDM, 1);
		}
	}
}

static int
cs_start(struct cs_chan *ch)
{
	struct cs_softc *sc = ch->sc;
	device_t dev = sc->dev, up = device_get_parent(dev);
	int fmt = FMT(ch->dir ? OUTCH : 2);

	mtx_assert(sc->lock, MA_OWNED);
	ch->sid = HDAC_STREAM_ALLOC(up, dev, ch->dir, fmt, 0, NULL);
	if (ch->sid <= 0) {
		ch->sid = 0;
		return (EBUSY);
	}
	HDAC_STREAM_RESET(up, dev, ch->dir, ch->sid);
	if (ch->dir) {
		cs_route(sc);
		HDAC_STREAM_START(up, dev, 1, ch->sid, sc->paddr,
		    ch->blksz * RATIO, ch->blkcnt);
	} else {
		cmd(sc, N_ADC, V_CONNSEL, ADC_MIC);
		cs_converter(sc, N_ADC, ch->sid, fmt);
		HDAC_STREAM_START(up, dev, 0, ch->sid, ch->b->buf_addr,
		    ch->blksz, ch->blkcnt);
	}
	return (0);
}

static void
cs_stop(struct cs_chan *ch)
{
	struct cs_softc *sc = ch->sc;
	device_t dev = sc->dev, up = device_get_parent(dev);

	mtx_assert(sc->lock, MA_OWNED);
	if (ch->sid == 0)
		return;
	HDAC_STREAM_STOP(up, dev, ch->dir, ch->sid);
	if (ch->dir) {
		cmd(sc, N_SPK_DAC, V_STREAM, 0);
		cmd(sc, N_HP_DAC, V_STREAM, 0);
	} else
		cmd(sc, N_ADC, V_STREAM, 0);
	HDAC_STREAM_FREE(up, dev, ch->dir, ch->sid);
	ch->sid = 0;
}

/* sound(4) has written up to its free pointer: bring that to the DMA buffer. */
static void
cs_convert(struct cs_chan *ch)
{
	struct cs_softc *sc = ch->sc;
	uint32_t size = ch->b->bufsize, end = sndbuf_getfreeptr(ch->b), n;

	if (ch->pos >= size)
		ch->pos = 0;
	KASSERT(ch->pos % 4 == 0 && end % 4 == 0, ("%s: %u %u", __func__,
	    ch->pos, end));
	while (ch->pos != end) {
		n = (end > ch->pos ? end : size) - ch->pos;
		eq_convert(&sc->eq, sc->eq_on && !sc->headphones,
		    sc->soft + ch->pos / 2, sc->dma + ch->pos / 2 * RATIO,
		    n / 4, OUTCH);
		ch->pos = (ch->pos + n) % size;
	}
	bus_dmamap_sync(sc->tag, sc->map, BUS_DMASYNC_PREWRITE);
}

static void *
cschan_init(kobj_t obj, void *data, struct snd_dbuf *b, struct pcm_channel *c,
    int dir)
{
	struct cs_chan *ch = data;
	struct cs_softc *sc = ch->sc;
	int error;

	ch->b = b;
	ch->c = c;
	ch->dir = dir == PCMDIR_PLAY;
	if (ch->dir)
		error = sndbuf_setup(b, sc->soft, PLAYSZ);
	else
		error = sndbuf_alloc(b, bus_get_dma_tag(sc->dev),
		    hda_get_dma_nocache(sc->dev) ? BUS_DMA_NOCACHE :
		    BUS_DMA_COHERENT, RECSZ);
	ch->blksz = b->blksz;
	ch->blkcnt = b->blkcnt;
	return (error != 0 ? NULL : ch);
}

static int
cschan_setformat(kobj_t obj, void *data, uint32_t format)
{
	return (format == cs_fmts[0] ? 0 : EINVAL);
}

static uint32_t
cschan_setspeed(kobj_t obj, void *data, uint32_t speed)
{
	return (RATE);
}

static int
cschan_setfragments(kobj_t obj, void *data, uint32_t blksz, uint32_t blkcnt)
{
	struct cs_chan *ch = data;
	uint32_t top = ch->b->maxsize;

	blksz = rounddown(blksz, 128);
	blksz = min(max(blksz, 128), top / 2);
	blkcnt = min(max(blkcnt, 2), 256);
	while (blksz * blkcnt > top)
		blkcnt >>= 1;
	if (blkcnt < 2)
		return (EINVAL);
	if ((ch->b->blksz != blksz || ch->b->blkcnt != blkcnt) &&
	    sndbuf_resize(ch->b, blkcnt, blksz) != 0)
		return (EINVAL);
	ch->blksz = ch->b->blksz;
	ch->blkcnt = ch->b->blkcnt;
	return (0);
}

static uint32_t
cschan_setblocksize(kobj_t obj, void *data, uint32_t blksz)
{
	struct cs_chan *ch = data;

	cschan_setfragments(obj, data, blksz, 4);
	return (ch->blksz);
}

static int
cschan_trigger(kobj_t obj, void *data, int go)
{
	struct cs_chan *ch = data;
	struct cs_softc *sc = ch->sc;
	int error = 0;

	switch (go) {
	case PCMTRIG_EMLDMAWR:
		if (ch->dir)
			cs_convert(ch);
		break;
	case PCMTRIG_START:
		if (ch->dir) {
			memset(&sc->eq, 0, sizeof(sc->eq));
			memset(sc->dma, 0, PLAYSZ * RATIO);
			/*
			 * The buffer starts out full of silence. sound(4)
			 * works out how much by the ratio of the rates (48 to
			 * 44.1 kHz) and can end inside a sample; everything
			 * after that would be noise.
			 */
			ch->b->rl = rounddown(ch->b->rl, ch->b->align);
			ch->pos = sndbuf_getfreeptr(ch->b);
		}
		mtx_lock(sc->lock);
		error = cs_start(ch);
		mtx_unlock(sc->lock);
		break;
	case PCMTRIG_STOP:
	case PCMTRIG_ABORT:
		mtx_lock(sc->lock);
		cs_stop(ch);
		mtx_unlock(sc->lock);
		break;
	}
	return (error);
}

static uint32_t
cschan_getptr(kobj_t obj, void *data)
{
	struct cs_chan *ch = data;
	struct cs_softc *sc = ch->sc;
	uint32_t p = 0;

	mtx_lock(sc->lock);
	if (ch->sid != 0)
		p = HDAC_STREAM_GETPTR(device_get_parent(sc->dev), sc->dev,
		    ch->dir, ch->sid);
	mtx_unlock(sc->lock);
	if (ch->dir)
		p /= RATIO;
	return (rounddown(p % (ch->blksz * ch->blkcnt), 128));
}

static struct pcmchan_caps *
cschan_getcaps(kobj_t obj, void *data)
{
	return (&cs_caps);
}

static kobj_method_t cschan_methods[] = {
	KOBJMETHOD(channel_init,	cschan_init),
	KOBJMETHOD(channel_setformat,	cschan_setformat),
	KOBJMETHOD(channel_setspeed,	cschan_setspeed),
	KOBJMETHOD(channel_setblocksize, cschan_setblocksize),
	KOBJMETHOD(channel_setfragments, cschan_setfragments),
	KOBJMETHOD(channel_trigger,	cschan_trigger),
	KOBJMETHOD(channel_getptr,	cschan_getptr),
	KOBJMETHOD(channel_getcaps,	cschan_getcaps),
	KOBJMETHOD_END
};
CHANNEL_DECLARE(cschan);

static int
csmix_init(struct snd_mixer *m)
{
	/* playing: sound(4)'s own volume; recording: the converter's gain */
	mix_setparentchild(m, SOUND_MIXER_VOLUME, SOUND_MASK_PCM);
	mix_setrealdev(m, SOUND_MIXER_VOLUME, SOUND_MIXER_NONE);
	mix_setdevs(m, SOUND_MASK_VOLUME | SOUND_MASK_PCM | SOUND_MASK_MIC);
	mix_setrecdevs(m, SOUND_MASK_MIC);
	return (0);
}

static int
csmix_set(struct snd_mixer *m, unsigned dev, unsigned left, unsigned right)
{
	struct cs_softc *sc = mix_getdevinfo(m);
	int i;

	if (dev == SOUND_MIXER_MIC) {
		mtx_lock(sc->lock);
		for (i = 0; i < 2; i++) {
			unsigned v = i ? right : left;

			cmd(sc, N_ADC, V_AMP, (i ? 0x5000 : 0x6000) |
			    ADC_MIC << 8 | (v == 0 ? 0x80 : v * 0x3f / 100));
		}
		mtx_unlock(sc->lock);
	}
	return (left | right << 8);
}

static uint32_t
csmix_setrecsrc(struct snd_mixer *m, uint32_t src)
{
	return (SOUND_MASK_MIC);
}

static kobj_method_t csmix_methods[] = {
	KOBJMETHOD(mixer_init,		csmix_init),
	KOBJMETHOD(mixer_set,		csmix_set),
	KOBJMETHOD(mixer_setrecsrc,	csmix_setrecsrc),
	KOBJMETHOD_END
};
MIXER_DECLARE(csmix);

/* ---- the pcm device ---- */

static int
cspcm_probe(device_t dev)
{
	device_set_desc(dev, "MacBook (Speakers/Headphones)");
	return (BUS_PROBE_SPECIFIC);
}

static int
cspcm_attach(device_t dev)
{
	struct cs_softc *sc = device_get_softc(device_get_parent(dev));
	char status[SND_STATUSLEN];
	int error;

	sc->pcm = dev;
	pcm_setflags(dev, pcm_getflags(dev) | SD_F_MPSAFE | SD_F_SOFTPCMVOL);
	pcm_init(dev, sc);
	if (mixer_init(dev, &csmix_class, sc) != 0)
		device_printf(dev, "no mixer\n");
	sc->play.sc = sc->rec.sc = sc;
	pcm_addchan(dev, PCMDIR_PLAY, &cschan_class, &sc->play);
	pcm_addchan(dev, PCMDIR_REC, &cschan_class, &sc->rec);
	snprintf(status, sizeof(status), "on %s",
	    device_get_nameunit(device_get_parent(dev)));
	error = pcm_register(dev, status);
	if (error == 0)
		snd_unit = device_get_unit(dev);  /* rather than HDMI */
	return (error);
}

static int
cspcm_detach(device_t dev)
{
	return (pcm_unregister(dev));
}

static device_method_t cspcm_methods[] = {
	DEVMETHOD(device_probe,		cspcm_probe),
	DEVMETHOD(device_attach,	cspcm_attach),
	DEVMETHOD(device_detach,	cspcm_detach),
	DEVMETHOD_END
};

static driver_t cspcm_driver = { "pcm", cspcm_methods, PCM_SOFTC_SIZE };

/* ---- the codec's audio function ---- */

static void
cs_stream_intr(device_t dev, int dir, int stream)
{
	struct cs_softc *sc = device_get_softc(dev);
	struct cs_chan *ch = dir ? &sc->play : &sc->rec;

	if (ch->sid != stream)
		return;
	mtx_unlock(sc->lock);
	chn_intr(ch->c);
	mtx_lock(sc->lock);
}

/* No unsolicited responses with immediate commands: look twice a second. */
static void
cs_jack(void *arg, int pending)
{
	struct cs_softc *sc = arg;
	int in;

	mtx_lock(sc->lock);
	in = cmd(sc, N_HP_PIN, V_GET_SENSE, 0);
	in = in != HDA_INVALID && (in & 0x80000000) != 0;
#ifdef APPLEHDA_TEST
	in = sc->plugged_hw;
#endif
	if (in != sc->headphones) {
		sc->headphones = in;
		cs_route(sc);
		device_printf(sc->dev, "headphones %s\n",
		    in ? "plugged in" : "pulled out");
	}
	mtx_unlock(sc->lock);
	if (!sc->going)
		taskqueue_enqueue_timeout(taskqueue_thread, &sc->jack, hz / 2);
}

/* dev.mbsnd.0.clock=1: the codec's state to the message buffer */
static int
cs_sysctl_state(SYSCTL_HANDLER_ARGS)
{
	struct cs_softc *sc = arg1;
	int v = 0, error;

	mtx_lock(sc->lock);
	v = coef_get(sc, 0x1f);
	mtx_unlock(sc->lock);
	error = sysctl_handle_int(oidp, &v, 0, req);
	if (error != 0 || req->newptr == NULL)
		return (error);
	mtx_lock(sc->lock);
	cs_say(sc, sc->play.sid ? "playing" : "idle");
	mtx_unlock(sc->lock);
	return (0);
}

static void
cs_map(void *arg, bus_dma_segment_t *seg, int n, int error)
{
	if (error == 0)
		*(bus_addr_t *)arg = seg->ds_addr;
}

static int
cs_probe(device_t dev)
{
	device_t codec = device_get_parent(dev);

	/* only under applehdac.c: elsewhere (other Macs) it's hdaa's */
	if (hda_get_node_type(dev) != HDA_PARAM_FCT_GRP_TYPE_NODE_TYPE_AUDIO ||
	    ((uint32_t)hda_get_vendor_id(codec) << 16 |
	    hda_get_device_id(codec)) != CODEC_ID ||
	    strstr(device_get_desc(device_get_parent(codec)),
	    "no link reset") == NULL)
		return (ENXIO);
	device_set_desc(dev, "MacBook8,1 sound");
	return (BUS_PROBE_SPECIFIC);
}

static int
cs_attach(device_t dev)
{
	struct cs_softc *sc = device_get_softc(dev);
	struct sysctl_oid_list *top;
	struct sysctl_ctx_list *ctx;

	sc->dev = dev;
	sc->lock = HDAC_GET_MTX(device_get_parent(dev), dev);
	sc->eq_on = 1;
	sc->soft = malloc(PLAYSZ, M_DEVBUF, M_WAITOK | M_ZERO);
	if (bus_dma_tag_create(bus_get_dma_tag(dev), 128, 0, BUS_SPACE_MAXADDR,
	    BUS_SPACE_MAXADDR, NULL, NULL, PLAYSZ * RATIO, 1, PLAYSZ * RATIO, 0,
	    NULL, NULL, &sc->tag) != 0 ||
	    bus_dmamem_alloc(sc->tag, (void **)&sc->dma, BUS_DMA_WAITOK |
	    BUS_DMA_ZERO | (hda_get_dma_nocache(dev) ? BUS_DMA_NOCACHE :
	    BUS_DMA_COHERENT), &sc->map) != 0 ||
	    bus_dmamap_load(sc->tag, sc->map, sc->dma, PLAYSZ * RATIO, cs_map,
	    &sc->paddr, BUS_DMA_NOWAIT) != 0 || sc->paddr == 0) {
		device_printf(dev, "no DMA buffer\n");
		return (ENOMEM);
	}

	mtx_lock(sc->lock);
	cs_codec_init(sc);
	mtx_unlock(sc->lock);

	ctx = device_get_sysctl_ctx(dev);
	top = SYSCTL_CHILDREN(device_get_sysctl_tree(dev));
	SYSCTL_ADD_INT(ctx, top, OID_AUTO, "eq", CTLFLAG_RW, &sc->eq_on, 0,
	    "Equalizer for the speakers");
	SYSCTL_ADD_INT(ctx, top, OID_AUTO, "headphones", CTLFLAG_RD,
	    &sc->headphones, 0, "Headphones plugged in");
#ifdef APPLEHDA_TEST
	SYSCTL_ADD_INT(ctx, top, OID_AUTO, "test_plug", CTLFLAG_RW,
	    &sc->plugged_hw, 0, "Pretend");
#endif
	SYSCTL_ADD_PROC(ctx, top, OID_AUTO, "clock", CTLTYPE_INT | CTLFLAG_RW |
	    CTLFLAG_MPSAFE, sc, 0, cs_sysctl_state, "IX",
	    "Codec clock: 0 good, 0x400 no sound until power off");

	device_add_child(dev, "pcm", DEVICE_UNIT_ANY);
	bus_attach_children(dev);
	TIMEOUT_TASK_INIT(taskqueue_thread, &sc->jack, 0, cs_jack, sc);
	taskqueue_enqueue_timeout(taskqueue_thread, &sc->jack, hz);
	return (0);
}

/* Loaded for good: the codec can't be handed back to hdaa(4). */
static int
cs_detach(device_t dev)
{
	return (EBUSY);
}

static int
cs_shutdown(device_t dev)
{
	struct cs_softc *sc = device_get_softc(dev);

	sc->going = true;
	taskqueue_cancel_timeout(taskqueue_thread, &sc->jack, NULL);
	return (0);
}

static device_method_t cs_methods[] = {
	DEVMETHOD(device_probe,		cs_probe),
	DEVMETHOD(device_attach,	cs_attach),
	DEVMETHOD(device_detach,	cs_detach),
	DEVMETHOD(device_shutdown,	cs_shutdown),
	DEVMETHOD(hdac_stream_intr,	cs_stream_intr),
	DEVMETHOD_END
};

static driver_t cs_driver = { "mbsnd", cs_methods, sizeof(struct cs_softc) };

DRIVER_MODULE(mbsnd, hdacc, cs_driver, NULL, NULL);
DRIVER_MODULE(mbsnd_pcm, mbsnd, cspcm_driver, NULL, NULL);
MODULE_DEPEND(mbsnd, sound, SOUND_MINVER, SOUND_PREFVER, SOUND_MAXVER);
MODULE_VERSION(mbsnd, 1);
