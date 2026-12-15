CHECKS += check-resumesave
#| a game's resume when its battery save is not the one its auto state was made with
#| (src/resumesave.h): the save mark Diatom writes last in a state (diatom/src/statefile.h) read
#| back, the save's file named by Diatom's own function (`diatom/include/diatom_save.h`), the same
#| save resuming (its time cut by a card or Sync up to 2 s: FAT's even second, Syncthing's window),
#| a save of another size, a time more than 2 s off, gone, or put in where there was none starting
#| the game from that save, and a state from before the mark resuming as before; diatom's
#| check-savemark holds Diatom's side, the mark the save as the card has it after the way out, in
#| the folder the game is handed both ways (RUN saves= and --saves)

check-resumesave: build-native/resumesave-check
	@./build-native/resumesave-check

build-native/resumesave-check: tools/resumesave-check.c src/resumesave.c src/resumesave.h \
                               diatom/src/statefile.h diatom/include/diatom_save.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Werror -O1 -g \
	      -o $@ tools/resumesave-check.c src/resumesave.c
