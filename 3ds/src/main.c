// Funkin PSX for 3DS: a small libretro front end that boots one bundled disc.
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include "libretro.h"

#define DIR "sdmc:/3ds/FunkinPSX"
#define DISC "romfs:/FunkinPSX.cue"
u32 __stacksize__ = 1024 * 1024;
u32 __ctru_heap_size = 36 * 1024 * 1024;
u32 __ctru_linear_heap_size = 24 * 1024 * 1024;
extern u32 __ctr_svchax;
Result svchax_init(void);

static FILE *logf_;
static int log_lines;
static void say(const char *f, va_list a) {
	if (!logf_ || log_lines > 400) return;
	log_lines++;
	vfprintf(logf_, f, a);
	fflush(logf_);
}
static void note(const char *f, ...) { va_list a; va_start(a, f); say(f, a); va_end(a); }
static void core_log(enum retro_log_level l, const char *f, ...) { (void)l; va_list a; va_start(a, f); say(f, a); va_end(a); }

// ---- sound: a queue of short buffers. A full queue is also what paces the game.
#define NBUF 24
#define CAP 1024
#define TARGET 2300 // about 52 ms
static ndspWaveBuf wb[NBUF];
static s16 *wbmem;
static int wbn;
static bool snd;
static volatile bool frame_tick;

static int queued(void) {
	int n = 0;
	for (int i = 0; i < NBUF; i++)
		if (wb[i].status == NDSP_WBUF_QUEUED || wb[i].status == NDSP_WBUF_PLAYING) n += wb[i].nsamples;
	return n;
}
static void snd_init(void) {
	Result r = ndspInit();
	note("ndspInit %08lx\n", r);
	if (R_FAILED(r)) return;
	wbmem = linearAlloc(NBUF * CAP * 4);
	if (!wbmem) return;
	ndspSetOutputMode(NDSP_OUTPUT_STEREO);
	ndspChnReset(0);
	ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
	ndspChnSetRate(0, 44100);
	ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
	float mix[12] = {1, 1};
	ndspChnSetMix(0, mix);
	for (int i = 0; i < NBUF; i++) wb[i].data_pcm16 = wbmem + i * CAP * 2;
	snd = true;
}
static size_t cb_audio(const int16_t *d, size_t n) {
	size_t left = n;
	while (snd && left) {
		ndspWaveBuf *b = &wb[wbn];
		if (b->status == NDSP_WBUF_QUEUED || b->status == NDSP_WBUF_PLAYING) break; // full: drop
		size_t k = left > CAP ? CAP : left;
		memcpy(b->data_pcm16, d, k * 4);
		DSP_FlushDataCache(b->data_pcm16, k * 4);
		b->nsamples = k;
		ndspChnWaveBufAdd(0, b);
		wbn = (wbn + 1) % NBUF;
		d += k * 2;
		left -= k;
	}
	return n;
}
static void cb_sample(int16_t l, int16_t r) { int16_t s[2] = {l, r}; cb_audio(s, 1); }

