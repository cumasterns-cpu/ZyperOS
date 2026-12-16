/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * RGB lights (MENU > LED Lights' Color, Effect, Brightness and zones,
 * DESIGN.md 11.27): every handheld whose profile says its lights are RGB
 * (rgb_lights) has them as plastron's gauge draws a frame, on the board its
 * image is built for: a frame of LEDs in four lights, and Brightness's three
 * levels (FRAME_LEVELS). Where its profile names zones (light_zones), the
 * board's gauge file names the same zones in the same order (FRAME_ZONES),
 * each LED in one, and each zone's row has a name; no more zones than the
 * setting has room for (SIDE_ZONES_MAX). A handheld whose lights are not RGB
 * names no zones. So a new handheld (the TrimUI Smart Pro S) gets the rows by
 * its profile's fields and its board's gauge file, and this fails it when
 * the two disagree.
 *
 * Each board's gauge file is read as the gauge reads it, at most
 * LIGHTS_BOARD_MAX - 1 bytes (gauge.c, read_board), and must fit whole:
 * the Smart Pro's grew past the gauge's read while this read more than the
 * gauge did, and its FRAME_ZONES, the last line, reached the handheld cut.
 *
 * The board files are read from the tree; nothing runs on a device.
 */
#include "../src/device/profile.h"
#include "../src/device/handhelds.h"
#include "../src/sidelights.h"
#include "../src/i18n.h"
#include "../plastron/buildroot/package/gauge/src/lights.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, checks;

#define CHECK(cond, ...) do { \
	checks++; \
	if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

/* Each handheld's image, the one plastron builds the board of: its own, or
 * the image that carries it (src/device/handhelds.h, ZY_CARRIED_BY_*) */
static struct { const char *id, *image; } g_img[32];
static int g_imgs;
static const char *g_image;

static void add(const char *id, const char *image)
{
	if (g_imgs < (int)(sizeof g_img / sizeof g_img[0])) {
		g_img[g_imgs].id = id;
		g_img[g_imgs++].image = image;
	}
}
static void carried(const char *id) { add(id, g_image); }
#define CAR(id) carried(#id);
#define IMG(img) g_image = #img; add(#img, #img); ZY_CARRIED_BY_##img(CAR)

static const char *image_of(const char *id)
{
	for (int i = 0; i < g_imgs; i++)
		if (!strcmp(g_img[i].id, id)) return g_img[i].image;
	return NULL;
}

/* `path` into out as the gauge reads its board's file: cap - 1 bytes at
 * most. The file's whole length, -1 for none. */
static long read_file(const char *path, char *out, size_t cap)
{
	FILE *f = fopen(path, "r");
	size_t n = f ? fread(out, 1, cap - 1, f) : 0;
	long len = -1;

	out[n] = '\0';
	if (f) {
		if (!fseek(f, 0, SEEK_END)) len = ftell(f);
		fclose(f);
	}
	return len;
}

/* Every image's board file, where it has one, whole within the gauge's
 * read: 1 when it has one */
static int board_fits(const char *image)
{
	char path[256], text[LIGHTS_BOARD_MAX];
	long len;

	snprintf(path, sizeof path, "plastron/buildroot/board/%s/rootfs-overlay/etc/default/gauge", image);
	len = read_file(path, text, sizeof text);
	if (len < 0) return 0;
	CHECK(len < LIGHTS_BOARD_MAX - 1, "%s: %ld bytes, and the gauge reads %d: its last lines would be lost", path,
	      len, LIGHTS_BOARD_MAX - 1);
	return 1;
}

