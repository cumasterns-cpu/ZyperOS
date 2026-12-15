/* SPDX-License-Identifier: GPL-3.0-only */
/* The launcher's canvas on a panel (src/canvasfit.h), as the four programs
 * that draw in its units take it: the launcher from its profile, and its
 * copy onto the panel (src/device/pixel2.c), Diatom (the level bar,
 * On-Screen Stats and the notices over a game) and portkeys (the same over
 * a port) from the panel's mode.
 *
 * - each handheld's profile: the canvas the launcher makes from its shape
 *   and its glass is the one a program over a game makes from its panel
 *   and the same glass, its own shape whole, the least on the grid whose
 *   unit is no larger on the glass than the R36S's (52.5 mm over 768), and
 *   the size and the pixels a unit its row in IS says: 0.625 on the Pixel
 *   2 and the R36S, 1 on the Brick, the Smart Pro's 1280x720 its 1624x912
 *   canvas at 0.789, the R36S Plus's 720x720 its 1056x1056 at 0.682, the
 *   Brick Pro's 1024x768 its 1184x888 at 0.865;
 * - the rule: at least 1024 x 768, the panel's shape on the 8-unit grid,
 *   wider for a wide panel and taller for a narrow one, the 4:3 block's
 *   own canvas on a 4:3 panel up to 52.5 mm high, taller at its shape for a
 *   taller glass; a canvas of the panel's shape fills it at any size, one
 *   that is not (a profile on the wrong panel) goes on it at its own shape,
 *   in the middle;
 * - those programs take their place and scale from it and write no panel's
 *   size or scale of their own (the 640x480 box, 0.625, a width over 1024),
 *   which is what drew the canvas on a 720x720 panel as a 640x480 picture
 *   and every notice over a game at 0.70 of a unit, and none makes its
 *   canvas from the shape alone: the launcher sends Diatom the glass with
 *   each game (RUN panel_h_um=), and portkeys wears the profile the boot
 *   names, as the launcher does.
 *
 *     make check-canvasfit */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/canvas.h"
#include "../src/canvasfit.h"
#include "../src/device/profile.h"

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static bool near(float a, float b) { return fabsf(a - b) < 1e-6f; }

/* Each handheld's canvas and the pixels a unit is on its panel. A 4:3 or
 * 16:9 panel up to 52.5 mm high keeps the canvas its shape made (the Pixel
 * 2's, the Brick's, the R36S's and the panels like it); a taller glass
 * makes a taller one, so its unit is no larger than the R36S's: the Smart
 * Pro's and the Smart Pro S's 61.8 mm (1368 x 768 at 0.9375 until then,
 * every letter 1.18 times the R36S's), the R36S Plus's 71.8 (1024 x 1024 at
 * 0.703) and the Brick Pro's 60.2 (1024 x 768 at 1) */
static const struct { const char *id; int w, h; float unit; } IS[] = {
	{ "pixel2", 1024, 768, 0.625f }, { "brick", 1024, 768, 1.0f },
	{ "smartpro", 1624, 912, 720.0f / 912.0f }, { "r36s", 1024, 768, 0.625f },
	{ "g350", 1024, 768, 0.625f }, { "smartpros", 1624, 912, 720.0f / 912.0f },
	{ "r36splus", 1056, 1056, 720.0f / 1056.0f }, { "r36h", 1024, 768, 0.625f },
	{ "rgb20s", 1024, 768, 0.625f }, { "brickpro", 1184, 888, 768.0f / 888.0f },
	{ "desktop", 1024, 768, 1.0f },
};

