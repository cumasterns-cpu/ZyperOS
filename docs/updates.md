# System Update

How a ZyperOS device updates itself. Two layers, because the card holds two
different things:

1. **The card's ZyperOS folder** (the launcher, Diatom, the cores, the art,
   `launch.sh`): files on the games partition. Built and shipped here.
2. **The system image** (kernel, root, bootloader): partitions on the card.
   A design waiting for my approval, at the end. Until it lands, a new
   system image goes on with the ZyperOS Installer's Update.

And a third way in for layer 1 (and layer 2 on a card with slots): [over the
USB cable](#over-the-usb-cable), through the File Transfer page's Settings,
with the same signed lists.

## Layer 1: the ZyperOS folder

### What a release carries

Next to the card image, the installers and `SHA256SUMS`, every release from
`make release` has two more files for each device in `config/devices` (the
Pixel 2's are shown; docs/releases/README.md):

| File | What it is |
|---|---|
| `ZyperOS-v<ver>-pixel2-update.zpk` | Every file of the image's own ZyperOS folder, one after the other: a gzip member where that is at least 5% smaller, else the bytes as they are. |
| `ZyperOS-pixel2-update.txt` | The list: for each file its path, size, SHA-256, and place and length in the pack. Signed. Its `note` lines are What's New: the points under the release notes' "## What's new" heading, each whole, as plain text (tools/update-pack.py; until 2026-11-11 cut at 110 characters). The name has no version, so `releases/latest/download/` always finds the newest. |

The list (format 1, read by `update/manifest.c`):

```
zyperos-update 1
device pixel2
version 0.2.0
min-system 0.2.0
pack ZyperOS-v0.2.0-pixel2-update.zpk <size> <sha256 of the pack>
dir <path>                                   an empty folder to make
file <sha256> <size> <offset> <stored> <g|r> <path>
end <number of file lines>
sign <key id> <base64 Ed25519 signature>
```

- Text, one record a line, so the device needs no JSON parser and the
  installer, the shell and C read it the same way.
- The signature covers every byte up to and including the `end` line. One
  file holds list and signature, so the two can never be out of step.
- Paths are relative to the ZyperOS folder; `.card/` in front means the
  card's root (`Licenses/`, the empty `Roms/<system>` folders for a new
  system; never a dot folder such as `.media`, which whatever puts the first
  cover there makes), which the switch adds to and never removes from, as the
  image's first copy does.
- `min-system` is the oldest system image the folder runs on, one a device
  (`res/update/min-system-<id>`, which `tools/update-pack.py` reads for the
  device it packs). Raise a device's in the commit that makes its folder need
  something new from its image (a library, a kernel driver); a device with an
  older image is then told to use the installer. The folder carries it too,
  as `MIN-SYSTEM` beside `VERSION` (`mk/payload.sh` writes it from the same
  file, and `update-pack.py` refuses a folder whose `MIN-SYSTEM` is not the
  list's): Roll Back to the other system slot reads it on the card.
- Unknown keywords before `end` are read past, so a later format can add a
  line. A change an old updater must not read past changes the first line.
  Format 2 (`zyperos-update 2`) is the one such change so far: a system's
  list that names closed files (`closed <sha256> <size> <name> <url>`, see
  [Closed files](#closed-files)). An updater from before it refuses the
  list, so the check goes on to the folder's, whose new updater reads it.

### Keys

- Ed25519. The private key is made once on my Mac
  (`tools/update-key.sh new`, into `~/.config/zyperos/update-signing-key.pem`)
  and never goes into a repository, a container or GitHub Actions. Keep a
  copy somewhere safe: without it no device takes another update.
- Its public half goes in `res/update/keys/<key id>.pem`, committed. The key
  id is the first 16 hex digits of the SHA-256 of the raw 32-byte key.
- plastron puts those files in the system image at
  `/etc/zyperos/update-keys/`, where the card cannot change them. A device
  trusts every key there; a new key is trusted only from the first image that
  carries it, so the old key keeps signing until those images are out.
- An image with no key has System Update switched off (the program says
  "use the ZyperOS Installer"). Every image built before the first key is
  such an image.

### On the device

`zyperos-update` (`update/`, shipped in the folder, linked to the image's
libcurl, OpenSSL and zlib) does the work beside the launcher, so a download
goes on when the player leaves the screen. The launcher starts it and reads
its status file (`.userdata/pixel2/update/status`). Its log, and the boot
switch's, is `update/log` beside it (`log.1` the one before, at 256 KB);
both go into Settings' logs pack as `update.log` and `update.log.1`.

The launcher looks by itself each time Wi-Fi connects (unless it looked in
the last 5 minutes) and once a day, and says a new release once, by Zyper
on the shelf or a notice over a game. While the program downloads or
installs, Auto Off waits (on every screen and in a game, as for the
charger), and the status corner shows it with how far it is.

**check** reads the list from
`https://github.com/tarikbc/ZyperOS/releases/latest/download/ZyperOS-pixel2-update.txt`
(the folder's `cacert.pem` for TLS), checks the signature against the image's
keys and the device, and compares:

| Result | When |
|---|---|
| `uptodate` | the list's version is not newer than `ZyperOS/VERSION` (on Stable, also a test build newer than the newest stable release: never a step back) |
| `needs-system` | `min-system` is newer than the image (`/etc/zyperos/system`) |
| `available` | with the bytes to download: the files whose SHA-256 the installed folder's index (`ZyperOS/.files`) does not have |
| `ready` | that version is already staged and checked |
| `unsupported` | an image without System Update (no `/etc/zyperos/system` or no key) |

**download**, in order:

1. Refuses below 25% battery without a charger (`battery`), and when the card
   has less free space than the new folder needs (`space`), with the room it
   needs in the status file (`need <bytes>`, its 32 MB margin in). The page
   says that beside the card's free room, and its A, Check Again, runs the
   download again, which measures again and goes on when it fits.
2. Stages the new folder in `/mnt/SDCARD/ZyperOS.next/`, never touching the
   running one. Every file the installed folder already has (by the index) is
   copied from it, hashed on the way, so only changed files download.
3. Downloads the rest from the pack with HTTP ranges, one connection, the
   members sorted by place and joined into one request across gaps under
   512 KB. The pack's address is the exact release's, never `latest`, so a
   download resumed the next day cannot mix in the next release.
4. Each member is written to `<file>.zpart` as it arrives, then decoded to
   `<file>.tmp` while its SHA-256 is taken, compared with the list, synced,
   and renamed into place; a journal (`ZyperOS.next/.staged`) records it.
5. Cut short (Wi-Fi gone, power off, B and the device off): the next
   download keeps every journaled file and goes on from the byte the cut
   `.zpart` ended at (`stopped`). The launcher starts that next download by
   itself (src/sysupdate.c, `su_auto_step`): as soon as Wi-Fi connects,
   whether the download stopped or the handheld went off in the middle of
   it, and again after 2, 4, 8 ... up to 32 minutes while it keeps stopping
   on the same network. The page says so while there is no network.
   **Cancel** is different from a cut. The page's Y sends `SIGUSR1` to the
   running program (its pid is in the status file); it stops as a cut does,
   then removes `ZyperOS.next/` (or the system's `.zyperos-system/`, closed
   files and all) and writes `available` again for the same release, with
   what it takes from the network counted from nothing. Nothing is staged and
   the next Download starts whole. It is offered while the program downloads
   or checks its files, not once the update is `ready`, nor while a system is
   being written into its slot (`installing`); a Cancel that arrives then
   leaves the status as it is (`update/main.c`, `do_cancel`).
6. Every file again, read back off the card (the page cache dropped), against
   the signed list. A file that does not match is fetched again once, then
   the update is refused (`error`).
7. Writes the new folder's index (`.files`), syncs, then writes `.ready`
   with the version, and syncs again (`ready`).

**The switch** happens at the next start, before anything from the card runs:
`/etc/init.d/zyperos` calls `update/apply.sh` (in the image as
`/usr/lib/zyperos/update-apply.sh`) when there is work, a check of a few
files otherwise. It lives in the image because the card's folder is what it
swaps, `launch.sh` included. Every step is a rename, so a power cut at any
point leaves a state the next start finishes:

1. The launcher's own state in its folder (`.last`, `.playing`: where it was,
   what was playing) is copied into the new folder.
2. `ZyperOS.prev/` (the version before the last) goes, `ZyperOS/` becomes
   `ZyperOS.prev/`, `ZyperOS.next/` becomes `ZyperOS/`. `.card/` files are
   added to the card's root.
3. The new folder starts on trial (`ZyperOS/.trial`, a count of starts). The
   launcher deletes the file once its shelf has been up for 10 seconds. A
   version that reaches a third start without that goes back by itself to
   `ZyperOS.prev/`, and `update/result` says `failed <version>`.

**Roll Back** (one step) asks the next start to swap `ZyperOS/` and
`ZyperOS.prev/`, so a step forward is the same again. Refused when the
previous version is older than the image's own ZyperOS, which the init
script would copy straight back over it. On a card with two system slots
and a system in the other one, Roll Back goes to that system instead, and
the folder goes back with it only when it is that system's own (layer 2,
"A system update").

What it costs: the download is the changed files only (a launcher-only
release is a few MB; a release that changes cores, more). The card holds up
to three folders for a moment (running, staged, previous), about 200 MB each
today; at rest, two. Downtime is one restart, about 10 seconds. The check
of the staged folder reads it all back: about 10 to 20 seconds on the Pixel 2
for the cores, shown as "Checking files".

### The release flow

- plastron's `scripts/release.sh` (`make release-pixel2`) packs the image's
  own ZyperOS folder with `tools/update-pack.py`: the pack and the unsigned
  list. The container never sees the key.
- ZyperOS's `tools/release.sh` signs the list on the Mac
  (`tools/update-key.sh sign`), adds both files to `SHA256SUMS` and the draft
  release. `--publish` refuses without the key. The tag's workflow adds the
  installers and publishes, as before.
- A test release is any folder with the two files: `.userdata/pixel2/update/
  source` on the card, a URL on its first line (and `cacert <file>` on a
  second for a server with its own certificate), points the device at it. The
  signature is checked all the same, so a test release needs a list signed by
  a key the image trusts.

### Channels

MENU > Update Channel (DESIGN.md 11.17), asked for on the Discord
(2026-11-30): **Stable**, as it ships, or **Test**, release candidates too.
The launcher keeps it in the device's settings (`update_channel`, in
`.userdata`, which an update leaves alone) and passes it to every check and
download it starts (`--channel stable|test`).

- **Stable** is what was there before: the list at
  `releases/latest/download/`, which GitHub never points at a pre-release.
- **Test** also reads GitHub's release list,
  `api.github.com/repos/tarikbc/ZyperOS/releases?per_page=30` (the newest 30,
  through the same libcurl and `cacert.pem`, with GitHub's
  `Accept: application/vnd.github+json`), and takes the newest **release
  candidate**: a published pre-release tagged `v<a.b.c>-rc.<n>` whose files
  include this device's `ZyperOS-<id>-update.txt`. Drafts (which GitHub
  shows only to its writers anyway), test cards (`test/v...`), kits
  (`-kit.<n>`), the cores releases and a candidate without System Update's
  files are passed by. When that candidate is newer than the newest stable
  release, the check reads its lists from its own release,
  `releases/download/v<version>/`; otherwise from `latest`, as on Stable.
  Either way the list is checked as every list is: the signature against
  the image's keys, the device, the kind, newer than `ZyperOS/VERSION`, and
  `min-system`. A card with slots looks for the candidate's system list the
  same way. `update/channel.c` reads the JSON (tag, draft, pre-release, the
  files' names; nothing else).
- Why the release list and not a small index file published with each
  release: an index has no fixed address to live at. `latest` never is a
  candidate, so the newest candidate's index cannot be found there, and a
  fixed release or the site would need a file rewritten at every candidate,
  by hand or by a workflow, and kept in step. The list is GitHub's own record
  of what is published, with its pre-release and draft flags, and the
  installer reads the same list already (installer/src-tauri/src/release.rs).
  It costs one request of about 0.5 MB a look on Test only, inside GitHub's
  60 an hour for an address without a token (the launcher looks at most
  once in 5 minutes by itself).
- No list (no network to the API, the hourly limit, an answer cut short):
  Test offers the latest stable release when it is newer than the one
  installed, and the log says why. Test never offers less than Stable. With
  no list and no newer stable release the look failed (`error`, the reason
  in the status), never `uptodate`: a candidate may be out, and the page
  offers Try Again. A 403 from the API (its hourly limit) once made the
  first looks say "up to date" while a candidate was out.
- The version compare takes a suffix's numbers as numbers (semver's rule):
  `1.1.1-rc.10` is after `1.1.1-rc.9`, before `1.1.1`.
- **Back to Stable** steps nothing back. On a candidate newer than the newest
  stable release, the check says `uptodate` (with the stable release's
  version), and the page says Stable updates come again with the first
  stable release newer than it. What Test brought and is not in yet goes:
  the program keeps the channel of the last look (`update/channel` in the
  state folder), and the first check or download on Stable after Test
  deletes a candidate staged in `ZyperOS.next/` or `.zyperos-system/`, and a
  candidate's system waiting in the other slot (bootstate: the running slot
  next, the other slot's version `-`). A change of channel either way drops
  the lists the last look kept, so a download looks again first.
- That look waits while a download runs, and a restart can come before it.
  So Stable also refuses a test build (a version with a suffix) where it
  would go in, not only at the next look. The launcher keeps a copy of the
  setting in the state folder, `update/update_channel` (`stable` or `test`),
  written at once (synced, then renamed) when the setting changes, and at a
  start when it is not the same; the boot switch cannot read the settings
  database, and a running download cannot wait for the next look. On
  `stable` the program refuses a test build when a download starts, before
  it writes the staged folder's `.ready`, and before bootstate names the
  other slot's new system; what it staged goes. And `update/apply.sh`
  removes a ready test build in `ZyperOS.next/` at the next start instead of
  switching to it, unless it is the image's own folder (a new system's first
  start stages that one, and it goes with its system). No copy (a card
  folder from before the channel) changes nothing.
