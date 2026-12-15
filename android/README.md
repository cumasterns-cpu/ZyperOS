# ZyperOS Installer for Android

Puts [ZyperOS](../README.md) on a microSD card from a phone, with a USB card
reader, or updates a card that already has it without touching the games,
saves and settings on it: the [desktop installer](../installer/README.md)'s
steps and checks, with no computer. By [Jason3x](https://github.com/Jason3x),
built on [EtchDroid](https://github.com/EtchDroid/EtchDroid)'s USB writer.

Its screens are in ZyperOS's design ([DESIGN.md](../DESIGN.md): Lexend, the
Beard and Salt & Pepper themes, lime for what is on), in the firmware's ten
languages ([res/strings/GLOSSARY.md](../res/strings/GLOSSARY.md)).

## Download

Every ZyperOS release on the
[releases page](https://github.com/tarikbc/ZyperOS/releases/latest) carries
the app with the card images and the desktop installer, at ZyperOS's version:
`ZyperOS-Installer-<version>-Android.apk`, with its sum in the release's
`SHA256SUMS`. Open it on the phone and allow the install. It needs Android 6.0
or newer, and a USB card reader: the phone's own card slot can't be written.

## What it does

1. **Handheld:** each one a ZyperOS release carries an image for
   (`config/devices`), and each one another's image carries (the TrimUI
   Brick Pro, on the Brick's), whose card gets a line naming it
   (`brick-boot.txt`); an image older than it is refused.
2. **What to do:**
   - **Erase and install:** the latest release's image for the handheld,
     downloaded and used only when the release's `SHA256SUMS` names it and it
     is exactly its size and its sum. A release candidate's or a test kit's
     app (`1.1.2-rc.2`, `1.0.6-kit.2`) writes its own release's image
     instead, as the desktop installer of that version does: GitHub never
     makes a pre-release the latest.
   - **Update card:** the same image, written from its bootloader through its
     system partition only, after the card's own partition table and boot
     partition's name say it is this handheld's ZyperOS card (the desktop's
     `plan_update`). The games partition and the table are never written.
   - **Image file:** a ZyperOS image on the phone, `.img` or `.img.xz`, used
     only when its boot partition says it is ZyperOS for the handheld picked.
3. **Board** (the R36S): the name printed on its board (the R36S Plus's and
   the R36H's among them), a clone board, or a panel by its name; its lines
   go into the image's `r36s-boot.txt` (the R36H's boards also name it), and
   an image with no overlay for it is refused.
4. **The write:** the image's boot partition is unpacked on the phone, and
   the rest is unpacked from the `.xz` as it is written, so the phone never
   holds the whole image. For a handheld on the Brick's system (the TrimUI
   Brick and Smart Pro), the GPU and Wi-Fi files ZyperOS can't include are the
   ones the image's own system lists (`/usr/share/zyperos/closed/*.list`, read
   from the image; the 1.0.6 to 1.1.0 images' table is in the shared data),
   each downloaded from where it is published and checked, and put in the
   boot partition with the board line. That boot partition is read back
   before anything goes on the card, and the whole card is read back after.
   When a file can't be had or isn't right, nothing is written.

A ZyperOS handheld's **Flash Drive** is never written: it is only the
ZYPEROS part of the card in the handheld, and the app knows it by what it says
it is (its SCSI inquiry's vendor), as the desktop installer does. After a
write the app keeps the card reader, so the phone doesn't mount the card or
say it is damaged: unplug it and put the card in the handheld.

The app sends nothing about you or your phone: it downloads ZyperOS's
releases from GitHub and the closed files from their publishers.

Not here yet, the desktop installer has them: the BatleXP G350 and handhelds
still in testing, Update over Flash Drive, PICO-8 and PortMaster without
Wi-Fi on a new card, the Systems step, a notice when a newer installer is
out, and the table written last on a fresh install with the Brick's GPT
fitted to the card.

## How it is made

| Where | What |
|---|---|
| `app/src/main/java/com/zyperos/installer/` | The installer: its home screen, the release download, the image made ready for the card, the image handed to the writer, the Flash Drive check, the reader kept after a write |
| `app/src/main/java/com/zyperos/installer/core/` | Plain Java, no Android, held by the unit tests: the update's plan, the boot partition's FAT edits, the image's closed-file lists (its squashfs), the R36S's board line, the shared data |
| `app/src/main/java/eu/depau/etchdroid/` | EtchDroid's USB writer and its screens: the card reader, the check before the write, the write and the read-back |
| `app/src/main/assets/installer-data.json` | What both installers know of the handhelds, written by `tools/installer-data.py` |
| `app/src/main/res/values*/design.xml`, `ui/Design.kt` | ZyperOS's colors and sizes, written by `tools/designdef.py` |

The handhelds, the R36S's boards, the update's span, the closed files' rules
and the Flash Drive's vendor come from one file, `installer-data.json`, which
`tools/installer-data.py` writes from `config/handhelds`, the device profiles
and the desktop installer's tables. `make check-installer-data` fails when it
is not what the script writes, and the desktop installer's cargo tests hold
the same file to their tables, so a change on one side and not the other
fails. Run `make installer-data` after a handheld, a board or a closed-file
rule changes. The colors are the same: `make design` writes them,
`make check-design` holds them, and `installer/tools/check-design.sh` holds the
font and the lockups to `res/`. The launcher icons are Zyper's head on lime,
drawn by `sh installer/tools/icons.sh android`.

[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) has the notes for working on it.

## Building and testing

```sh
./gradlew testDebugUnitTest   # the unit tests, on the JVM
./gradlew assembleDebug       # app/build/outputs/apk/debug/app-debug.apk
```

The unit tests read the repository's own files (the desktop installer's
squashfs fixtures, the R36S's `r36s-boot.txt`), so run them from inside it.
`.github/workflows/android.yml` runs both, and the release build unsigned,
for every pull request that changes the app.

## Releases and signing

`.github/workflows/release.yml` builds the APK for each ZyperOS release, next
to the desktop apps, at the Makefile's `VERSION` (`tools/set-version.sh` sets
the app's `versionName` with it, and the version code follows from it), signs
it with the project's key, checks the APK against that key and the version,
and adds it to the release and its `SHA256SUMS`. Android installs an update
only over an app signed with the same key, so the key never changes: keep
the keystore and its passwords safe, outside the repository. A key is never in
the tree (`.gitignore`).

The key comes from four repository secrets, which only a tag's build reads:

| Secret | What |
|---|---|
| `ANDROID_KEYSTORE_BASE64` | The keystore file, in base64 |
| `ANDROID_KEYSTORE_PASSWORD` | The keystore's password |
| `ANDROID_KEY_ALIAS` | The key's alias in it |
| `ANDROID_KEY_PASSWORD` | The key's password (for a PKCS12 keystore, the keystore's) |

A pull request that changes `release.yml` signs its APK with a throwaway key
made in the run, as the desktop apps' updates are.

## Licenses

The app is under the GNU General Public License, version 3 ([LICENSE](LICENSE),
the repository's text), with ZyperOS's notice and additional terms in
[NOTICE](../NOTICE), except the code it takes from EtchDroid, which stays
under EtchDroid's own GPL-3.0. The name ZyperOS Installer, Zyper and the
ZyperOS logo are trademarks ([TRADEMARK.md](../TRADEMARK.md)).
[THIRD-PARTY.md](THIRD-PARTY.md) names EtchDroid and every library the app is
built with, at its version and license. The GPU and Wi-Fi files for the Brick
and the Smart Pro are not in the app or in ZyperOS: the app downloads them from
their publishers, and their own licenses apply.