static void panel(int pw, int ph, float mm, int cw, int ch, canvasfit_box want, float unit)
{
	const canvasfit_size c = canvasfit_for(pw, ph, mm);
	const canvasfit_size own = { cw, ch };
	const canvasfit_box b = canvasfit_place(own, pw, ph);
	const float k = canvasfit_scale(own, pw, ph);

	printf("  %dx%d, %.1f mm: the %dx%d canvas at %d,%d %dx%d, %.6f px a unit\n", pw, ph, mm, cw, ch, b.x,
	       b.y, b.w, b.h, k);
	if (c.w == cw && c.h == ch)
		CHECK(near(canvasfit_surface_scale(pw, ph, mm), unit),
		      "%dx%d: the surface's own scale is %.6f, not %.6f", pw, ph,
		      canvasfit_surface_scale(pw, ph, mm), unit);
	CHECK(b.x == want.x && b.y == want.y && b.w == want.w && b.h == want.h,
	      "%dx%d: the %dx%d canvas at %d,%d %dx%d, not %d,%d %dx%d", pw, ph, cw, ch, b.x, b.y, b.w, b.h,
	      want.x, want.y, want.w, want.h);
	CHECK(near(k, unit), "%dx%d: %.6f px a unit, not %.6f", pw, ph, k, unit);
}

/* What a file must not hold: a panel's size or scale written in, where it
 * is to come from src/canvasfit.h */
static void none_in(const char *path, const char *const *bad, int n)
{
	FILE *f = fopen(path, "rb");
	char *buf;
	long len;
	int i;

	if (!f) {
		CHECK(0, "%s: cannot be read", path);
		return;
	}
	fseek(f, 0, SEEK_END);
	len = ftell(f);
	rewind(f);
	buf = malloc((size_t)len + 1);
	if (!buf || fread(buf, 1, (size_t)len, f) != (size_t)len) {
		CHECK(0, "%s: cannot be read", path);
		fclose(f);
		free(buf);
		return;
	}
	buf[len] = 0;
	fclose(f);
	for (i = 0; i < n; i++)
		CHECK(!strstr(buf, bad[i]), "%s: \"%s\": a panel's size or scale of its own, not src/canvasfit.h's",
		      path, bad[i]);
	free(buf);
}

/* What a file must hold: the canvas's way from src/canvasfit.h to it */
static void in(const char *path, const char *want, const char *why)
{
	FILE *f = fopen(path, "rb");
	char line[4096];
	bool found = false;

	if (!f) {
		CHECK(0, "%s: cannot be read", path);
		return;
	}
	while (!found && fgets(line, sizeof line, f)) found = strstr(line, want) != NULL;
	fclose(f);
	CHECK(found, "%s: no \"%s\": %s", path, want, why);
}