- The status file says `channel test` on Test, and the program's log says
  which candidate it took and why it took none. About ZyperOS shows an
  Update Channel row while it is Test.
- Over the USB cable the computer's files are what there is: the channel
  picks only among a GitHub-shaped source's releases, but Stable still
  installs no test build from the cable. The File Transfer page follows the
  channel: `/api/update` says it (`"channel": "test"`), and on Test the page
  reads the same release list and takes the newest candidate by the same
  rule, when it is newer than the latest release.

Each release candidate needs its own System Update files for this, as a
release has them: `tools/release.sh --rc` (docs/releases/README.md).

### Checks

`make check-update` (in `make check`): two fake releases packed and signed
with a throwaway key, a fake card, and every path above, from `file://`
sources. On the device, `zyperos-update check|download|rollback|status` runs
over SSH too.

## Over the USB cable

For a handheld on the USB cable, which has no internet of its own, through
the File Transfer page's Settings (DESIGN.md 11.15, my pick in the File
Transfer 2 lab, 2026-11-06: "Download, then drop"). The computer only carries
the files: nothing it sends is trusted without the signature and the hashes.

**What a web page can get from GitHub** (checked 2026-11-06): the release
list, `api.github.com/repos/tarikbc/ZyperOS/releases/latest`, answers a page
(`Access-Control-Allow-Origin: *`); the release's files do not.
`github.com/.../releases/download/...` and the host it sends to,
`release-assets.githubusercontent.com`, send no CORS header, so the browser
keeps their bytes from any page; the asset API's redirect goes to the same
host. So:

