/* SPDX-License-Identifier: GPL-3.0-only */
/* make check-carried: an image that carries another handheld (config/handhelds,
 * a line "id image": the R36S Plus on the R36S's) links that handheld's
 * profile beside its own and runs as it when the boot names it on the
 * kernel's line (zyperos.handheld=ID: the card's zy_handheld=ID, or r36splus
 * for zy_panel=plus, board/r36s/boot-prelude.cmd), before the canvas is laid out (src/profile.c,
 * src/main.c). Built as mk/cross.mk builds the device, its profile sources
 * and its flags asked of mk/cross.mk itself (tools/carried-check.sh), once an
 * image. argv: the image's id, then the ids it carries. No SDL. */
#include "canvas.h"
#include "device/profile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;

/* Every handheld with an image of its own (src/device/handhelds.h) */
#define ZY_NAME(id) #id,
static const char *const images[] = { ZY_IMAGES(ZY_NAME) };
#undef ZY_NAME

#define CK(cond, ...) do { \
	if (cond) break; \
	printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); fails++; \
} while (0)

static int linked(void)
{
	int n = 0;

	while (plat_profile_at(n)) n++;
	return n;
}

/* Back to the image's own, by its own id on the line */
static void wear_own(const char *own)
{
	char line[96];

	snprintf(line, sizeof line, "zyperos.handheld=%s", own);
	CK(plat_profile_from_cmdline(line) && !strcmp(plat_profile()->id, own),
	   "%s: zyperos.handheld=%s does not wear its own profile again", own, own);
}