static void handheld(const device_profile *p)
{
	const dev_light_zone *z = p->light_zones;
	char path[256], text[LIGHTS_BOARD_MAX], v[256];
	struct lights_map m;
	const char *image = image_of(p->id);
	int n = 0;

	while (z && z[n].word) n++;
	if (!p->rgb_lights) {
		CHECK(!z, "%s: zones named, and its lights are not RGB", p->id);
		return;
	}
	CHECK(p->side_lights != 0, "%s: RGB lights, and no LED Lights parts", p->id);
	CHECK(image != NULL, "%s: no image carries it", p->id);
	if (!image) return;
	snprintf(path, sizeof path, "plastron/buildroot/board/%s/rootfs-overlay/etc/default/gauge", image);
	read_file(path, text, sizeof text);
	CHECK(text[0], "%s: no gauge file at %s", p->id, path);
	CHECK(lights_default(text, "FRAME", v, sizeof v), "%s: %s writes no frame (FRAME): its lights are not RGB",
	      p->id, path);
	{
		char leds[16], level[16];
		int count, lvl;

		lights_default(text, "FRAME_LEDS", leds, sizeof leds);
		lights_default(text, "FRAME_LEVEL", level, sizeof level);
		count = atoi(leds);
		lvl = atoi(level);
		lights_default(text, "FRAME_LIGHTS", v, sizeof v);
		CHECK(lights_map_parse(&m, v, count, lvl), "%s: %s's FRAME_LIGHTS \"%s\" over %d LEDs", p->id, path, v,
		      count);
	}
	CHECK(lights_default(text, "FRAME_LEVELS", v, sizeof v) && lights_map_levels(&m, v) &&
	      m.levels[GLOW_MEDIUM] == m.level,
	      "%s: %s's FRAME_LEVELS \"%s\": three, Medium the level the lights always had", p->id, path, v);
	CHECK(n <= SIDE_ZONES_MAX, "%s: %d zones, more than the setting keeps (%d)", p->id, n, SIDE_ZONES_MAX);
	if (!n) {
		CHECK(!lights_default(text, "FRAME_ZONES", v, sizeof v),
		      "%s: %s names zones (\"%s\") its profile does not", p->id, path, v);
		return;
	}
	CHECK(lights_default(text, "FRAME_ZONES", v, sizeof v) && lights_map_zones(&m, v) && m.zones == n,
	      "%s: %s's FRAME_ZONES \"%s\" are its profile's %d zones", p->id, path, v, n);
	for (int k = 0; k < n && k < m.zones; k++) {
		CHECK(!strcmp(z[k].word, m.zone_word[k]), "%s: zone %d is \"%s\" in its profile and \"%s\" on its board",
		      p->id, k, z[k].word, m.zone_word[k]);
		CHECK(z[k].name > 0 && T((str_id)z[k].name)[0], "%s: zone \"%s\"'s row has a name", p->id, z[k].word);
	}
	for (int i = 0, in = 0; i <= m.count; i++) {
		if (i == m.count) {
			CHECK(in == m.count, "%s: %d of its %d LEDs in a zone", p->id, in, m.count);
			break;
		}
		in += m.zone[i] != FRAME_NONE;
	}
}

#define ONE(id) handheld(&device_profile_##id); seen++;

int main(void)
{
	int seen = 0, rgb = 0, boards = 0;

	ZY_IMAGES(IMG)
	for (int i = 0; i < g_imgs; i++)
		if (!strcmp(g_img[i].id, g_img[i].image)) boards += board_fits(g_img[i].image);
	CHECK(boards >= 4, "board gauge files read: %d (the Brick's, the Smart Pro's, the Smart Pro S's, the R36S's)",
	      boards);
	ZY_HANDHELDS(ONE)
#define RGB(id) rgb += device_profile_##id.rgb_lights;
	ZY_HANDHELDS(RGB)
	CHECK(seen > 0 && rgb > 0, "handhelds: %d, %d with RGB lights", seen, rgb);
	CHECK(!device_profile_desktop.rgb_lights && !device_profile_desktop.light_zones, "the host's own: no RGB lights");
	printf("rgblights-check: %d handhelds, %d with RGB lights, %d checks, %d failed\n", seen, rgb, checks, fails);
	return fails != 0;
}