1. The page asks the handheld what it has (`GET /api/update`: whether updates
   work here and why not, the device, `ZyperOS/VERSION`, the system's version,
   whether the card has two system slots, and what the update program is
   doing, and its Update Channel), and GitHub which release is newest: on
   Test, the newest release candidate from the release list when it is newer
   (Channels, above).
2. When it is newer, the page names the files this handheld needs - the list
   and the pack, and on a card with slots the system's list and pack when the
   release has them - with a link for each that downloads it to the computer
   (an attachment, so the page stays). One click a file: a browser ignores a
   link's `download` on another site and opens it as a page in the tab, so
   links the page clicked itself all at once cancelled one another, and only
   the last file came.
3. They are dropped on the page, or chosen. A browser's "name (1).zpk" for a
   second copy is taken as the name; a file with another name is refused.
4. The page checks the card's room and sends them (`PUT
   /api/update/file?name=...`, a `.part` renamed when whole). The launcher
   takes only this device's release names and keeps them in
   `.userdata/<device>/update/cable/`.
5. `POST /api/update/check`, then `POST /api/update/install`: the launcher
   runs `zyperos-update check` and `download` with `--source
   file://.../cable/`, the same program and the same checks as over Wi-Fi -
   the list's signature against the image's keys, the device, the version,
   every file's SHA-256 - and the page shows the program's own count until
   it says `ready`.
