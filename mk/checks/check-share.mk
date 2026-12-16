CHECKS += check-share
#| Share Games' two ends on the host (`src/share.h`), each over a scratch card, on loopback: the
#| receiver found (WHO, HERE), the offer named and its list posted to File Transfer's server in
#| its share mode, each game judged against the receiver's card (new, Already here by both ends'
#| sums, Another copy here left as it is, No room past the card's room, a BIOS file it lacks for a
#| game that goes, one it has never sent), Not Now said to the sender, Take Them: every file it took
#| there to the byte and nothing it did not take accepted (another path, another size, a listing,
#| a download, a delete, the page; a wrong token), a game on its shelf as each one lands, a
#| connection cut halfway going on from the byte kept, Stop After This Game and Cancel Now (its
#| part deleted there)

SHARE_HARE_SRC = src/hare.c src/sheet.c $(CARD2IO_SRC) src/clients.c src/httpd.c src/xfer.c src/card2.c \
                 src/mp4lib.c src/captive.c src/atomic.c $(HARE_GAME_MEDIA) $(HARE_CARD2_LIB) $(I18N_SRC)

check-share: build-native/share-serve build-native/share-send
	@python3 tools/share-check.py

build-native/share-serve: tools/share-serve.c src/share.c src/share.h src/sendplan.h $(SHARE_HARE_SRC) FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -D_GNU_SOURCE -O1 -g -DHARE_PORTS=0 \
	      -DPICK_TMP='"$(CURDIR)/build-native/share-serve-albumpick"' \
	      -DART_NAMES_TMP='"$(CURDIR)/build-native/share-serve-artnames"' \
	      -o $@ tools/share-serve.c src/share.c $(SHARE_HARE_SRC) -lz -lm -lsqlite3 -lpthread

build-native/share-send: tools/share-send.c src/share.c src/share.h src/sendplan.c src/sendplan.h $(SHARE_HARE_SRC) FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -D_GNU_SOURCE -O1 -g -DHARE_PORTS=0 \
	      -DPICK_TMP='"$(CURDIR)/build-native/share-send-albumpick"' \
	      -DART_NAMES_TMP='"$(CURDIR)/build-native/share-send-artnames"' \
	      -o $@ tools/share-send.c src/share.c src/sendplan.c $(SHARE_HARE_SRC) -lz -lm -lsqlite3 -lpthread
