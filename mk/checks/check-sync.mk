CHECKS += check-sync
#@ quiet
#@ handhelds
#| Sync's parts that need no handheld (`src/syncpair.c`, `src/syncrule.c`, `src/synclists.c`,
#| `src/syncgroups.c`, `src/syncfolders.c`, `src/syncconfl.c`): the six digits both handhelds show
#| when they pair (vectors from Python's hashlib, the same whichever asked, none for one device
#| twice or what is no ID); when Syncthing may run (never in a game, never without a network, a
#| phone's tethering one, under 20% off the charger and while Getting hot it waits); the ring, a
#| sync cut short in warning until it finishes, and the row's words; Favorites and Play Time
#| between two handhelds' own libraries (a favorite and its removal travel, the newer word wins,
#| a session added on the other and listed only by the one that played it, a second pass writes
#| nothing); the settings of the groups on (a shipped value never takes back a choice, a group
#| off takes nothing, nothing of one handheld's hardware in any file, the accounts only with
#| their group, the networks only the ones a handheld lacks); the folders other devices see (one
#| a system, the PSP's one, the states' without the library, Staggered for 30 days); two saves
#| of one game kept newer first, the pick under the save's name and the other in the older
#| copies, and one put back; a game's save folder decided by its save, never by a cartridge's
#| clock (`.rtc`) alone, the clock copied in with its save; Syncthing (a stand-in, tools/sync-fake.py) stopped for a game with no
#| CPU at all, going on and scanning the game's folders as it ends, waiting under 20% off the charger,
#| while hot and with no network, and stopped when Sync goes off; the folders shared only with the devices the player confirmed (and the
#| handhelds a confirmed computer introduced), a pairing done only when Syncthing says so, a datagram's
#| "no" only from the pairing's address, and a REST path with a game's name in it encoded (a space, a
#| control byte or a # refused); the BIOS group (`src/syncbios.c`): Bios/ shared with no delete taken
#| and scanned only when Sync asks, a file judged by its firmware line's size, what a held file or one
#| of a wrong size becomes (rule 1 sent, rule 2 the good one, rule 3 the shared one stays), the
#| ignore lines held and read back, Syncthing's blocksHash (Python's vectors), the folder's files
#| without Syncthing's own, a conflict copy's name, and a file set aside into .stversions by its path;
#| a game spelled in two cases (`src/synccase.c`): the clash found on both cards, one rule from either
#| side, one renames, both then at 100%, a write keeping the card's spelling, Two Saves across cases,
#| and the engine stuck at Syncing 99% until it renames; Auto Off held while Sync works, and no
#| longer once nothing moves (TASK_SYNC); and Syncthing in every image a release builds
#| (`tools/sync-image-check.py`: each RELEASE=1 flavor's defconfig and fragments) whose handheld has
#| a way to a network, as its profile says (Wi-Fi, an adapter, a host port), so a new handheld's
#| image cannot come without it

check-sync: build-native/sync-check build-native/syncd-check
	@./build-native/sync-check
	@./build-native/syncd-check tools/sync-fake.py
	@python3 tools/sync-image-check.py

SYNC_CHECK_SRC := src/syncpair.c src/syncrule.c src/synclists.c src/syncgroups.c src/syncfolders.c \
                  src/syncconfl.c src/syncbios.c src/synccase.c src/syncfile.c src/syncpeers.c src/stapi.c src/cableid.c src/db.c \
                  src/atomic.c

build-native/sync-check: tools/sync-check.c $(SYNC_CHECK_SRC) $(SYNC_CHECK_SRC:.c=.h) $(I18N_SRC) FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Werror -D_GNU_SOURCE -O1 -g $(MEDIA_SAN) \
	      -o $@ tools/sync-check.c $(SYNC_CHECK_SRC) $(I18N_SRC) -lsqlite3 -lpthread

# The engine around a game with tools/sync-fake.py as Syncthing: started on,
# stopped (SIGSTOP, no CPU) for a game and every pass of it, going on and
# scanning the game's folders as it ends, waiting under 20% off the charger,
# while hot and with no network, no folder for an unconfirmed device, and
# told to stop when Sync goes off
SYNCD_CHECK_SRC := src/syncd.c $(SYNC_CHECK_SRC) src/spawn.c src/rajson.c src/taskhold.c

build-native/syncd-check: tools/syncd-check.c tools/sync-fake.py $(SYNCD_CHECK_SRC) src/syncd.h $(I18N_SRC) FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Werror -D_GNU_SOURCE -O1 -g $(shell sdl2-config --cflags 2>/dev/null) \
	      -o $@ tools/syncd-check.c $(SYNCD_CHECK_SRC) $(I18N_SRC) -lsqlite3 -lpthread
