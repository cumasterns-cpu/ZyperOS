CHECKS += check-r36s-boards
#| the genuine R36S boards with a part of their own: each overlay in
#| board/r36s/overlays/board-*.dtbo is dtc's build of its .dts and holds what its board's own tree
#| has and nothing else (`board-r36xx`: the RK817's LDO9 as `vcc_wifi`, 3.3 V, always on, for the
#| R36XX's Wi-Fi chip, and its model, on the genuine tree's own LDO9 node, which stays empty for
#| every other board; `board-rgb20s`: the Powkiddy RGB20S's GPIO0_B7 to its rumble motor, `vcc_host`
#| off, the OTG controller on a fixed 5 V with no switch, PWM0 on and the joypad's rumble on it, and
#| its model; `board-motor`: the same parts for a genuine R36S whose owner added a motor on that
#| line, with no model, so the R36S's stays); the card carries every overlay, boot-slots.cmd lays `zy_board=`'s after the
#| panel's, a clone board never gets one, r36s-boot.txt names each commented out, and usbrole's
#| facts name each rail. Each overlay laid on the built genuine tree after each panel's is checked
#| by the image build (post-image.sh) and `make r36s-kernel`. Host Python and dtc, no device

# The genuine boards' own overlays and their wiring (plastron/scripts/r36s-board-check.py)
check-r36s-boards:
	@python3 -I plastron/scripts/r36s-board-check.py