int main(int argc, char **argv)
{
	const char *own = argc > 1 ? argv[1] : "";
	char line[256], path[64];
	int i, carried = 0;

	if (argc < 2) {
		fprintf(stderr, "usage: carried-check IMAGE [CARRIED...]\n");
		return 2;
	}
	/* The build starts as its own, and links its own and the ones it
	 * carries, in config/handhelds' order, and no other */
	CK(!strcmp(plat_profile()->id, own), "%s: the build starts as %s", own, plat_profile()->id);
	CK(linked() == argc - 1, "%s: the build links %d profiles, not its own and the %d it carries", own,
	   linked(), argc - 2);
	CK(plat_profile_at(0) && !strcmp(plat_profile_at(0)->id, own), "%s: the first linked profile is not its own",
	   own);
	for (i = 2; i < argc; i++)
		CK(plat_profile_at(i - 1) && !strcmp(plat_profile_at(i - 1)->id, argv[i]),
		   "%s: carries %s, which the build does not link (mk/cross.mk, src/device/handhelds.h)", own, argv[i]);

	/* No word on the line: its own stays */
	CK(!plat_profile_from_cmdline("root=/dev/mmcblk0p2 rootfstype=squashfs ro rootwait zyperos.slot=a "
	                              "zyperos.trial=0\n") && !strcmp(plat_profile()->id, own),
	   "%s: a line with no zyperos.handheld= changes the profile", own);

	/* Each handheld it carries, named as the boot names it: worn, and the
	 * canvas laid out after it is that handheld's screen's */
	for (i = 2; i < argc; i++) {
		const device_profile *p;
		canvasfit_size c;

		snprintf(line, sizeof line, "root=/dev/mmcblk0p2 rootfstype=squashfs ro rootwait console=tty1 panic=10 "
		         "zyperos.slot=a zyperos.trial=0 zyperos.handheld=%s\n", argv[i]);
		CK(plat_profile_from_cmdline(line), "%s: zyperos.handheld=%s is not worn", own, argv[i]);
		p = plat_profile();
		CK(!strcmp(p->id, argv[i]), "%s: zyperos.handheld=%s wears %s", own, argv[i], p->id);
		canvas_init(p);
		c = canvasfit_for(p->screen.aspect_w, p->screen.aspect_h, p->screen.active_h_mm);
		CK(canvas_w == c.w && canvas_h == c.h, "%s as %s: the canvas is %dx%d, not its screen's %dx%d", own,
		   argv[i], canvas_w, canvas_h, c.w, c.h);
		printf("  ok   %s's image as %s: %s, %dx%d panel, canvas %dx%d\n", own, argv[i], p->name,
		       p->screen.panel_w, p->screen.panel_h, canvas_w, canvas_h);
		wear_own(own);
		/* At the line's start and at its end with no newline, as words */
		snprintf(line, sizeof line, "zyperos.handheld=%s root=/dev/mmcblk0p2", argv[i]);
		CK(plat_profile_from_cmdline(line) && !strcmp(plat_profile()->id, argv[i]),
		   "%s: zyperos.handheld=%s first on the line is not worn", own, argv[i]);
		wear_own(own);
		snprintf(line, sizeof line, "root=/dev/mmcblk0p2 zyperos.handheld=%s", argv[i]);
		CK(plat_profile_from_cmdline(line) && !strcmp(plat_profile()->id, argv[i]),
		   "%s: zyperos.handheld=%s last on the line is not worn", own, argv[i]);
		wear_own(own);
		/* Not a word of its own, or more than the id */
		snprintf(line, sizeof line, "root=/dev/mmcblk0p2 xzyperos.handheld=%s", argv[i]);
		CK(!plat_profile_from_cmdline(line) && !strcmp(plat_profile()->id, own),
		   "%s: xzyperos.handheld=%s, not the word, wears %s", own, argv[i], plat_profile()->id);
		snprintf(line, sizeof line, "zyperos.handheld=%sx", argv[i]);
		CK(!plat_profile_from_cmdline(line) && !strcmp(plat_profile()->id, own),
		   "%s: zyperos.handheld=%sx wears %s", own, argv[i], plat_profile()->id);
		/* From the kernel's line as a file (/proc/cmdline on the device) */
		snprintf(path, sizeof path, "%s/carried-check.%d", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp",
		         (int)getpid());
		{
			FILE *f = fopen(path, "w");

			if (f) {
				fprintf(f, "root=/dev/mmcblk0p2 ro zyperos.handheld=%s zyperos.slot=b\n", argv[i]);
				fclose(f);
			}
		}
		setenv("ZYPEROS_CMDLINE_FILE", path, 1);
		CK(plat_profile_boot() && !strcmp(plat_profile()->id, argv[i]),
		   "%s: plat_profile_boot does not wear %s from the kernel's line", own, argv[i]);
		unlink(path);
		wear_own(own);
		carried++;
	}

	/* A handheld this image does not carry, or none: its own stays */
	CK(!plat_profile_from_cmdline("zyperos.handheld=nosuchhandheld") && !strcmp(plat_profile()->id, own),
	   "%s: an id no profile has changes the profile", own);
	CK(!plat_profile_from_cmdline("zyperos.handheld= root=/dev/mmcblk0p2") && !strcmp(plat_profile()->id, own),
	   "%s: an empty zyperos.handheld= changes the profile", own);
	for (i = 0; i < (int)(sizeof images / sizeof images[0]); i++) {
		if (!strcmp(images[i], own)) continue;
		snprintf(line, sizeof line, "zyperos.handheld=%s", images[i]);
		CK(!plat_profile_from_cmdline(line) && !strcmp(plat_profile()->id, own),
		   "%s: zyperos.handheld=%s, another image's handheld, wears %s", own, images[i], plat_profile()->id);
	}
	setenv("ZYPEROS_CMDLINE_FILE", "/nonexistent/cmdline", 1);
	CK(!plat_profile_boot() && !strcmp(plat_profile()->id, own), "%s: no kernel's line changes the profile", own);

	if (fails) return 1;
	printf("ok: %s's image links its own profile%s%s%s and wears the one the boot's zyperos.handheld= "
	       "names; no word, another image's id or no id keeps its own\n", own,
	       carried ? " and the one it carries (" : "", carried ? argv[2] : "", carried ? ")," : "");
	return 0;
}
