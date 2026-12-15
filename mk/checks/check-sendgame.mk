CHECKS += check-sendgame
#| Share Games' transport on the host, no handheld: a game's files as Share Games sends them
#| (`src/sendplan.h`, Delete Game's own rule read the other way) for a cartridge with its cover,
#| video, save and states, a disc set in its folder and a loose `.cue` with its tracks, each kind
#| only when asked; what stays (a fetch's leftovers, the cover put aside, Undo Load's state, the
#| achievement set's cache, a computer's dot files); a game that leads out of its folders refused;
#| then every file sent with curl, the launcher's own HTTP client, to the real File Transfer server
#| (`build-native/portal-serve`) over a second scratch card: each there to the byte, no `.part`
#| left, nothing else on that card touched, its shelf listing the games with their picture and
#| video, a file the other card has whole not sent again, and an upload cut halfway (the server's
#| `cut`, as a Wi-Fi drop) going on from the byte the other card kept

check-sendgame: build-native/sendgame-plan build-native/portal-serve
	@python3 tools/sendgame-check.py

build-native/sendgame-plan: tools/sendgame-plan.c src/sendplan.c src/sendplan.h src/gamedel.c src/gamedel.h \
                            $(CARD2IO_SRC) src/sheet.c src/portinfo.c src/library.c src/db.c src/favorites.c \
                            src/stats.c src/atomic.c $(I18N_SRC) FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/sendgame-plan.c src/sendplan.c src/gamedel.c $(CARD2IO_SRC) src/sheet.c src/portinfo.c \
	      src/library.c src/db.c src/favorites.c src/stats.c src/atomic.c $(I18N_SRC) -lsqlite3 -lpthread
