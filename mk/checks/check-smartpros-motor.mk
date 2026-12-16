CHECKS += check-smartpros-motor
#@ handhelds
#| the TrimUI Smart Pro S's rumble motor has power: its device tree's pwm-vibrator (PWM0 channel 7,
#| PK23, 50 us) has a vcc-supply, a fixed regulator on PH12, high to run (`enable-active-high`), not
#| on at boot and not always on, so pwm-vibra raises PH12 only while an effect plays, as TrimUI's
#| own system buzzes the motor by PH12; PH12 is named nowhere else in the tree (no gpio-hog holding
#| it low, no `pmu_acin_usbid_drv` on the AXP2202's USB supply), the kernel has pwm-vibra and fixed
#| regulators built in, and the launcher's GPIO page names PH12 the regulator's. The kernel's build
#| runs the same check on the built `smartpros.dtb` (`--dtb`). Host Python, no device

# The Smart Pro S's motor power (plastron/scripts/smartpros-motor-check.py)
check-smartpros-motor:
	@python3 -I plastron/scripts/smartpros-motor-check.py