// ---- picture: the PS1's 320x240, pixel for pixel, in the middle of the top screen
static u32 frames, shown;
static int clear_left = 2;
static void cb_video(const void *d, unsigned w, unsigned h, size_t pitch) {
	static unsigned lw, lh;
	if (!d || !w || !h) return;
	if (w != lw || h != lh) { note("picture %ux%u\n", w, h); lw = w; lh = h; clear_left = 2; }
	int sx = w > 400 ? 2 : 1, sy = h > 256 ? 2 : 1;
	int ow = w / sx, oh = h / sy, cy = 0;
	if (oh > 240) { cy = (oh - 240) / 2; oh = 240; }
	u16 *fb = (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
	if (clear_left) { memset(fb, 0, 400 * 240 * 2); clear_left--; }
	int x0 = (400 - ow) / 2, y0 = (240 - oh) / 2;
	int step = pitch / 2 * sy;
	// small tiles keep both the source rows and the rotated columns in the cache
	for (int ty = 0; ty < oh; ty += 16)
		for (int x = 0; x < ow; x++) {
			const u16 *s = (const u16 *)d + (ty + cy) * step + x * sx;
			u16 *o = fb + (x0 + x) * 240 + (239 - y0 - ty);
			int n = oh - ty < 16 ? oh - ty : 16;
			while (n--) { *o-- = *s; s += step; }
		}
	gfxFlushBuffers();
	gfxScreenSwapBuffers(GFX_TOP, false);
	shown++;
}

// ---- buttons: by position, as on a PlayStation pad
static u32 pad;
static void cb_poll(void) {
	hidScanInput();
	u32 k = hidKeysHeld();
	static const struct { u32 k; int id; } m[] = {
		{KEY_B, RETRO_DEVICE_ID_JOYPAD_B}, {KEY_A, RETRO_DEVICE_ID_JOYPAD_A},
		{KEY_Y, RETRO_DEVICE_ID_JOYPAD_Y}, {KEY_X, RETRO_DEVICE_ID_JOYPAD_X},
		{KEY_UP, RETRO_DEVICE_ID_JOYPAD_UP}, {KEY_DOWN, RETRO_DEVICE_ID_JOYPAD_DOWN}, // KEY_UP etc. include the circle pad
		{KEY_LEFT, RETRO_DEVICE_ID_JOYPAD_LEFT}, {KEY_RIGHT, RETRO_DEVICE_ID_JOYPAD_RIGHT},
		{KEY_CSTICK_UP, RETRO_DEVICE_ID_JOYPAD_X}, {KEY_CSTICK_DOWN, RETRO_DEVICE_ID_JOYPAD_B},
		{KEY_CSTICK_LEFT, RETRO_DEVICE_ID_JOYPAD_Y}, {KEY_CSTICK_RIGHT, RETRO_DEVICE_ID_JOYPAD_A},
		{KEY_L, RETRO_DEVICE_ID_JOYPAD_L}, {KEY_R, RETRO_DEVICE_ID_JOYPAD_R},
		{KEY_ZL, RETRO_DEVICE_ID_JOYPAD_L2}, {KEY_ZR, RETRO_DEVICE_ID_JOYPAD_R2},
		{KEY_START, RETRO_DEVICE_ID_JOYPAD_START}, {KEY_SELECT, RETRO_DEVICE_ID_JOYPAD_SELECT}};
	pad = 0;
	for (unsigned i = 0; i < sizeof m / sizeof *m; i++) if (k & m[i].k) pad |= 1u << m[i].id;
}
static int16_t cb_input(unsigned port, unsigned dev, unsigned idx, unsigned id) {
	(void)idx;
	if (port || (dev & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD) return 0;
	return id == RETRO_DEVICE_ID_JOYPAD_MASK ? (int16_t)pad : (pad >> id) & 1;
}

static retro_audio_buffer_status_callback_t buf_status;
static bool quit;
static bool cb_env(unsigned c, void *d) {
	switch (c) {
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return *(enum retro_pixel_format *)d == RETRO_PIXEL_FORMAT_RGB565;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)d)->log = core_log; return true;
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)d = DIR; return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)d = true; return true;
	case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)d = false; return true;
	case RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK:
		buf_status = d ? ((struct retro_audio_buffer_status_callback *)d)->callback : NULL; return true;
	case RETRO_ENVIRONMENT_SHUTDOWN: quit = true; return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE: {
		static const char *const o[][2] = {
			{"pcsx_rearmed_bios", "HLE"}, {"pcsx_rearmed_show_bios_bootlogo", "disabled"},
			{"pcsx_rearmed_region", "auto"}, {"pcsx_rearmed_frameskip_type", "auto"},
			{"pcsx_rearmed_dithering", "disabled"}, {"pcsx_rearmed_spu_thread", "enabled"},
			{"pcsx_rearmed_spu_reverb", "disabled"}, {"pcsx_rearmed_spu_interpolation", "simple"},
			{"pcsx_rearmed_gpu_thread_rendering", "auto"}, {"pcsx_rearmed_drc_thread", "auto"}};
		struct retro_variable *v = d;
		v->value = NULL;
		for (unsigned i = 0; i < sizeof o / sizeof *o; i++) if (!strcmp(v->key, o[i][0])) v->value = o[i][1];
		return v->value != NULL; }
	}
	return false;
}

static void bottom(const char *file) {
	gfxSetDoubleBuffering(GFX_BOTTOM, false);
	u16 *fb = (u16 *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
	FILE *f = fopen(file, "rb");
	if (f) { fread(fb, 2, 320 * 240, f); fclose(f); }
	gfxFlushBuffers();
	gfxScreenSwapBuffers(GFX_BOTTOM, false);
}
static void stop(const char *why) {
	note("stopped: %s\n", why);
	bottom("romfs:/error.bin");
	while (aptMainLoop()) { gspWaitForVBlank(); hidScanInput(); if (hidKeysDown() & KEY_START) break; }
}

int main(void) {
	gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
	mkdir("sdmc:/3ds", 0777); mkdir(DIR, 0777);
	remove(DIR "/log.txt");
	logf_ = fopen(DIR "/log.txt", "w");
	note("Funkin PSX 3DS 0.2, kernel %08lx\n", osGetKernelVersion());
	cfguInit(); // the core asks it which 3DS this is, to pick its threads
	bool rom = R_SUCCEEDED(romfsInit());
	bottom("romfs:/bottom.bin");
	// safe.txt on the SD card: leave the system's protections alone (slow interpreter)
	struct stat st;
	bool safe = !stat(DIR "/safe.txt", &st);
	if (!safe) { osSetSpeedupEnable(false); note("svchax %ld\n", svchax_init()); }
	osSetSpeedupEnable(true);
	note("fast cpu access: %lu\n", __ctr_svchax);
	snd_init();
	if (!snd) bottom("romfs:/nosound.bin");
	retro_set_environment(cb_env);
	retro_set_video_refresh(cb_video);
	retro_set_audio_sample(cb_sample);
	retro_set_audio_sample_batch(cb_audio);
	retro_set_input_poll(cb_poll);
	retro_set_input_state(cb_input);
	retro_init();
	struct retro_game_info g = {DISC, NULL, 0, NULL};
	if (!rom || !retro_load_game(&g)) stop("the disc did not load");
	else {
		note("disc loaded\n");
		retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
		u64 t0 = osGetTime();
		while (!quit && aptMainLoop()) {
			int q = snd ? queued() : 0;
			if (buf_status) buf_status(snd, q * 100 / TARGET > 100 ? 100 : q * 100 / TARGET, q < 500);
			retro_run();
			if (snd) { for (int i = 0; i < 100 && queued() > TARGET; i++) svcSleepThread(1000000); }
			else gspWaitForVBlank();
			if (++frames % 600 == 0) {
				u64 t = osGetTime();
				note("%lu frames, last 600 in %llu ms, %lu drawn\n", frames, t - t0, shown);
				t0 = t; shown = 0;
			}
		}
		retro_unload_game();
	}
	retro_deinit();
	if (snd) { ndspChnWaveBufClear(0); ndspExit(); }
	if (logf_) fclose(logf_);
	romfsExit();
	cfguExit();
	gfxExit();
	return 0;
}
