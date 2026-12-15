CHECKS += check-smartpros-boot
#| the TrimUI Smart Pro S's boot loader, as its boot ROM reads it from the card: its defconfig (u-boot
#| patch 0001) has LPDDR4 at 1200 MHz with the DRAM values mainline's own A523 boards have (the Radxa
#| Cubie A5E's, the Avaota A1's), with which its driver finds a TG5050's 1 GiB, and none of TrimUI's
#| boot0 header's (TPR2, TPR6, TPR10, TPR11, TPR12), with which it fails the DRAM test and SPL stops
#| with the handheld dark; the committed SPL is an eGON image the boot ROM takes (checksum, the A523's
#| SPL room) and has those values as compiled (its `struct dram_para`, and TPR11 and TPR12 in its
#| code), U-Boot's FIT where SPL reads it from a 128 KiB start, `genimage.cfg` the boot loader 128 KiB
#| into a GPT card; boot0's values in the defconfig, the struct or the code fail it.
#| `SMARTPROS_IMG=<image>` also reads an image's boot area (a GPT's entries before 128 KiB, nothing at
#| 8 KiB, the committed boot loader at 128 KiB). No gpio-hog in the dts (the BSP's pinctrl-sunxi.c adds
#| its GPIO ranges after gpiolib sets hogs up, so a hog defers the pin controller for good and no SD host
#| probes), unless a kernel patch adds them from of_gpio_ranges_fallback. Host Python, no device

# The Smart Pro S's boot loader and its DRAM values (plastron/scripts/smartpros-boot-check.py)
check-smartpros-boot:
	@python3 -I plastron/scripts/smartpros-boot-check.py
