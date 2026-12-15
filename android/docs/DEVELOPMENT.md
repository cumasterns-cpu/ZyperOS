# ZyperOS Installer for Android: notes for working on it

The app does what the desktop installer (`installer/src-tauri/src/`) does, the
same way, file for file where it can:

| The app | The desktop installer | What |
|---|---|---|
| `core/UpdatePlanner.java` | `writer.rs` (`plan_update`, `table_of`) | An update's span, the card's table checked against the image's, the boot partition's name |
| `core/SquashFs.java`, `core/ClosedLists.java` | `squashfs.rs`, `closed.rs` | The closed files an image's own system lists, its 1.0.6 to 1.1.0 table, each file checked |
| `core/BootFat.java` | `closed.rs` `into_boot` (the fatfs crate) | Files into the image's boot partition, written over, read back |
| `core/R36sBoot.java`, `core/BootLines.java` | `r36s.rs`, `carried.rs` | The R36S's board lines in `r36s-boot.txt`, the line naming a handheld another's image carries (`brick-boot.txt`), each read back |
| `core/ImageHead.java` | `image.rs` `device_of` | Which handheld an image is for, from its boot partition's label |
| `core/Inquiry.java`, `FlashDrive.kt` | `cards.rs` (`FLASH_DRIVE_VENDOR`) | A handheld's Flash Drive, known by its SCSI inquiry |
| `Releases.kt`, `core/ReleaseTag.java`, `core/Sums.java` | `release.rs` (`kit_tag`, `release_for`) | The release the app writes (the latest, or a release candidate's or a test kit's own), its `SHA256SUMS`, a download checked against it |
| `Preparer.kt` | `install.rs` `write_here` | The image made ready: closed files, board line, read back |
| `ImageProvider.kt` | `closed.rs` `Overlay`, `image.rs` `open` | The edited boot partition, then the rest of the image unpacked as it is read |
| `CardHold.kt` | `device.rs` (eject) | The card left alone after the write |

The `core/` classes are plain Java with no Android in them, so the unit
tests (`app/src/test/`) run them on any JVM, on the desktop installer's own
squashfs fixtures and the card's own `r36s-boot.txt`, and port its tests.

## The shared data

`app/src/main/assets/installer-data.json` is written by
`tools/installer-data.py` (`make installer-data`) from `config/handhelds`,
`config/devices`, each profile, each build's `.mk`, the desktop installer's
`r36s.rs`, `install.rs`, `closed.rs` and `release.rs`, and plastron's
`usbdrive` inquiry. Never edit it by hand. `make check-installer-data` fails
when it is stale, and the desktop's cargo tests hold it to their tables
(`the_android_app_*`). The app shows the handhelds a release carries
(`released`); a new one there shows up here with no code change.

## The write

1. `ZyperViewModel` gets the image: the release's (`Releases`), downloaded
   only when `SHA256SUMS` names it and checked for its size and sum, or the
   player's file (an `.img.xz` copied into the cache, an `.img` read where it
   is).
2. `Preparer` checks the image is ZyperOS for the handheld picked, reads the
   closed files its own lists name (Brick's system only) and fetches each one
   (kept, checked, in the app's files for the next card), unpacks the image's
   first bytes through its boot partition, puts the files and the R36S's
   board line in, and reads all of it back.
3. `ImageProvider` serves those first bytes, then the rest of the image from
   the `.xz` (seeking by its blocks) or the `.img`, as one image of a known
   size.
4. EtchDroid's screens pick the card reader and confirm; its `WorkerService`
   refuses a handheld's Flash Drive (`FlashDrive`), checks the card for an
   update (`UpdatePlanner`, `UpdateRegistry`), writes, reads the whole card
   back, and on success hands its claimed reader to `CardHold` instead of
   letting it go, so Android doesn't take the card back.

## Translations

The app's own words are `res/values/zyper_strings.xml`, in the firmware's
ten languages (`values-de`, `-es`, `-fr`, `-it`, `-ja`, `-ko`, `-pt-rBR`,
`-vi`, `-zh-rCN`), with `res/strings/GLOSSARY.md`'s terms: "write", never "flash".
EtchDroid's own screens keep its `strings.xml` in those languages.

## Releases

There is no release of the app on its own: a tag `v<version>` is ZyperOS's,
and `release.yml` builds the APK into that release (the [README](../README.md),
"Releases and signing"). `tools/set-version.sh <version>` sets the app's
`versionName` with ZyperOS's; the version code follows from it
(`app/build.gradle.kts`, `versionCodeOf`).