6. "Restart the handheld" (`POST /api/update/restart`): the launcher answers,
   closes File Transfer and restarts as System Update's Restart does; the
   image's switch installs it.

The files in `cable/` go when File Transfer closes, or at the next start,
whenever the update program is not at work. An image with no release key
(every image until the first key) takes no update this way either: `GET
/api/update` says `"on": false` and why, and the page says updates through
the computer are off and to use the ZyperOS Installer.

A fully automatic button (the page getting the files itself) would need the
release flow to copy the update's files to a host that answers a page, such
as ZyperOS's web page, then on GitHub Pages (about 0.5 GB a release on a
1 GB site); the lab showed it, and it was not picked.

`tools/portal-check.py` (`make check-portal`) sends a release's files through
the page to a stand-in for the launcher (`tools/portal-serve.c update=on`),
and `make check-update` installs from a `cable/` folder with the program.

## Over Flash Drive

For a handheld with no network at all and no browser at hand: Flash Drive
makes the card's ZYPEROS the computer's, so ZyperOS Installer puts the
update on it itself. The installer is a program, not a page, so GitHub's
files are no problem for it. As over the cable, the computer only carries
the files: nothing it puts there is trusted without the signature and the
hashes.

1. As Flash Drive starts, the launcher writes `.zyperos-handheld` at the
   card's root: the device, `ZyperOS/VERSION`, the system's version, whether
   the card has two system slots, the Update Channel, and whether updates
   work here (`updates on`, or `updates off no-program|no-system|no-key`).
   It is all the installer reads of the handheld. The launcher's next start
   removes it.
