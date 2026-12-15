CHECKS += check-smartpro-board
#@ handhelds
#| the TrimUI Smart Pro's plastron board is the Brick's but for its own lines:
#| `smartpro_defconfig` is `brick_defconfig` with its device, name, post-script argument, boot
#| pictures and its own overlay after the Brick's; its
#| `genimage.cfg` the Brick's with `SMARTBOOT` and `smartpro.dtb`; its slot boot the Brick's with
#| `smartpro.dtb` and the Brick's prelude; its boot loader's defconfig has the memory values
#| TrimUI's boot0 leaves on a running Smart Pro (LPDDR4 at 792 MHz, DCDC3 at 1.1 V, the trained
#| DX delays in TPR11 and TPR12, never the header's untrained ones) and lets a charger start it, as
#| the Brick's (`TRIMUI_CHARGER_STARTS`, its mark's instruction in the committed SPL); and the start
#| script runs sppad, never brick-pad, on a Smart Pro, after it drives PD11 (GPIO 107), the pads'
#| 5 V, high, a pin its device tree, as TrimUI's, gives to no node: no `led_power_gpio`, which the
#| Brick's hands to the LED driver, and its LEDs held to 60 (`led_max_level`, TrimUI's limit); its
#| centre light, LED 0, active low (`led_active_low`: each channel lights 255 less than its number,
#| so it showed each colour's opposite), which the kernel's patch 0064 sends each channel 255 less,
#| after the limit, on the frame and the per-channel files; the gauge's board file is its own
#| (`board/smartpro/rootfs-overlay/etc/default/gauge`): its card folder, its 23 LEDs as four
#| lights, the centre light at the bottom and each ring round a stick in three runs; its plastron
#| flavor merges the Brick's fragments, the ports' part (`board/zyperos/ports.config`) with them;
#| its boot loader's patch 0002 scans the DX delays
#| (TPR11, TPR12) on each unit and patch 0003 keeps the result on the card (`check-smartpro-dxrec`),
#| the committed boot loader is built with both, and the start script logs the values U-Boot puts in
#| `/dram`; and its device tree has uart3 and uart4 on, aliased `serial3` and `serial4`, the halves'
#| ports sppad reads (`/dev/ttyS3`, `/dev/ttyS4`), and TrimUI's G2D node on, which its turn of fb0
#| needs, with a kernel patch that probes the G2D before the display driver (`g2d_module_init` a
#| subsys_initcall on the A133): without either its kernel stops in fb_init, before userspace
