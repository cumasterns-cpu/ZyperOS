/* A Smart Pro S test build's two checks the start log runs once (zylog):
 *   zytest tone   a 0.4 s 880 Hz tone at -20 dBFS on the sound card's first
 *                 device (hw:0,0), through ALSA
 *   zytest buzz   one 0.3 s buzz of the rumble motor: an FF_RUMBLE effect on
 *                 the input device named "pwm-vibrator"
 * Each prints one line, "ok ..." or "failed: ...", and exits 0 or 1. Built
 * by the test card's build, never part of a release. */
#include <alsa/asoundlib.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int tone(void)
{
	enum { RATE = 48000, FRAMES = RATE * 2 / 5 };
	static short pcm[FRAMES * 2];
	snd_pcm_t *h;
	snd_pcm_sframes_t n;
	int i, err;

	for (i = 0; i < FRAMES; i++) {
		/* 10 ms in and out, so it starts and ends without a click */
		double env = i < 480 ? i / 480.0 : i > FRAMES - 480 ? (FRAMES - i) / 480.0 : 1.0;
		short v = (short)(3277 * env * sin(2 * M_PI * 880 * i / RATE));

		pcm[2 * i] = pcm[2 * i + 1] = v;
	}
	err = snd_pcm_open(&h, "hw:0,0", SND_PCM_STREAM_PLAYBACK, 0);
	if (err < 0) {
		printf("failed: open hw:0,0: %s\n", snd_strerror(err));
		return 1;
	}
	err = snd_pcm_set_params(h, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, RATE, 1, 100000);
	if (err < 0) {
		printf("failed: 48 kHz stereo S16: %s\n", snd_strerror(err));
		snd_pcm_close(h);
		return 1;
	}
	n = snd_pcm_writei(h, pcm, FRAMES);
	if (n < 0)
		n = snd_pcm_recover(h, (int)n, 0);
	snd_pcm_drain(h);
	snd_pcm_close(h);
	if (n < 0) {
		printf("failed: write: %s\n", snd_strerror((int)n));
		return 1;
	}
	printf("ok: %ld of %d frames played\n", (long)n, FRAMES);
	return 0;
}

static int buzz(void)
{
	char path[300], name[64];
	struct ff_effect e;
	struct input_event ev;
	struct dirent *d;
	DIR *dir = opendir("/sys/class/input");
	int fd = -1;

	while (dir && (d = readdir(dir))) {
		FILE *f;

		if (strncmp(d->d_name, "event", 5))
			continue;
		snprintf(path, sizeof path, "/sys/class/input/%s/device/name", d->d_name);
		f = fopen(path, "r");
		if (!f)
			continue;
		if (fgets(name, sizeof name, f) && !strncmp(name, "pwm-vibrator", 12)) {
			snprintf(path, sizeof path, "/dev/input/%s", d->d_name);
			fd = open(path, O_RDWR);
		}
		fclose(f);
		if (fd >= 0)
			break;
	}
	if (dir)
		closedir(dir);
	if (fd < 0) {
		printf("failed: no pwm-vibrator input device to open\n");
		return 1;
	}
	memset(&e, 0, sizeof e);
	e.type = FF_RUMBLE;
	e.id = -1;
	e.u.rumble.strong_magnitude = 0xc000;
	e.replay.length = 300;
	if (ioctl(fd, EVIOCSFF, &e) < 0) {
		printf("failed: upload the effect: %s\n", strerror(errno));
		close(fd);
		return 1;
	}
	memset(&ev, 0, sizeof ev);
	ev.type = EV_FF;
	ev.code = (unsigned short)e.id;
	ev.value = 1;
	if (write(fd, &ev, sizeof ev) != sizeof ev) {
		printf("failed: play: %s\n", strerror(errno));
		ioctl(fd, EVIOCRMFF, e.id);
		close(fd);
		return 1;
	}
	usleep(450000);
	ioctl(fd, EVIOCRMFF, e.id);
	close(fd);
	printf("ok: 0.3 s played on %s\n", path);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 2 && !strcmp(argv[1], "tone"))
		return tone();
	if (argc == 2 && !strcmp(argv[1], "buzz"))
		return buzz();
	fprintf(stderr, "usage: zytest tone|buzz\n");
	return 2;
}