int main(void)
{
	int i;

	printf("each handheld's canvas, from its profile and from its panel:\n");
	for (i = 0; plat_profile_at(i); i++) {
		const device_profile *p = plat_profile_at(i);
		const int sw = p->screen.turn % 180 ? p->screen.panel_h : p->screen.panel_w;
		const int sh = p->screen.turn % 180 ? p->screen.panel_w : p->screen.panel_h;
		const float mm = p->screen.active_h_mm;
		const canvasfit_size seen = canvasfit_for(sw, sh, mm);
		const canvasfit_size shape = canvasfit_for(sw, sh, 0.0f);
		/* The R36S's unit on the glass, and this one's */
		const double most = CANVAS_H_UM / 1000.0 / CANVAS_H;
		double glass;
		float k;
		size_t j;
		bool row = false;

		canvas_init(p);
		k = canvasfit_scale((canvasfit_size){ canvas_w, canvas_h }, sw, sh);
		glass = mm / canvas_h;

		printf("  %s: %dx%d seen, %.1f mm high, the launcher's %dx%d, the panel's %dx%d, %.6f px and "
		       "%.5f mm a unit\n", p->id, sw, sh, mm, canvas_w, canvas_h, seen.w, seen.h, k, glass);
		CHECK(seen.w == canvas_w && seen.h == canvas_h,
		      "%s: its profile's %d:%d makes a %dx%d canvas, its %dx%d panel a %dx%d one: the programs "
		      "over a game would draw in other units than the launcher",
		      p->id, p->screen.aspect_w, p->screen.aspect_h, canvas_w, canvas_h, sw, sh, seen.w, seen.h);
		CHECK(canvas_w >= CANVAS_W && canvas_h >= CANVAS_H && canvas_col_x() >= 0 && canvas_row_y() >= 0,
		      "%s: a %dx%d canvas: the 4:3 block does not fit in it", p->id, canvas_w, canvas_h);
		CHECK(canvas_w % 8 == 0 && canvas_h % 8 == 0 &&
		      canvasfit_shaped((canvasfit_size){ canvas_w, canvas_h }, sw, sh),
		      "%s: a %dx%d canvas is not its %dx%d panel's shape on the 8-unit grid", p->id, canvas_w,
		      canvas_h, sw, sh);
		CHECK(mm > 0.0f && glass <= most + 1e-9,
		      "%s: a unit is %.5f mm on its %.1f mm glass, larger than the R36S's %.5f", p->id, glass, mm,
		      most);
		CHECK(canvas_h == shape.h || (double)mm / (canvas_h - 8) > most,
		      "%s: a %dx%d canvas, taller than its %.1f mm glass asks: %d units high would do", p->id,
		      canvas_w, canvas_h, mm, canvas_h - 8);
		for (j = 0; j < sizeof IS / sizeof IS[0]; j++)
			if (!strcmp(IS[j].id, p->id)) {
				row = true;
				CHECK(canvas_w == IS[j].w && canvas_h == IS[j].h && near(k, IS[j].unit),
				      "%s: the %dx%d canvas at %.6f px a unit, not %dx%d at %.6f", p->id, canvas_w,
				      canvas_h, k, IS[j].w, IS[j].h, IS[j].unit);
			}
		CHECK(row, "%s: no row in tools/canvasfit-check.c's IS: give it its canvas and its pixels a unit",
		      p->id);
	}

	printf("shapes:\n");
	{
		/* The shape alone (no glass, or one up to 52.5 mm high), then the
		 * glass: at 52.5 mm a 4:3 panel is the block, a hair more a
		 * grid step taller, and at the most each way */
		static const struct { int sw, sh; float mm; int w, h; } shapes[] = {
			{ 4, 3, 0, 1024, 768 }, { 16, 9, 0, 1368, 768 }, { 3, 2, 0, 1152, 768 }, { 2, 1, 0, 1536, 768 },
			{ 21, 9, 0, 1792, 768 }, { 5, 4, 0, 1024, 816 }, { 1, 1, 0, 1024, 1024 }, { 3, 4, 0, 1024, 1368 },
			{ 0, 0, 0, 1024, 768 }, { 4, 0, 0, 1024, 768 }, { 4, 3, 36.6f, 1024, 768 },
			{ 4, 3, 52.5f, 1024, 768 }, { 4, 3, 52.6f, 1032, 776 }, { 16, 9, 52.5f, 1368, 768 },
			{ 16, 9, 61.8f, 1624, 912 }, { 1, 1, 71.8f, 1056, 1056 }, { 4, 3, 60.2f, 1184, 888 },
			{ 1, 1, 60.0f, 1024, 1024 }, { 2, 1, 200.0f, 2048, 1536 }, { 4, 3, -1.0f, 1024, 768 },
		};
		size_t j;

		for (j = 0; j < sizeof shapes / sizeof shapes[0]; j++) {
			const canvasfit_size c = canvasfit_for(shapes[j].sw, shapes[j].sh, shapes[j].mm);

			printf("  %d:%d, %.1f mm: %dx%d\n", shapes[j].sw, shapes[j].sh, shapes[j].mm, c.w, c.h);
			CHECK(c.w == shapes[j].w && c.h == shapes[j].h && c.w % 8 == 0 && c.h % 8 == 0,
			      "%d:%d, %.1f mm: a %dx%d canvas, not %dx%d", shapes[j].sw, shapes[j].sh, shapes[j].mm, c.w,
			      c.h, shapes[j].w, shapes[j].h);
		}
	}

	printf("panels:\n");
	panel(640, 480, 52.5f, 1024, 768, (canvasfit_box){ 0, 0, 640, 480 }, 0.625f);
	panel(1024, 768, 48.8f, 1024, 768, (canvasfit_box){ 0, 0, 1024, 768 }, 1.0f);
	panel(1280, 720, 61.8f, 1624, 912, (canvasfit_box){ 0, 0, 1280, 720 }, 720.0f / 912.0f);
	panel(720, 720, 71.8f, 1056, 1056, (canvasfit_box){ 0, 0, 720, 720 }, 720.0f / 1056.0f);
	panel(1024, 768, 60.2f, 1184, 888, (canvasfit_box){ 0, 0, 1024, 768 }, 768.0f / 888.0f);
	/* The canvas its shape alone makes fills a panel too: the Smart Pro's
	 * 16:9 as it was, a 1:1 as the R36S Plus's was */
	panel(1280, 720, 0, 1368, 768, (canvasfit_box){ 0, 0, 1280, 720 }, 0.9375f);
	panel(720, 720, 0, 1024, 1024, (canvasfit_box){ 0, 0, 720, 720 }, 0.703125f);
	/* A 4:3 profile on the 720x720 panel, a 1:1 one on a 640x480, and the
	 * Smart Pro's on a 4:3 one */
	panel(720, 720, 71.8f, 1024, 768, (canvasfit_box){ 0, 90, 720, 540 }, 0.703125f);
	panel(640, 480, 52.5f, 1024, 1024, (canvasfit_box){ 80, 0, 480, 480 }, 0.46875f);
	panel(1024, 768, 48.8f, 1624, 912, (canvasfit_box){ 0, 96, 1024, 575 }, 575.0f / 912.0f);
	{
		const canvasfit_box b = canvasfit_place((canvasfit_size){ 1024, 768 }, 0, 480);

		CHECK(!b.w && !b.h && canvasfit_scale((canvasfit_size){ 1024, 768 }, 0, 480) == 0.0f,
		      "a panel that cannot be read: nothing");
	}

	printf("the programs take it from src/canvasfit.h:\n");
	{
		static const char *const present[] = { "640.0f", "- 320.0f", "- 240.0f", "(panel_w - 640)",
		                                        "(panel_h - 480)" };
		static const char *const diatom[] = { "/ 1024.0f", "/ 768.0f", "< 768 ?", "ov_scale" };
		static const char *const pk[] = { "0.625f", "PANEL_S", "lw = 640", "lh = 480" };

		/* A canvas from the surface alone, without the glass */
		static const char *const shape_only[] = { "canvasfit_surface_scale(", "canvasfit_for(lw, lh)" };

		none_in("src/device/pixel2.c", present, 5);
		none_in("diatom/port/gles_draw.h", diatom, 4);
		none_in("diatom/port/gles_present.h", diatom, 4);
		none_in("diatom/port/brick.c", diatom, 4);
		none_in("diatom/port/pixel2.c", diatom, 4);
		none_in("tools/portkeys.c", pk, 4);
		none_in("diatom/port/gles_draw.h", shape_only, 2);
		none_in("diatom/port/brick.c", shape_only, 2);
		none_in("diatom/port/pixel2.c", shape_only, 2);
		none_in("tools/portkeys.c", shape_only, 2);
		in("src/resident.c", "\\tpanel_h_um=%d", "the launcher does not send Diatom the panel's glass with a game");
		in("diatom/src/proto.c", "\"panel_h_um\"", "Diatom does not read the panel's glass from RUN");
		in("diatom/src/main.c", "diatom_port_panel(m.panel_h_um)", "Diatom does not hand the glass to its port");
		in("diatom/port/brick.c", "#include \"panelunits.h\"", "the Brick's port draws without the glass");
		in("diatom/port/pixel2.c", "#include \"panelunits.h\"", "the GPU ports draw without the glass");
		in("diatom/port/gles_draw.h", "panel_unit_scale(g_surface_w, g_surface_h)",
		   "the GPU path draws without the glass");
		in("tools/portkeys.c", "plat_profile_boot();", "portkeys does not wear the handheld the boot names");
		in("tools/portkeys.c", "canvasfit_for(lw, lh, pk_lit_h_mm)", "portkeys makes its canvas without the glass");
	}

	if (fails) {
		printf("canvasfit: %d failed\n", fails);
		return 1;
	}
	printf("canvasfit: ok\n");
	return 0;
}
