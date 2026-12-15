CHECKS += check-carried
#@ handhelds
#| an image that carries another handheld (config/handhelds' "r36splus r36s"): built as mk/cross.mk
#| builds each image (its profile sources and flags asked of mk/cross.mk), the R36S's links the R36S
#| Plus's profile beside its own and wears it when the kernel's line says zyperos.handheld=r36splus
#| (its canvas then 1056x1056, its glass's), every other image links its own alone; no word, an empty one,
#| another image's id or a word inside another keeps the build's own; src/main.c wears it before
#| its first canvas_init; and the log pack's panel line names the worn handheld's own panel
#| (hwf_builtin_panel), not its image's. Host C, no device

# The carried handhelds' profiles on a device (tools/carried-check.sh)
check-carried:
	@CC='$(CC)' sh tools/carried-check.sh
