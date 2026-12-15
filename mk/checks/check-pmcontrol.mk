CHECKS += check-pmcontrol
#| PortMaster's control.txt (res/portmaster/control.txt), copied with the cards and /roms in a
#| scratch folder and stand-ins for what it sources, sourced by a port script in PortMaster's own
#| layout run as launch.sh's run_port runs it: on the system card, `$directory` "roms" and its
#| GAMEDIR /roms/ports/<folder> as it always was; on the second card (roms/ports, ROMS/Ports, or
#| ports at its top), `$directory` that card's games root, from the script's own path, and its
#| GAMEDIR its own folder there, beside the script; `$controlfolder` the system card's PortMaster
#| from either

check-pmcontrol:
	@sh tools/pmcontrol-check.sh