2. ZyperOS Installer lists the Flash Drive with that handheld's version and
   channel, and offers one thing for it: **Update over Flash Drive**. It
   never writes an image there (installer/README.md).
3. It picks the release the handheld's own update program would pick
   (Channels, above): on Stable the newest release, on Test the newest
   release candidate with this device's list when it is newer. It downloads
   that release's SHA256SUMS once and checks each file against it: the
   folder's list and pack, and on a card with slots the system's list and
   pack when that system is newer than the handheld's. A list must name its
   pack with the size and SHA-256 the release gives it. A system's closed
   files (the Brick's and the Smart Pro's) come from where its list says they
   are published, each checked against the list, into `closed/`.
4. Before any pack downloads it checks the room: the packs, the closed
   files, the copy the update program makes of the folder, and the program's
   own 32 MB margin. A release that needs a newer system than the handheld's
   with no system to bring is refused there too: only a card reader's Update
   writes a system then.
5. Everything goes in `.userdata/<device>/update/drive.new/`, renamed to
   `drive/` once every file is whole, so a copy cut short is never taken for
   a whole one (the next start removes a `drive.new/` left behind). The
   installer writes nothing else on the card and asks no password. Then it
   ejects the Flash Drive. It trusts the card's folders no more than its
   files: the volume must be a mount point (a drive's root on Windows), and
   every folder from there to `drive/`, `closed/` too, must be a plain folder
   under it, never a link. A card formatted with links (ext4, APFS, HFS+)
   could otherwise send what is removed and written to the computer's own
   folders; such a card is refused before anything is written.
6. The eject ends Flash Drive and ZyperOS starts again. With a folder in
   `drive/` it looks at once, with no network: `zyperos-update check` and
   `download` take `drive/` as their source when none is named (a `--source`
   given, the cable's, goes first), with the same checks as every source.
   Zyper says it once ("ZyperOS 1.2.0 is on the card"), and
   MENU > System Update offers **A Install**, then **A Restart Now** as over
   Wi-Fi.
7. Once the update program has used the folder (installed, or the release
   the handheld has), or refused it (a list or a pack changed on the
   computer), it removes it, under its own lock. A refused folder leaves
   `drive-refused`, and the page says once that it was not installed. One cut
   short (the battery, a restart) stays for the next try.

`make check-update` installs from a `drive/` folder with the program (also
cut short, refused, and with a cable source named);
`tools/sysupdate-check.c` holds the page's words; the installer's
`drive.rs` tests what it writes and what it refuses (`cargo test` in
installer/src-tauri).

## Layer 2: the system image (two slots)

**Approved by me on 2026-11-05** in the system image lab
(System Update's layer 2): two full root slots, the
layout on new installs only, the bootloader through the installer only.
Built and tested in QEMU and on the Pixel 2 (`docs/device-test-ab.md`).
**512 MB slots since 2026-11-06**: the root with ZyperOS's payload
(ScummVM, OpenBOR, J2ME, the Saturn core) reached 302 MB in LZ4, past the
first 256 MB. plastron's `post-image-slots.sh` stops a build whose root
does not fit, before genimage, and says how full the slot is on every
build.

### The card

| Area | Where | Size |
|---|---|---|
| Rockchip loader | raw, sector 64 to 16 MB | 16 MB, single (not a slot) |
| p1 `PX2BOOT`, FAT | 16 MB | 64 MB: `boot.scr`, `bootstate.txt`, `a/Image`, `a/<dtb>`, and `b/` once a system update has written it |
| p2 root A, squashfs | 80 MB (sector 163840) | 512 MB |
| p4 root B, squashfs | 592 MB (sector 1212416) | 512 MB, empty on a new card |
| p3 games, exFAT | 1104 MB (sector 2260992) to the end | made at first boot, after root B |

- genimage writes root B third, and plastron's
  `board/zyperos/post-image-slots.sh` moves it to the table's fourth entry,
  so the games partition stays partition 3 everywhere (`datapart`, the
  installer, every script). `datapart` starts it after the last system
  partition, on a 4 MB boundary, with `sfdisk -N 3`.
- The two slots take 1 GB, 768 MB more than the single 256 MB root before
  them (2.4% of a 32 GB card).
- A card keeps the slot size it was laid out with: making the slots bigger
  moves the games partition, which only a fresh install does. So a system
  whose root is bigger than this card's slot is refused by `check` before
  anything is fetched (state `too-big`), and the page says a fresh install
  with the installer is the way. The installer's Update refuses an image
  whose root A is not where and how big the card's is, and says the same.

### Existing cards: new installs only

Moving to this layout moves the games partition on, which a device cannot
do to itself. A card with the old layout (one 256 MB root) keeps it: layer 1
works on it as before, and the update program sees no partition 4 and never
offers a system update. With the 512 MB slots, its root A is too small for
the image's, so the installer's Update refuses it as well and a fresh
install is what moves it on (installer `plan_update`; its tests hold both
layouts). The same goes for a card laid out with the first 256 MB slots.

### Boot

`boot.scr` is built from the board's `boot-prelude.cmd` (the root device,
the device tree's file, the kernel's arguments) and the shared
`board/zyperos/boot-slots.cmd`. It reads `/bootstate.txt` (`slot`, `trial`,
`try`, `fell`, and `a`/`b`, each slot's system version). On `trial=1` it
adds one to `try` and writes the file back with `fatwrite`; when that
makes `try=3` (two trial starts went unconfirmed) it boots the other slot
instead and records `fell=<slot>`. A normal start only
reads. It boots `/<slot>/Image` with `root=<card>2` or `<card>4` and tells
the kernel `zyperos.slot=` and `zyperos.trial=`. A card without
`bootstate.txt` boots slot a.

The launcher, ten seconds after it starts (the same moment it takes a new
ZyperOS folder off trial), runs `zyperos-update confirm` when the kernel
says `zyperos.slot=`: a system on trial is kept (`trial=0`), and a system
U-Boot gave up on is written to `update/result` (`failed <version>`) for the
page, and its slot's version becomes `-`: it holds no system Roll Back may
go to. Either way the status from before the restart (a "ready") goes, so
the page looks again.

### A system update

- A second signed list per release, `ZyperOS-pixel2-system.txt` (`kind
  system`, layer 1's format), with its pack `ZyperOS-v<ver>-pixel2-system.zpk`:
  `root.squashfs`, `boot/Image`, `boot/<dtb>`, and on the Pixel 2
  `boot/lz4/Image` (below). plastron's `release.sh` packs them; ZyperOS's
  `release.sh` signs the list with the same key. A list whose `kind` is not
  the one asked for is refused.
- **The kernel's form.** The Pixel 2's pack carries the kernel twice: plain
  as `boot/Image`, and LZ4-compressed as `boot/lz4/Image` (its flavor's
  `SYSTEM_BOOT_LZ4`). The slot gets one of them, always under the name
  `Image`, which the boot script loads; U-Boot's `booti` tells the two by
  their first bytes. The LZ4 one goes in only where the running U-Boot says
  in the device tree it gives the kernel that it unpacks LZ4 at speed,
  `/chosen/zyperos,fast-lz4` (plastron's `board/px2/u-boot` patches 0007 and
  0008): there U-Boot's part of the start is 0.17 s shorter, the kernel
  read in 0.35 s instead of 0.63. A U-Boot from before unpacks LZ4 too, but
  slower than it reads the plain kernel, and System Update never writes the
  loader, so a card whose loader came before 1.1.1 keeps the plain kernel
  until the ZyperOS Installer updates it (the installer's update writes the
  loader too). A pack without `boot/lz4/Image` gives the plain one
  everywhere, and a zyperos-update from before skips `boot/`'s folders.
- `check` on a card with slots looks at the system's list first: a newer
  system is offered as "System and ZyperOS", since the image carries its own
  ZyperOS folder. A release with no system list, or none newer, leaves the
  folder's check to say what there is.
- `download` stages the files in `.zyperos-system/` on the games
  partition with layer 1's code (ranges, resume, every file checked). Before
  it writes, bootstate gives the other slot's version as `-` and names the
  running slot to start next (a Roll Back waiting for a restart is off), and
  `ZyperOS.prev` goes if it is the folder of the system being overwritten:
  a cut write leaves nothing to roll back to there. Then it writes the root
  over the other slot's partition and reads it back off the card, copies
  the kernel (in its form) and device tree into the other slot's folder on
  p1, and sets `slot=<other> trial=1 try=0` and that slot's version. The
  running slot is never written. A staged system whose install stopped is
  offered again, and Download installs it without fetching.
- At the new system's first start, the image's init puts its newer ZyperOS
  folder in through layer 1's switch (staged, `ZyperOS.prev` kept, on
  trial), not by copying over the card's: a system that falls back gets the
  folder that went with it back too.
- **Roll Back** on a card with slots goes to the system in the other slot
  (`rollback`: `slot=<other>`). The older image's start never puts its own
  ZyperOS over a newer one, so the folder is decided here, and the status
  says which (`rollback-folder`):
  - `back`: `ZyperOS.prev` is that system's own folder (its `VERSION` is the
    system's version: the one its first start switched out). It goes back
    with it: `update/rollback`, which that system's first start swaps in.
  - `stays`: there is none (an update took the folder alone in between, as
    an updater too old to read a system's list does), and the running
    folder runs on that system: its `MIN-SYSTEM` is not newer. The page
    says the folder stays.
  - `refused`: neither, or a folder with no `MIN-SYSTEM`. The restart would
    leave a launcher on a system it does not run on, so there is no Roll
    Back: the page offers none (the check says `refused`), and a `rollback`
    asked for anyway changes nothing and says why (`state no-rollback`,
    `ZyperOS 0.2.0 needs system 0.2.0 or newer, and slot a holds 0.1.0`).

  The step is done once the system it went to runs: a status `rollback`
  with `kind system` is about the system, not the folder.
- The loader is never written over the air.

### Closed files

The TrimUI Brick's system (and the Smart Pro's, the same system) links to
closed files it never carries: Imagination's GPU driver and firmware and
XRadio's Wi-Fi and Bluetooth firmware, in `closed/` on the boot partition,
the player's own copy (ZyperOS's spec, section 7). The ZyperOS Installer
puts them there. A system that needs other bytes (TrimUI's own
`fw_xr829.bin`) would stop at "This card is missing the Brick's
graphics and Wi-Fi files" after a System Update that did not bring them, so
System Update brings them.

- **One list.** plastron's `board/brick/closed-files.txt` names each file:
  its package, its path in the package's folder, its SHA-256, its name on
  the card, and where it is published. The packages check against it and
  write the image's lists from it (`/usr/share/zyperos/closed/*.list`: size,
  name, sum and URL a line), which `init.d/brick` checks the card against at
  every start, each file by its size only: reading all their bytes costs boot
  time. Their sums are read only when the Wi-Fi radio did not come up: the
  Wi-Fi script (`init.d/wpa_supplicant`) then says in `zyperos.log` which of
  the XR829's files is whole, damaged or missing, and how to put it back
  (Update card in the installer, or a System Update to a newer system, below).
  `make brick-fetch` reads the same file, and `make check-brick-closed` holds
  them all to it. The installer reads the image's own lists, out of its system
  partition, so a card always gets the files the system it writes needs,
  whatever release the installer came with.
- **Its name is its bytes.** A file's name on the card is its SHA-256's
  first 16 digits, a dash and its own name (`f702cd028538830b-fw_xr829.bin`).
  A file whose bytes change is a new name beside the old one, never written
  over it: the system in each slot finds its own, so a system on trial that
  falls back, and Roll Back, still start.
- **The list carries them.** plastron's `release.sh` gives
  `tools/update-pack.py --closed` the image's own lists, and the system's
  list gets a `closed` line for each file (format 2), signed with the rest.
  The files themselves are never in a release or on ZyperOS's servers: the
  URL is where they are published (Creality's Sonic Pad SDK and Knulli's
  copy of TrimUI's firmware, on GitHub, at pinned commits). Each is at
  most 64 MiB: the largest, the Smart Pro S's ARM GPU library, is 47 MiB.
- **Before the switch.** `zyperos-update`, about to install a system, looks
  at each closed file in `closed/`: one that is not there with its size and
  sum is taken from the source folder's own `closed/` when the source is a
  folder (`file://`, as over Flash Drive, where ZyperOS Installer put them),
  else downloaded from its URL (https only, the folder's `cacert.pem`),
  into the staging's `.closed/` and checked. Then each goes into `closed/`
  as `<name>.new`, checked as it is copied, renamed and read back off the
  card, the boot partition's room counted with the slot's kernel. Only then
  is the other slot written. A file that cannot be had stops the update
  (`stopped`: Download, or Wi-Fi coming back, goes on from there); one whose
  size or sum is not the list's stops it (`error`). Either way nothing of
  the slots has changed, and the running system goes on as it was.
- **What goes.** Once bootstate says the other slot holds no system (the
  step before it is written), the files in `closed/` that neither the
  running system's lists nor the new list name go: they were the other
  slot's system's. Without the running system's lists at hand nothing goes.
- **What it costs.** The first such update on a card the installer filled
  before names were sums downloads all 13 files once (about 6.2 MB), and
  the boot partition holds both sets (about 12.4 MB of its 64 MB) until the
  next system update. After that, only a file whose bytes change downloads.
- **Not over the cable.** A handheld on the USB cable has no internet, so a
  system that needs a closed file the card lacks stops at that file
  (`stopped`) there. Wi-Fi, or the installer's Update, finishes it.

**What it costs** (Pixel 2, measured 2026-11-06 with a 302 MB LZ4 root): a
download of about 280 MB (gzip gains little on LZ4; about a minute on the
USB cable), written to the other slot while the device keeps running (about
30 s of card writes, read back); downtime is one restart (about 10 s); no
space beyond the layout's own slots, plus the staging (about 300 MB) during
the download. A bad system goes back by itself: after two starts that do not
confirm, the third boots the other slot.

### Testing

`make check-update` covers the system path on the Mac with files standing in
for the partitions, and its closed files (a list of the running system's in
`ZYPEROS_UPDATE_CLOSED_LISTS`, the files published as `file://`) (`ZYPEROS_UPDATE_PART2/PART4`), a folder for the boot
partition (`ZYPEROS_UPDATE_BOOT`) and a file for `/proc/cmdline`
(`ZYPEROS_UPDATE_CMDLINE`). In QEMU, a test of the A/B switch needs
`tools/qemu-run.sh start --uboot` (or `ZYPEROS_QEMU_UBOOT=1` in the
environment of a script that starts the VM): the VM then boots through U-Boot
(plastron's `scripts/build-qemu-uboot.sh`, `make qemu`, `-bios u-boot.bin`)
and runs the real `boot.scr` and its slots. Without it QEMU starts slot A's
kernel itself, much faster but with no slot switch to test ([qemu.md](qemu.md),
"How it boots").
