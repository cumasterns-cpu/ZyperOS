/* SPDX-License-Identifier: GPL-3.0-only */
/* Whether a game resumes from its auto state, or starts from its battery
 * save because the save on the card is not the one the state was made with.
 *
 * A save state holds the whole machine, the cartridge's RAM too on cores
 * that keep it there (Gambatte's state carries it: libgambatte statesaver.cpp
 * "sram"). So a game resumed from its auto state after its battery save was
 * changed - a save put in over File Transfer or with the card in a computer,
 * one from another emulator, a game started once before its save was brought
 * over - came back with the state's old RAM: the save put in was not there,
 * and on the way out Diatom wrote the state's RAM over it. mGBA keeps no RAM
 * in a state it loads, but the game resumed where it was, its save read long
 * before, so the save put in was not seen either.
 *
 * Diatom writes, at the end of every state, the battery save as the card had
 * it then: whether it was there, its size and its mtime in seconds
 * (diatom/src/statefile.h, the save mark). On the way out the save is written
 * first and the state after it, so Diatom's own writes never count as a
 * change. At the start the launcher compares the mark with the save as it is:
 * one read at the end of the state, the block Diatom reads next anyway, and
 * one stat. A save that is not the one in the mark - another size, a time
 * more than 2 s from the mark's (a card's step: FAT keeps even seconds, and
 * the window ZyperOS's Syncthing folders use), gone, or there where the mark
 * says none was - starts the game from that save, and the launcher says so
 * over the game, as for a state left by the other core (src/corestate.h). Sync moves a save and its state together
 * and keeps their times, so a resume made on another handheld still resumes.
 *
 * RetroArch's Block SRAM Overwrite is not the same: it keeps the save in
 * memory but resumes the machine around it, so the game goes on from the
 * state's place with its old copy of the save, and writes that over the new
 * one at its next save. Here the game starts from the save, which is what was
 * put in.
 *
 * A state without the mark (from before it) resumes as before, and the six
 * save slots are not held to it: a state the player loads is loaded as asked.
 *
 * Plain C, no SDL: tools/resumesave-check.c holds it. */
#ifndef ZYPEROS_RESUMESAVE_H
#define ZYPEROS_RESUMESAVE_H

#include <stdbool.h>

/* True when the auto state at `state_path` has a save mark and the battery
 * save at `srm_path` is not the one in it. False for no state, a state
 * without the mark, or the same save. */
bool rsv_save_changed(const char *state_path, const char *srm_path);

#endif
