CHECKS += check-xr829-boot-power
#| the XR829 (the Brick's, Brick Pro's and Smart Pro's Wi-Fi and Bluetooth chip) without power from
#| power-on until its drivers hold its enables low and power it, as TrimUI's boot loader leaves it
#| (sys_config's `bldo1_vol = 3300`, set and off): each board's device tree names `axp2202-bldo1` for
#| it, the boot loader's LDO table after every patch of the Brick's and the Smart Pro's writes register
#| 0x90 with BLDO1's bit (4) clear and BLDO1 at 3.3 V, nothing else writes 0x90, and both committed
#| boot loaders carry that table. Host Python, no device

# The XR829 left off by the boot loader (tools/xr829-boot-power-check.py)
check-xr829-boot-power:
	@python3 -I tools/xr829-boot-power-check.py
