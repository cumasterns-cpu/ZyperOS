// The R36S's board, picked on the page: which panel its card drives, or
// which clone board it is.
//
// R36S units come with different panels, and no firmware found tells which
// one a unit has (ZyperOS's docs/devices/r36s.md, "Picking a panel on the
// card"). The card's boot partition (R36SBOOT) holds an overlay for each
// known panel, overlays/panel-NAME.dtbo, and the line zy_panel=NAME in its
// r36s-boot.txt picks one (plastron's board/r36s/boot-prelude.cmd). With no
// line the card drives panel 4. A clone board, its buttons and power wired
// otherwise, boots the card's clone device tree with its own overlay,
// overlays/clone-ID.dtbo, which the line zy_clone=ID picks. A handheld the
// R36S's card runs beside it whose panels are the R36S's (the R36H) is named
// by its own line, zy_handheld=ID, which the system wears as its profile. A
// board with parts of its own (the Powkiddy RGB20S's motor) takes a third
// line, zy_board=ID, its overlay overlays/board-ID.dtbo. So does a genuine
// R36S whose owner added a rumble motor, which the player ticks on the page
// beside the board (MOTOR): zy_board=motor.
// The player picks the name printed on the board, under the back cover, as
// dArkOSen-R36S has them pick it, and the installer writes the lines for
// that board into the image's boot partition on its way to the card, in
// memory as the Brick's closed files go (closed.rs): no card is mounted. The
// writer then reads the whole card back and compares it, those lines
// included.

use serde::Serialize;
use std::io::{self, Cursor, Read, Seek, SeekFrom, Write};

/// The file the boot script reads, at the boot partition's top
pub const BOOT_TXT: &str = "r36s-boot.txt";

/// The panels the card has an overlay for (plastron's
/// board/r36s/overlays/README says where each comes from): the only values
/// zy_panel= is ever given here. "plus" is the R36S Plus's 720x720 panel,
/// which also tells the system it runs on a Plus (boot-prelude.cmd); "rgb20s"
/// the Powkiddy RGB20S's, which names that one the same way
pub const PANELS: [&str; 8] = ["0", "1", "2", "3", "4", "4v22", "plus", "rgb20s"];

/// The clone boards the card has an overlay for (plastron's
/// board/r36s/overlays/README, and its scripts/r36s-clone-check.py's
/// BOARDS): the only values zy_clone= is ever given here. None of them is
/// one of PANELS, so a value says which line it goes on.
pub const CLONES: [&str; 13] = [
    "v1p3a", "v1p8a", "v2p1", "v2p1a", "v3p3", "v3pa", "g80p8", "g80p9", "eep1", "k36p1", "k36p4", "ultrav1",
    "ultrav2",
];

/// The handhelds a board's zy_handheld= line names (boot-prelude.cmd): each
/// one config/handhelds lists as carried by the R36S's image, and whose
/// boards' panels are the R36S's, so no panel tells it apart (the R36S
/// Plus's own panel names it). The only values zy_handheld= is given here.
pub const HANDHELDS: [&str; 1] = ["r36h"];

/// The genuine boards' own parts a board's zy_board= line names: each one's
/// overlay, overlays/board-ID.dtbo (plastron's board/r36s/overlays/), laid on
/// the tree after the panel's (boot-slots.cmd): the Powkiddy RGB20S's motor
/// on GPIO0_B7, the R36S's OTG 5 V switch, and the R36XX's power for its own
/// Wi-Fi chip; and a motor its owner added to a genuine R36S on the line the
/// RGB20S has its own (MOTOR). The only values zy_board= is given here.
pub const BOARD_PARTS: [&str; 3] = ["rgb20s", "r36xx", "motor"];

/// A rumble motor the owner added to a genuine R36S, on GPIO0_B7 as the
/// Powkiddy RGB20S has its own (plastron's board/r36s/overlays/
/// board-motor.dts): what zy_board= names when the player ticks it on the
/// page. Without that line the motor runs from the start, the line being
/// the OTG port's 5 V switch on the R36S's tree.
pub const MOTOR: &str = "motor";

/// A board picked with the motor ticked: the page sends the board's id and
/// this after it (pick)
pub const WITH_MOTOR: &str = "+motor";

/// The card's own panel when r36s-boot.txt names none (boot-prelude.cmd's
/// zy_panel_default): the page's "Not sure", checked against the card's
/// boot script in the tests
#[cfg_attr(not(test), allow(dead_code))]
pub const DEFAULT_PANEL: &str = "4";

#[derive(Serialize, Clone, Copy, Debug, PartialEq)]
pub struct Board {
    /// The page's value for it
    pub id: &'static str,
    /// What the page shows: the name printed on the board
    pub name: &'static str,
    /// Where the page lists it: "common" (first), "other", "clone" for a
    /// clone board, or "panel" for a panel picked by its own name
    pub group: &'static str,
    /// The zy_panel= value it gets, or None for the card's own default,
    /// with nothing written, and for a clone board
    pub panel: Option<&'static str>,
    /// A clone board's zy_clone= value (one of CLONES)
    #[serde(skip_serializing_if = "Option::is_none")]
    pub clone: Option<&'static str>,
    /// A clone board that dArkOSRE's list marks tested with dArkOS, by a
    /// tester of its own: its stock tree, which the overlay is made from,
    /// runs on that board
    #[serde(skip_serializing_if = "is_false")]
    pub tested: bool,
    /// The handheld its zy_handheld= line names (one of HANDHELDS): a
    /// board of a handheld the R36S's card runs beside it on the R36S's
    /// panels (the R36H's), None for the rest
    #[serde(skip_serializing_if = "Option::is_none")]
    pub handheld: Option<&'static str>,
    /// The board's own parts its zy_board= line names (one of BOARD_PARTS),
    /// None for the rest
    #[serde(skip_serializing_if = "Option::is_none")]
    pub parts: Option<&'static str>,
}

fn is_false(b: &bool) -> bool {
    !*b
}

const fn board(id: &'static str, name: &'static str, group: &'static str, panel: &'static str) -> Board {
    Board { id, name, group, panel: Some(panel), clone: None, tested: false, handheld: None, parts: None }
}

/// A board of a handheld the R36S's card runs beside it: its panel, and the
/// handheld its zy_handheld= line names
const fn carried(id: &'static str, name: &'static str, panel: &'static str, handheld: &'static str) -> Board {
    Board { id, name, group: "common", panel: Some(panel), clone: None, tested: false, handheld: Some(handheld), parts: None }
}

/// A board with parts of its own the tree leaves out: its panel, and the
/// parts its zy_board= line names (the R36XX's Wi-Fi power; the RGB20S's
/// motor, whose panel names the handheld, boot-prelude.cmd)
const fn own_parts(id: &'static str, name: &'static str, group: &'static str, panel: &'static str, parts: &'static str) -> Board {
    Board { id, name, group, panel: Some(panel), clone: None, tested: false, handheld: None, parts: Some(parts) }
}

const fn clone(id: &'static str, name: &'static str, tested: bool) -> Board {
    Board { id, name, group: "clone", panel: None, clone: Some(id), tested, handheld: None, parts: None }
}

/// The default: nothing written, so the card drives DEFAULT_PANEL, panel 4
pub const NOT_SURE: &str = "not-sure";

/// The boards, in the page's order: the default first, then the most common
/// boards (V12, V21, V22, V30), the rest, the clone boards, and each panel
/// by its own name.
///
/// Each board's panel is the overlay whose init sequence its stock device
/// tree has, command by command (the waits aside): its panel-init-sequence
/// as plastron/scripts/r36s-panel.py reads it, against the I lines of
/// plastron's board/r36s/overlays/panel-*.dts. The trees are dArkOSen-R36S's
/// (https://github.com/djparentx/dArkOSen-R36S at
/// 28f5427f7ae953ee6e813618705baf569fef0f27, boot/dtb/r36s/<board>/
/// rk3326-r36s-linux.dtb, rk3326-r36h-linux.dtb for the HL-R36H), its
/// "r36s" variant in boot/dtb/r36_devices.ini: the genuine boards. Read as
/// data, nothing copied from them. R36S-Plus-V20 is the R36S Plus, the
/// R36S's board with a 720x720 panel, whose own overlay (panel-plus, made
/// from arkos4clone's stock tree for it) also names the handheld on the
/// kernel's line, so the system lays out its square screen (boot-prelude.cmd).
/// HL-R36H-V20 and V21 are the R36H, the R36S's board in a landscape case
/// with no FN key, on the R36S's panels 4 and 4v22: its line zy_handheld=r36h
/// names it. Left out: its other handhelds (HL-R40PRO-MAX, HL-R45H, HL-R46H,
/// HL-R50H, HL-R50S).
///
/// The Powkiddy RGB20S is the R36S's board design with a panel of its own
/// and a rumble motor on the line the R36S's OTG port's 5 V switch is on: its
/// panel (panel-rgb20s, made from its own device tree) also names the
/// handheld, and its board's parts (board-rgb20s) give that line to the
/// motor. Both are needed: on the R36S's tree alone its motor runs from the
/// start.
///
/// The clone boards are its variant "clone" in the same file: the six
/// printed R36S-V12 2023-08-18, as the genuine V12 is (dArkOS calls them
/// Variant 1 to 3), and the G80C-MB and G80CA-MB, whose stock trees give the
/// same overlay for each of their two panels. Each clone board's overlay is
/// made from its stock tree (plastron's scripts/r36s-panel.py --clone).
/// Tested: as dArkOSRE's list marks them (southoz/dArkOSRE-R36 at
/// 3f372c85aa53a26b265c3dc0c2661ec0fae5faf0, README.md, "Supported Systems":
/// "completed" with a tester), with dArkOS; none has run ZyperOS yet. Left
/// out for now: its G80D-MB, GR36S-MB, R36 MAX and R36S-V20 2025-05-18
/// clones, and its variant "soysauce".
///
/// And two handhelds on the same clone board, from their own stock trees
/// (their vendors', rk3326-evb-lp3-v12-linux.dtb): the K36, one row for each
/// of its two panels (its Panel 1 trees, plain, "V2" and "2TF", give the
/// same overlay), and the R36 Ultra, one row for each of its two stock trees
/// (the same 720x720 panel at 50 and 45 MHz).
pub const BOARDS: [Board; 34] = [
    Board { id: NOT_SURE, name: "Not sure", group: "common", panel: None, clone: None, tested: false, handheld: None, parts: None },
    // R36S-V12 2023-08-18 Panel 4: panel 4, as on Sylver's unit, the board
    // ZyperOS's R36S card was first started on (docs/devices/r36s.md)
    board("v12-panel4", "R36S-V12 · panel 4", "common", "4"),
    // R36S-V12 2023-08-18 Panel 0: panel 0, the ST7703
    board("v12-panel0", "R36S-V12 · panel 0", "common", "0"),
    // R36S-V21 2024-12-18 2503, 2529, 2544, 2550, 2551, 2552, 2602 and 2604:
    // panel 4v22 (8 of its 10 trees)
    board("v21", "R36S-V21", "common", "4v22"),
    // R36S-V21 2024-12-18 2537 and 2547: panel 4
    board("v21-2537", "R36S-V21 2537 or 2547", "common", "4"),
    // R36S-V22 2024-12-18, and its 2534, 2535, 2545 and 2548: panel 4v22
    board("v22", "R36S-V22", "common", "4v22"),
    // R36S-V30 2025-18-11 2603: panel 4v22
    board("v30", "R36S-V30", "common", "4v22"),
    // R36S Plus-V20 2025-03-18 (2551): the R36S Plus, its 720x720 ST7703
    // panel the same in dArkOSen-R36S's, dArkOSRE-R36's and arkos4clone's
    // trees for it
    board("plus-v20", "R36S Plus-V20", "common", "plus"),
    // The Powkiddy RGB20S: its own panel, which names it, and its motor
    own_parts("rgb20s", "Powkiddy RGB20S", "common", "rgb20s", "rgb20s"),
    // HL-R36H-V20 2024-05-18: the R36H, panel 4 (its tree is R36S-V21
    // 2537's but for its name and its battery)
    carried("hl-r36h-v20", "HL-R36H-V20", "4", "r36h"),
    // HL-R36H-V21 2024-11-18: the R36H, panel 4v22 (its tree is R36S-V21
    // 2544's but for its name and one line of the BSP charger's)
    carried("hl-r36h-v21", "HL-R36H-V21", "4v22", "r36h"),
    // R36S-Y02 2024-12-18: none exactly. Panel 0 is the nearest: the same
    // ST7703 commands and timings, with two values of its own (B6, its VCOM,
    // 82 82 for 7F 7F; and C1's power settings)
    board("y02", "R36S-Y02", "other", "0"),
    // R36XX-V21 2024-12-18: panel 4v22, and its board's parts, the power
    // for its own Wi-Fi chip (an RTL8188ETV), which its tree leaves off
    own_parts("r36xx-v21", "R36XX-V21", "other", "4v22", "r36xx"),
    // RK3326-D3: panel 4
    board("rk3326-d3", "RK3326-D3", "other", "4"),
    // The clone boards, by dArkOSen-R36S's names for them (boot/dtb/clone/)
    clone("v1p3a", "R36S-V12 Variant 1 · Panel 3 A", false),
    clone("v1p8a", "R36S-V12 Variant 1 · Panel 8 A", false),
    // Tested by jawblade662
    clone("v2p1", "R36S-V12 Variant 2 · Panel 1", true),
    clone("v2p1a", "R36S-V12 Variant 2 · Panel 1 A", false),
    // Tested by dnmnhat
    clone("v3p3", "R36S-V12 Variant 3 · Panel 3", true),
    // Tested by southoz
    clone("v3pa", "R36S-V12 Variant 3 · Panel A", true),
    // G80CA-MB V1.2-20250422 and 20250423 and V1.3-20251212 Panel 8 tested
    // (by southoz, 66dude and Robadel), G80C-MB V1.1-20250319 Panel 8 not
    clone("g80p8", "G80C-MB or G80CA-MB · Panel 8", true),
    clone("g80p9", "G80C-MB or G80CA-MB · Panel 9", false),
    // An R36S-V12 clone on the K36's board, Panel 1, its right stick the
    // other way round from the K36's (the board comes both ways)
    clone("eep1", "R36S-V12 EE clone · Panel 1", false),
    clone("k36p1", "K36 · Panel 1", false),
    clone("k36p4", "K36 · Panel 4", false),
    clone("ultrav1", "R36 Ultra · V1", false),
    clone("ultrav2", "R36 Ultra · V2", false),
    // Each overlay by its own name, for a player who knows the panel, or is
    // trying them in r36s-boot.txt's order (0, 4v22, 2, 3, 1). Where each
    // one's init sequence comes from: overlays/README (lcdyk0517/arkos4clone
    // at 94d5431f, boot/dArkOS/consoles/)
    board("panel-0", "Panel 0", "panel", "0"),
    board("panel-1", "Panel 1", "panel", "1"),
    board("panel-2", "Panel 2", "panel", "2"),
    board("panel-3", "Panel 3", "panel", "3"),
    board("panel-4", "Panel 4", "panel", "4"),
    board("panel-4v22", "Panel 4v22", "panel", "4v22"),
    board("panel-plus", "Panel Plus (720x720)", "panel", "plus"),
];

/// A board by the page's value for it
pub fn find(id: &str) -> Option<&'static Board> {
    BOARDS.iter().find(|b| b.id == id)
}

/// Whether a board can take an added motor (MOTOR): a genuine board on the
/// R36S's own tree with no zy_board= line of its own and no handheld named,
/// Not sure included. Not a clone board (another tree, other pins), the
/// RGB20S (its motor is its own) or the R36XX (its line powers its Wi-Fi),
/// nor the R36H (another case, not tried).
pub fn motor_fits(b: &Board) -> bool {
    b.clone.is_none() && b.parts.is_none() && b.handheld.is_none()
}

/// What the page sends for a board: its id, or its id and WITH_MOTOR when
/// the player ticked the motor on a board that can take one (motor_fits).
/// The board, and whether the motor goes; None for anything else.
pub fn pick(value: &str) -> Option<(&'static Board, bool)> {
    match value.strip_suffix(WITH_MOTOR) {
        Some(id) => find(id).filter(|b| motor_fits(b)).map(|b| (b, true)),
        None => find(value).map(|b| (b, false)),
    }
}

/// Whether a value is one a write may put in r36s-boot.txt: a panel the
/// card has an overlay for, or a clone board's
pub fn known(value: &str) -> bool {
    PANELS.contains(&value) || CLONES.contains(&value)
}

/// Whether `board` (what the page sends, pick) is one a write puts lines in
/// r36s-boot.txt for: a board with a panel or a clone board's, or any board
/// with the motor ticked (Not sure alone writes nothing)
pub fn writes(board: &str) -> bool {
    pick(board).is_some_and(|(b, motor)| motor || b.panel.is_some() || b.clone.is_some())
}

/// The line a value goes on: zy_clone for a clone board's, zy_panel for a
/// panel's
fn key_of(value: &str) -> &'static str {
    if CLONES.contains(&value) {
        "zy_clone"
    } else {
        "zy_panel"
    }
}

/// Whether a line sets `key`: KEY= at its start, not after a #
fn sets(line: &str, key: &str) -> bool {
    line.trim_start().strip_prefix(key).is_some_and(|r| r.starts_with('='))
}

/// The value r36s-boot.txt gives `key`, as U-Boot's env import reads it: the
/// last KEY= line not commented out, or None
fn value_in<'a>(text: &'a str, key: &str) -> Option<&'a str> {
    text.lines()
        .rfind(|l| sets(l, key))
        .map(|l| l.trim_start()[key.len() + 1..].trim())
}

/// The panel r36s-boot.txt picks: its last zy_panel= line, or None
pub fn panel_in(text: &str) -> Option<&str> {
    value_in(text, "zy_panel")
}

/// The clone board r36s-boot.txt picks: its last zy_clone= line, or None
pub fn clone_in(text: &str) -> Option<&str> {
    value_in(text, "zy_clone")
}

/// The handheld r36s-boot.txt names: its last zy_handheld= line, or None
pub fn handheld_in(text: &str) -> Option<&str> {
    value_in(text, "zy_handheld")
}

/// The board's parts r36s-boot.txt names: its last zy_board= line, or None
pub fn parts_in(text: &str) -> Option<&str> {
    value_in(text, "zy_board")
}

/// `text` with its lines setting any of `out` taken out, and, with a value,
/// `key`=value put after the commented-out example of its line (#key=),
/// where its help says to set it, or at its end. Everything else as it was,
/// the file's own line ends kept.
fn with_line(text: &str, out_keys: &[&str], key: &str, value: Option<&str>) -> String {
    let example = format!("#{key}=");
    let mut out = String::with_capacity(text.len() + 32);
    let mut placed = value.is_none();
    for line in text.split_inclusive('\n') {
        let bare = line.trim_end_matches(['\n', '\r']);
        if out_keys.iter().any(|k| sets(bare, k)) {
            continue;
        }
        out.push_str(line);
        if let (false, Some(value)) = (placed, value) {
            if bare.trim_start().starts_with(&example) {
                if !line.ends_with('\n') {
                    out.push('\n');
                }
                let end = if line.ends_with("\r\n") { "\r\n" } else { "\n" };
                out.push_str(&format!("{key}={value}{end}"));
                placed = true;
            }
        }
    }
    if let (false, Some(value)) = (placed, value) {
        if !out.is_empty() && !out.ends_with('\n') {
            out.push('\n');
        }
        out.push_str(&format!("{key}={value}\n"));
    }
    out
}

/// r36s-boot.txt picking `value`, a panel or a clone board: its own
/// zy_panel= and zy_clone= lines taken out (a board is one or the other),
/// and one with `value` put after the commented-out example of its line
/// (#zy_panel= or #zy_clone=), where its help says to set it, or at its end.
/// Everything else as it was, the file's own line ends kept.
pub fn with_board(text: &str, value: &str) -> String {
    with_line(text, &["zy_panel", "zy_clone"], key_of(value), Some(value))
}

/// r36s-boot.txt naming `handheld` (one of HANDHELDS), or none: its own
/// zy_handheld= lines taken out, so a card made again for another board
/// names no handheld, and with one, its line put after the commented-out
/// example (#zy_handheld=), or at its end
pub fn with_handheld(text: &str, handheld: Option<&str>) -> String {
    with_line(text, &["zy_handheld"], "zy_handheld", handheld)
}

/// r36s-boot.txt naming the board's own `parts` (one of BOARD_PARTS), or
/// none: its own zy_board= lines taken out, so a card made again for
/// another board names none, and with some, its line put after the
/// commented-out example (#zy_board=), or at its end
pub fn with_parts(text: &str, parts: Option<&str>) -> String {
    with_line(text, &["zy_board"], "zy_board", parts)
}

fn fat(e: impl std::fmt::Display) -> String {
    format!("Reading the image's boot partition: {e}")
}

/// r36s-boot.txt from a boot partition's FAT (its whole bytes; fatfs opens
/// only what it may write, so a copy)
pub fn boot_txt(boot: &[u8]) -> Result<String, String> {
    let mut disk = Cursor::new(boot.to_vec());
    let fs = fatfs::FileSystem::new(&mut disk, fatfs::FsOptions::new()).map_err(fat)?;
    let mut file = fs
        .root_dir()
        .open_file(BOOT_TXT)
        .map_err(|_| format!("This image's boot partition has no {BOOT_TXT}: it isn't the R36S's. Nothing was written."))?;
    let mut text = String::new();
    file.read_to_string(&mut text).map_err(fat)?;
    Ok(text)
}

/// A boot partition's FAT (its whole bytes) with r36s-boot.txt picking
/// `board`'s lines (one of BOARDS that writes: its panel or its clone
/// board, the handheld it names or none, and its parts or none), then read
/// back from the FAT written: refused, with nothing written, when the image has no overlay
/// for it (an image older than the clone boards has none of theirs), no
/// r36s-boot.txt, or the file doesn't read back as written.
pub fn into_boot(boot: Vec<u8>, board: &str) -> Result<Vec<u8>, String> {
    let (b, motor) = pick(board).filter(|_| writes(board)).ok_or_else(|| format!("There is no board {board}. Nothing was written."))?;
    // Its panel or clone board; none for Not sure with the motor ticked,
    // whose card keeps its own panel and gets the motor's line alone
    let value = b.panel.or(b.clone);
    let parts = b.parts.or(motor.then_some(MOTOR));
    if value.is_some_and(|v| !known(v))
        || b.handheld.is_some_and(|h| !HANDHELDS.contains(&h))
        || parts.is_some_and(|p| !BOARD_PARTS.contains(&p))
    {
        return Err(format!("There is no panel {}. Nothing was written.", value.unwrap_or(board)));
    }
    let clone = value.is_some_and(|v| CLONES.contains(&v));
    let overlay = value.map(|v| if clone {
        (format!("overlays/clone-{v}.dtbo"), "this clone board")
    } else {
        (format!("overlays/panel-{v}.dtbo"), "this panel")
    });
    let text = boot_txt(&boot)?;
    let text = match value {
        Some(v) => with_board(&text, v),
        None => text,
    };
    let want = with_parts(&with_handheld(&text, b.handheld), parts);
    let mut disk = Cursor::new(boot);
    {
        let fs = fatfs::FileSystem::new(&mut disk, fatfs::FsOptions::new()).map_err(fat)?;
        {
            let root = fs.root_dir();
            if let Some((overlay, what)) = &overlay {
                root.open_file(overlay)
                    .map_err(|_| format!("This image has no {overlay} for {what}. Nothing was written."))?;
            }
            if let Some(p) = parts {
                let parts = format!("overlays/board-{p}.dtbo");
                root.open_file(&parts)
                    .map_err(|_| format!("This image has no {parts} for this board. Nothing was written."))?;
            }
            let put = |e: io::Error| format!("Putting the board in {BOOT_TXT}: {e}");
            let mut file = root.open_file(BOOT_TXT).map_err(put)?;
            file.seek(SeekFrom::Start(0)).map_err(put)?;
            file.truncate().map_err(put)?;
            file.write_all(want.as_bytes()).map_err(put)?;
            file.flush().map_err(put)?;
        }
        fs.unmount().map_err(|e| format!("Finishing the boot partition: {e}"))?;
    }
    let boot = disk.into_inner();
    // Read back from the FAT just written, before it goes on the card
    let back = boot_txt(&boot)?;
    let picked = if clone { clone_in(&back) } else { panel_in(&back) };
    if back != want || value.is_some_and(|v| picked != Some(v)) || handheld_in(&back) != b.handheld || parts_in(&back) != parts {
        return Err(format!("{BOOT_TXT} didn't read back as written. Nothing was written."));
    }
    Ok(boot)
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;

    /// The card's own r36s-boot.txt, as plastron's build puts it on R36SBOOT
    const CARDS: &str = include_str!("../../../plastron/buildroot/board/r36s/r36s-boot.txt");

    /// The Android app's boards (installer-data.json) are these, in this
    /// order, with the same panels, clone boards and boot file
    #[test]
    fn the_android_app_has_the_same_boards() {
        let data = crate::cards::installer_data();
        let r = &data["r36s"];
        assert_eq!(r["boot_txt"], BOOT_TXT);
        assert_eq!(r["default_panel"], DEFAULT_PANEL);
        assert_eq!(r["panels"], serde_json::json!(PANELS));
        assert_eq!(r["clones"], serde_json::json!(CLONES));
        assert_eq!(r["handhelds"], serde_json::json!(HANDHELDS));
        assert_eq!(r["board_parts"], serde_json::json!(BOARD_PARTS));
        assert_eq!(r["boards"], serde_json::to_value(BOARDS.iter().map(|b| serde_json::json!({
            "id": b.id, "name": b.name, "group": b.group, "panel": b.panel, "clone": b.clone, "tested": b.tested,
            "handheld": b.handheld, "parts": b.parts,
        })).collect::<Vec<_>>()).unwrap());
    }

    #[test]
    fn each_board_has_a_panel_the_card_has() {
        let mut ids = std::collections::HashSet::new();
        for b in BOARDS {
            assert!(ids.insert(b.id), "{} twice", b.id);
            assert!(matches!(b.group, "common" | "other" | "clone" | "panel"), "{}", b.id);
            if let Some(p) = b.panel {
                assert!(PANELS.contains(&p), "{}: panel {p}", b.id);
            }
            // A clone board writes its own id, never a panel; only a clone
            // board is marked tested
            assert_eq!(b.group == "clone", b.clone.is_some(), "{}", b.id);
            if let Some(c) = b.clone {
                assert!(CLONES.contains(&c) && b.panel.is_none() && c == b.id, "{}", b.id);
            }
            assert!(!b.tested || b.clone.is_some(), "{}", b.id);
        }
        // Every clone board the card has an overlay for can be picked, once
        for c in CLONES {
            assert_eq!(BOARDS.iter().filter(|b| b.clone == Some(c)).count(), 1, "clone {c}");
            assert!(!PANELS.contains(&c), "{c} is a panel's name too");
        }
        // The default first, and it is the card's own
        assert_eq!(BOARDS[0].id, NOT_SURE);
        assert_eq!(BOARDS[0].panel, None);
        // The common boards before the rest, and the panels last
        let groups: Vec<&str> = BOARDS.iter().map(|b| b.group).collect();
        let mut sorted = groups.clone();
        sorted.sort_by_key(|g| ["common", "other", "clone", "panel"].iter().position(|x| x == g));
        assert_eq!(groups, sorted);
        // Every overlay the card has can be picked by its name, but the
        // panel of a board with parts of its own that its panel names (the
        // RGB20S's): its board's row picks both, as by its name alone a
        // unit's motor would run from the start, and another board would
        // wear the RGB20S's profile
        for p in PANELS {
            let mut on = BOARDS.iter().filter(|b| b.group != "panel" && b.panel == Some(p));
            let owned = on.clone().next().is_some() && on.all(|b| b.parts.is_some() && b.handheld.is_none());
            assert_ne!(owned, BOARDS.iter().any(|b| b.group == "panel" && b.panel == Some(p)), "panel {p}");
        }
        // And every overlay the build puts on the card is one of PANELS
        let cfg = include_str!("../../../plastron/buildroot/board/r36s/genimage.cfg");
        let built: Vec<&str> = cfg
            .split("file overlays/panel-")
            .skip(1)
            .map(|s| s.split(".dtbo").next().unwrap())
            .collect();
        assert_eq!(built, PANELS.to_vec());
        // And every clone board's, CLONES in the same order
        let built: Vec<&str> = cfg
            .split("file overlays/clone-")
            .skip(1)
            .map(|s| s.split(".dtbo").next().unwrap())
            .collect();
        assert_eq!(built, CLONES.to_vec());
        // The card's default is panel 4, as boot-prelude.cmd says (line by
        // line: a Windows checkout ends its lines with CRLF)
        let prelude = include_str!("../../../plastron/buildroot/board/r36s/boot-prelude.cmd");
        let want = format!("setenv zy_panel_default {DEFAULT_PANEL}");
        assert!(prelude.lines().any(|l| l.trim_end() == want));
        // And it boots a zy_clone= board's overlay, on the clone tree
        let lines: Vec<&str> = prelude.lines().map(str::trim_end).collect();
        let at = lines.iter().position(|l| *l == "if test -n \"${zy_clone}\"; then").expect("zy_clone");
        assert_eq!(lines[at + 1], "\tsetenv zy_dtb rk3326-gameconsole-r36s-clone-zyperos.dtb");
        assert_eq!(lines[at + 2], "\tsetenv zy_overlay overlays/clone-${zy_clone}.dtbo");
        // A card's zy_handheld= is kept; with none, the Plus's panel names
        // the handheld; a clone board, last, never keeps one; and the tail
        // makes the kernel's word from it, whichever handheld it is
        let at = lines.iter().position(|l| *l == "\tif test \"${zy_panel}\" = \"plus\"; then").expect("zy_panel=plus");
        assert_eq!(lines[at - 1], "if test -z \"${zy_handheld}\"; then");
        assert_eq!(lines[at + 1], "\t\tsetenv zy_handheld r36splus");
        let clone = lines.iter().position(|l| *l == "if test -n \"${zy_clone}\"; then").unwrap();
        assert!(clone > at && lines[clone..].iter().take_while(|l| **l != "fi").any(|l| *l == "\tsetenv zy_handheld"));
        let tail = include_str!("../../../plastron/buildroot/board/r36s/boot-slots.cmd");
        let word = "if test -n \"${zy_handheld}\"; then setenv zy_handheld_arg zyperos.handheld=${zy_handheld}; fi";
        assert!(tail.lines().any(|l| l.trim_end() == word));
        assert!(tail.lines().any(|l| l.starts_with("setenv bootargs ") && l.contains(" ${zy_handheld_arg}")));
    }

    #[test]
    fn maps_the_boards_as_their_stock_trees_say() {
        let panel = |id: &str| find(id).unwrap().panel;
        assert_eq!(panel(NOT_SURE), None);
        assert_eq!(panel("v12-panel4"), Some("4"));
        assert_eq!(panel("v12-panel0"), Some("0"));
        assert_eq!(panel("v21"), Some("4v22"));
        assert_eq!(panel("v21-2537"), Some("4"));
        assert_eq!(panel("v22"), Some("4v22"));
        assert_eq!(panel("v30"), Some("4v22"));
        assert_eq!(panel("plus-v20"), Some("plus"));
        assert_eq!(panel("rgb20s"), Some("rgb20s"));
        assert_eq!(panel("hl-r36h-v20"), Some("4"));
        assert_eq!(panel("hl-r36h-v21"), Some("4v22"));
        assert_eq!(panel("y02"), Some("0"));
        assert_eq!(panel("r36xx-v21"), Some("4v22"));
        assert_eq!(panel("rk3326-d3"), Some("4"));
        assert_eq!(panel("panel-1"), Some("1"));
        assert_eq!(panel("panel-4v22"), Some("4v22"));
        assert!(find("g80ca").is_none() && find("").is_none());
        let clone = |id: &str| find(id).unwrap().clone;
        assert_eq!(clone("v2p1"), Some("v2p1"));
        assert_eq!(clone("g80p8"), Some("g80p8"));
        assert_eq!(find("v2p1").unwrap().panel, None);
        // dArkOSRE's list: V2 Panel 1, V3 Panel 3 and Panel A, G80CA Panel 8
        let tested: Vec<&str> = BOARDS.iter().filter(|b| b.tested).map(|b| b.id).collect();
        assert_eq!(tested, ["v2p1", "v3p3", "v3pa", "g80p8"]);
    }

    /// The page's demo (a plain browser, no app) lists the same boards
    #[test]
    fn the_pages_demo_has_the_same_boards() {
        let js = include_str!("../../ui/app.js");
        let start = js.find("/* r36s-boards */").expect("the demo's boards") + "/* r36s-boards */".len();
        let end = js.find("/* /r36s-boards */").expect("their end");
        let demo: serde_json::Value = serde_json::from_str(&js[start..end]).unwrap();
        assert_eq!(demo, serde_json::to_value(&BOARDS[..]).unwrap());
    }

    #[test]
    fn writes_the_panel_where_the_help_says() {
        assert_eq!(panel_in(CARDS), None, "the card as built picks none");
        let text = with_board(CARDS, "4v22");
        assert_eq!(panel_in(&text), Some("4v22"));
        // One line more, right under the example, and nothing else changed
        let lines: Vec<&str> = text.lines().collect();
        let at = lines.iter().position(|l| *l == "#zy_panel=0").unwrap();
        assert_eq!(lines[at + 1], "zy_panel=4v22");
        let mut without = lines.clone();
        without.remove(at + 1);
        assert_eq!(without, CARDS.lines().collect::<Vec<_>>());
        // Picked again: the line replaced, never two
        let again = with_board(&text, "0");
        assert_eq!(panel_in(&again), Some("0"));
        assert_eq!(again.matches("\nzy_panel=").count(), 1);
        assert_eq!(again, with_board(CARDS, "0"));
    }

    #[test]
    fn writes_a_clone_board_where_the_help_says() {
        assert_eq!(clone_in(CARDS), None, "the card as built picks none");
        let text = with_board(CARDS, "v3pa");
        assert_eq!((clone_in(&text), panel_in(&text)), (Some("v3pa"), None));
        let lines: Vec<&str> = text.lines().collect();
        let at = lines.iter().position(|l| l.starts_with("#zy_clone=")).unwrap();
        assert_eq!(lines[at + 1], "zy_clone=v3pa");
        let mut without = lines.clone();
        without.remove(at + 1);
        assert_eq!(without, CARDS.lines().collect::<Vec<_>>());
        // A board is a panel or a clone: picking one takes the other out
        let panel = with_board(&text, "4");
        assert_eq!((clone_in(&panel), panel_in(&panel)), (None, Some("4")));
        assert_eq!(panel, with_board(CARDS, "4"));
        let back = with_board(&panel, "g80p9");
        assert_eq!((clone_in(&back), panel_in(&back)), (Some("g80p9"), None));
        assert_eq!(back, with_board(CARDS, "g80p9"));
        // Not fooled by a longer key, nor by a comment
        assert_eq!(clone_in("zy_clones=v2p1\n#zy_clone=v2p1\n"), None);
        assert_eq!(with_board("zy_clone=v1p3a\nzy_panel=0\n", "v2p1"), "zy_clone=v2p1\n");
    }

    #[test]
    fn writes_the_panel_in_any_file() {
        assert_eq!(with_board("", "2"), "zy_panel=2\n");
        assert_eq!(with_board("zy_dtb=x.dtb", "2"), "zy_dtb=x.dtb\nzy_panel=2\n");
        assert_eq!(with_board("zy_panel=1\nzy_audio=SPK\n", "3"), "zy_audio=SPK\nzy_panel=3\n");
        assert_eq!(with_board("# a\r\n#zy_panel=0\r\nzy_panel=1\r\n", "4"), "# a\r\n#zy_panel=0\r\nzy_panel=4\r\n");
        assert_eq!(with_board("#zy_panel=0", "4"), "#zy_panel=0\nzy_panel=4\n");
        assert_eq!(panel_in("zy_panel=1\n  zy_panel=4v22 \n#zy_panel=0\n"), Some("4v22"), "the last one, as env import");
        assert_eq!(panel_in("#zy_panel=1\n # zy_panel=2\n"), None);
    }

    /// A FAT boot partition as the R36S's image has it: r36s-boot.txt at the
    /// top and the panels' overlays in overlays/, and the clone boards' when
    /// `clones` (an image older than them has none)
    pub(crate) fn r36s_boot(panels: &[&str]) -> Vec<u8> {
        r36s_boot_with(panels, &CLONES)
    }

    pub(crate) fn r36s_boot_with(panels: &[&str], clones: &[&str]) -> Vec<u8> {
        let mut disk = Cursor::new(vec![0u8; 8 << 20]);
        fatfs::format_volume(&mut disk, fatfs::FormatVolumeOptions::new().volume_label(*b"R36SBOOT   ")).unwrap();
        {
            let fs = fatfs::FileSystem::new(&mut disk, fatfs::FsOptions::new()).unwrap();
            let root = fs.root_dir();
            root.create_file(BOOT_TXT).unwrap().write_all(CARDS.as_bytes()).unwrap();
            let dir = root.create_dir("overlays").unwrap();
            for p in panels {
                dir.create_file(&format!("panel-{p}.dtbo")).unwrap().write_all(p.as_bytes()).unwrap();
            }
            for c in clones {
                dir.create_file(&format!("clone-{c}.dtbo")).unwrap().write_all(c.as_bytes()).unwrap();
            }
            for p in BOARD_PARTS {
                dir.create_file(&format!("board-{p}.dtbo")).unwrap().write_all(p.as_bytes()).unwrap();
            }
            root.create_file("boot.scr").unwrap().write_all(b"script").unwrap();
        }
        disk.into_inner()
    }

    #[test]
    fn writes_the_panel_into_the_boot_partition_and_reads_it_back() {
        let boot = r36s_boot(&PANELS);
        let size = boot.len();
        let out = into_boot(boot, "v21").unwrap();
        assert_eq!(out.len(), size, "the partition keeps its size");
        let text = boot_txt(&out).unwrap();
        assert_eq!(text, with_board(CARDS, "4v22"));
        assert_eq!(panel_in(&text), Some("4v22"));
        // The rest of the partition as it was
        let fs = fatfs::FileSystem::new(Cursor::new(out.clone()), fatfs::FsOptions::new()).unwrap();
        let mut s = String::new();
        fs.root_dir().open_file("boot.scr").unwrap().read_to_string(&mut s).unwrap();
        assert_eq!(s, "script");
        s.clear();
        fs.root_dir().open_file("overlays/panel-4v22.dtbo").unwrap().read_to_string(&mut s).unwrap();
        assert_eq!(s, "4v22");
        // Picked again over a card image that has one already: still one line
        drop(fs);
        let twice = into_boot(out, "v12-panel0").unwrap();
        assert_eq!(boot_txt(&twice).unwrap(), with_board(CARDS, "0"));
    }

    /// The write's own path (install::write_here): the image's boot
    /// partition read out, the panel put in, and the image as the writer
    /// reads it, twice (writing, then comparing the card), with the new
    /// boot partition in place and the rest the image's own
    #[test]
    fn the_image_goes_on_the_card_with_the_panel() {
        let boot = r36s_boot(&PANELS);
        let mut image = vec![0u8; (1 << 20) + boot.len() + (1 << 20)];
        let e = 446;
        image[e + 4] = 0x0C;
        image[e + 8..e + 12].copy_from_slice(&2048u32.to_le_bytes());
        image[e + 12..e + 16].copy_from_slice(&((boot.len() / 512) as u32).to_le_bytes());
        image[510] = 0x55;
        image[511] = 0xAA;
        image[1 << 20..(1 << 20) + boot.len()].copy_from_slice(&boot);
        let tail = image.len() - 512;
        image[tail..].copy_from_slice(&[0xA5; 512]);
        let img = image.clone();
        let open = move || Ok(Box::new(Cursor::new(img.clone())) as Box<dyn Read + Send>);
        let (at, part) = crate::closed::boot_of(&open).unwrap();
        assert_eq!((at, part.len()), (1 << 20, boot.len()));
        let part = std::sync::Arc::new(into_boot(part, "v21").unwrap());
        let read = || {
            let mut v = Vec::new();
            crate::closed::Overlay::new(Cursor::new(image.clone()), at, part.clone()).read_to_end(&mut v).unwrap();
            v
        };
        let written = read();
        assert_eq!(written, read(), "the check reads what the write wrote");
        assert_eq!(written[..1 << 20], image[..1 << 20]);
        assert_eq!(written[(1 << 20) + boot.len()..], image[(1 << 20) + boot.len()..]);
        let on_card = boot_txt(&written[1 << 20..(1 << 20) + boot.len()]).unwrap();
        assert_eq!(panel_in(&on_card), Some("4v22"));
        let dir = std::env::temp_dir().join(format!("zyperos-r36s-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("written.img"), &written).unwrap();
        assert_eq!(crate::image::device_of(&dir.join("written.img")).unwrap(), Some(crate::cards::dev("r36s")));
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn writes_a_clone_board_into_the_boot_partition_and_reads_it_back() {
        let out = into_boot(r36s_boot(&PANELS), "v2p1").unwrap();
        let text = boot_txt(&out).unwrap();
        assert_eq!(text, with_board(CARDS, "v2p1"));
        assert_eq!((clone_in(&text), panel_in(&text)), (Some("v2p1"), None));
        // Picked again as a panel: the clone's line gone
        let again = into_boot(out, "panel-0").unwrap();
        assert_eq!(boot_txt(&again).unwrap(), with_board(CARDS, "0"));
    }

    #[test]
    fn refuses_a_panel_the_image_has_no_overlay_for() {
        let e = into_boot(r36s_boot(&["0", "4"]), "v22").unwrap_err();
        assert!(e.contains("overlays/panel-4v22.dtbo"), "{e}");
        let e = into_boot(r36s_boot(&PANELS), "panel-5").unwrap_err();
        assert!(e.contains("no board panel-5"), "{e}");
        // Not sure writes nothing: no write for it at all
        let e = into_boot(r36s_boot(&PANELS), NOT_SURE).unwrap_err();
        assert!(e.contains("no board not-sure"), "{e}");
        // A clone board on an image older than the clone boards
        let e = into_boot(r36s_boot_with(&PANELS, &[]), "v2p1").unwrap_err();
        assert!(e.contains("overlays/clone-v2p1.dtbo"), "{e}");
        // A boot partition that isn't the R36S's
        let mut disk = Cursor::new(vec![0u8; 8 << 20]);
        fatfs::format_volume(&mut disk, fatfs::FormatVolumeOptions::new()).unwrap();
        let e = into_boot(disk.into_inner(), "panel-4").unwrap_err();
        assert!(e.contains("no r36s-boot.txt"), "{e}");
    }
    #[test]
    fn names_the_r36h_on_its_boards_and_on_no_other() {
        // Each board's handheld is one the card's line may name; the R36H's
        // two boards name it, in the most common, on the R36S's panels
        for b in BOARDS {
            if let Some(h) = b.handheld {
                assert!(HANDHELDS.contains(&h), "{}: {h}", b.id);
                assert_eq!(b.group, "common", "{}", b.id);
                assert!(b.clone.is_none(), "{}", b.id);
            }
        }
        let named: Vec<(&str, Option<&str>)> =
            BOARDS.iter().filter(|b| b.handheld.is_some()).map(|b| (b.id, b.panel)).collect();
        assert_eq!(named, [("hl-r36h-v20", Some("4")), ("hl-r36h-v21", Some("4v22"))]);
        // Each one config/handhelds lists as carried by the R36S's image, and
        // its card shows the line, # on, where the help says
        let handhelds = include_str!("../../../config/handhelds");
        for h in HANDHELDS {
            assert!(
                handhelds.lines().any(|l| l.split('#').next().unwrap().split_whitespace().collect::<Vec<_>>() == [h, "r36s"]),
                "{h} is no handheld the R36S's image carries"
            );
            assert!(CARDS.lines().any(|l| l.trim_end() == format!("#zy_handheld={h}")), "r36s-boot.txt shows {h}'s line");
        }
        assert_eq!(handheld_in(CARDS), None, "the card as built names none");
    }

    #[test]
    fn writes_the_r36h_and_takes_it_out_for_another_board() {
        let out = into_boot(r36s_boot(&PANELS), "hl-r36h-v21").unwrap();
        let text = boot_txt(&out).unwrap();
        assert_eq!((panel_in(&text), handheld_in(&text)), (Some("4v22"), Some("r36h")));
        // Each line under its own example, and nothing else changed
        let lines: Vec<&str> = text.lines().collect();
        let at = lines.iter().position(|l| *l == "#zy_handheld=r36h").unwrap();
        assert_eq!(lines[at + 1], "zy_handheld=r36h");
        assert_eq!(text, with_handheld(&with_board(CARDS, "4v22"), Some("r36h")));
        let mut without = lines.clone();
        without.remove(at + 1);
        // By lines, as the other boards' tests: a Windows checkout's card has
        // CRLF line ends, which with_board keeps
        assert_eq!(without, with_board(CARDS, "4v22").lines().collect::<Vec<_>>());
        // The V20's panel 4
        let v20 = boot_txt(&into_boot(r36s_boot(&PANELS), "hl-r36h-v20").unwrap()).unwrap();
        assert_eq!((panel_in(&v20), handheld_in(&v20)), (Some("4"), Some("r36h")));
        // A card made again for another board names no handheld: an R36S,
        // a clone board, a panel by its name
        for other in ["v21", "v2p1", "panel-4", "plus-v20"] {
            let again = boot_txt(&into_boot(out.clone(), other).unwrap()).unwrap();
            assert_eq!(handheld_in(&again), None, "{other}");
            assert!(!again.lines().any(|l| l.starts_with("zy_handheld=")), "{other}");
        }
        // And for the R36H again: one line, never two
        let twice = boot_txt(&into_boot(out, "hl-r36h-v20").unwrap()).unwrap();
        assert_eq!(twice.matches("\nzy_handheld=").count(), 1);
        assert_eq!(twice, v20);
        // In any file: a line of its own at the end, and taken out again
        assert_eq!(with_handheld("zy_panel=4\n", Some("r36h")), "zy_panel=4\nzy_handheld=r36h\n");
        assert_eq!(with_handheld("zy_handheld=r36h\nzy_panel=4\n", None), "zy_panel=4\n");
        assert_eq!(handheld_in("#zy_handheld=r36h\n zy_handhelds=x\n"), None);
    }

    #[test]
    fn writes_the_rgb20s_with_its_parts_and_takes_them_out_for_another_board() {
        // The RGB20S's and the R36XX's rows name parts of their own; the
        // RGB20S's panel names the handheld, so no zy_handheld= line
        let parts: Vec<(&str, Option<&str>, Option<&str>)> =
            BOARDS.iter().filter(|b| b.parts.is_some()).map(|b| (b.id, b.panel, b.parts)).collect();
        assert_eq!(parts, [("rgb20s", Some("rgb20s"), Some("rgb20s")), ("r36xx-v21", Some("4v22"), Some("r36xx"))]);
        assert_eq!(find("rgb20s").unwrap().handheld, None);
        // Each one the card has an overlay for, and shows the line of, # on
        let cfg = include_str!("../../../plastron/buildroot/board/r36s/genimage.cfg");
        for p in BOARD_PARTS {
            assert!(cfg.contains(&format!("file overlays/board-{p}.dtbo {{ image = \"board-{p}.dtbo\" }}")), "{p}");
            assert!(CARDS.lines().any(|l| l.trim_end() == format!("#zy_board={p}")), "r36s-boot.txt shows {p}'s line");
        }
        assert_eq!(parts_in(CARDS), None, "the card as built names none");
        // Its panel names it on the kernel's line (boot-prelude.cmd), read
        // by lines: a Windows checkout has CRLF line ends
        let prelude = include_str!("../../../plastron/buildroot/board/r36s/boot-prelude.cmd");
        let lines: Vec<&str> = prelude.lines().map(str::trim).collect();
        assert!(lines.windows(2).any(|w| w == ["if test \"${zy_panel}\" = \"rgb20s\"; then", "setenv zy_handheld rgb20s"]));
        let out = into_boot(r36s_boot(&PANELS), "rgb20s").unwrap();
        let text = boot_txt(&out).unwrap();
        assert_eq!((panel_in(&text), handheld_in(&text), parts_in(&text)), (Some("rgb20s"), None, Some("rgb20s")));
        assert_eq!(text, with_parts(&with_board(CARDS, "rgb20s"), Some("rgb20s")));
        // Each line after the first example of its own, and nothing else
        let lines: Vec<&str> = text.lines().collect();
        let at = lines.iter().position(|l| l.starts_with("#zy_board=")).unwrap();
        assert_eq!(lines[at + 1], "zy_board=rgb20s");
        assert_eq!(text.matches("\nzy_board=").count(), 1);
        // A card made again for another board names no parts
        for other in ["v21", "hl-r36h-v21", "v2p1", "panel-4", "plus-v20"] {
            let again = boot_txt(&into_boot(out.clone(), other).unwrap()).unwrap();
            assert_eq!(parts_in(&again), None, "{other}");
            assert!(!again.lines().any(|l| l.starts_with("zy_board=")), "{other}");
        }
        // And for the RGB20S again: one line, never two
        let twice = boot_txt(&into_boot(out, "rgb20s").unwrap()).unwrap();
        assert_eq!(twice, text);
        // An image with its panel and no overlay for its parts is refused
        let mut disk = Cursor::new(vec![0u8; 8 << 20]);
        fatfs::format_volume(&mut disk, fatfs::FormatVolumeOptions::new()).unwrap();
        {
            let fs = fatfs::FileSystem::new(&mut disk, fatfs::FsOptions::new()).unwrap();
            let root = fs.root_dir();
            root.create_file(BOOT_TXT).unwrap().write_all(CARDS.as_bytes()).unwrap();
            let dir = root.create_dir("overlays").unwrap();
            dir.create_file("panel-rgb20s.dtbo").unwrap().write_all(b"rgb20s").unwrap();
        }
        let e = into_boot(disk.into_inner(), "rgb20s").unwrap_err();
        assert!(e.contains("overlays/board-rgb20s.dtbo"), "{e}");
        // In any file: a line of its own at the end, and taken out again
        assert_eq!(with_parts("zy_panel=rgb20s\n", Some("rgb20s")), "zy_panel=rgb20s\nzy_board=rgb20s\n");
        assert_eq!(with_parts("zy_board=rgb20s\nzy_panel=4\n", None), "zy_panel=4\n");
        assert_eq!(parts_in("#zy_board=rgb20s\n zy_boards=x\n"), None);
    }

    /// A motor added to a genuine R36S (board-motor.dtbo, docs/devices/r36s.md,
    /// "An R36S with a motor added"): ticked beside a genuine board it puts
    /// zy_board=motor with the board's panel, beside Not sure alone; never
    /// on a board with a zy_board= line of its own, a clone board or the R36H
    #[test]
    fn writes_the_motor_ticked_on_a_genuine_board() {
        // The boards that take it: every genuine board on the R36S's own
        // tree with no parts of its own and no handheld named
        let fits: Vec<&str> = BOARDS.iter().filter(|b| motor_fits(b)).map(|b| b.id).collect();
        assert!(fits.contains(&NOT_SURE) && fits.contains(&"v22") && fits.contains(&"plus-v20"), "{fits:?}");
        for no in ["rgb20s", "r36xx-v21", "hl-r36h-v20", "hl-r36h-v21", "v2p1", "g80p8", "ultrav2"] {
            assert!(!fits.contains(&no), "{no}");
            assert_eq!(pick(&format!("{no}{WITH_MOTOR}")), None, "{no}");
            assert!(!writes(&format!("{no}{WITH_MOTOR}")), "{no}");
        }
        assert!(BOARD_PARTS.contains(&MOTOR));
        assert_eq!(pick("v22"), Some((find("v22").unwrap(), false)));
        assert_eq!(pick("v22+motor"), Some((find("v22").unwrap(), true)));
        assert_eq!(pick("v22+motor+motor"), None);
        assert!(writes("not-sure+motor") && !writes(NOT_SURE));
        // With a panel: its zy_panel= line and zy_board=motor after its example
        let out = into_boot(r36s_boot(&PANELS), "v22+motor").unwrap();
        let text = boot_txt(&out).unwrap();
        assert_eq!((panel_in(&text), clone_in(&text), handheld_in(&text), parts_in(&text)),
                   (Some("4v22"), None, None, Some(MOTOR)));
        assert_eq!(text, with_parts(&with_board(CARDS, "4v22"), Some(MOTOR)));
        assert_eq!(text.matches("\nzy_board=").count(), 1);
        // Not sure with the motor: the card keeps its own panel (no zy_panel=
        // line) and gets the motor's line alone
        let ns = boot_txt(&into_boot(r36s_boot(&PANELS), "not-sure+motor").unwrap()).unwrap();
        assert_eq!((panel_in(&ns), parts_in(&ns)), (None, Some(MOTOR)));
        assert_eq!(ns, with_parts(CARDS, Some(MOTOR)));
        // Made again without it: the line goes, so the card is as the board
        // alone writes it
        let again = boot_txt(&into_boot(out.clone(), "v22").unwrap()).unwrap();
        assert_eq!(parts_in(&again), None);
        assert_eq!(again, with_board(CARDS, "4v22"));
        // And with it again: one line, never two
        let twice = boot_txt(&into_boot(out, "v22+motor").unwrap()).unwrap();
        assert_eq!(twice, text);
        // An image older than the motor's overlay is refused, nothing written
        let mut disk = Cursor::new(vec![0u8; 8 << 20]);
        fatfs::format_volume(&mut disk, fatfs::FormatVolumeOptions::new()).unwrap();
        {
            let fs = fatfs::FileSystem::new(&mut disk, fatfs::FsOptions::new()).unwrap();
            let root = fs.root_dir();
            root.create_file(BOOT_TXT).unwrap().write_all(CARDS.as_bytes()).unwrap();
            let dir = root.create_dir("overlays").unwrap();
            dir.create_file("panel-4v22.dtbo").unwrap().write_all(b"4v22").unwrap();
        }
        let e = into_boot(disk.into_inner(), "v22+motor").unwrap_err();
        assert!(e.contains("overlays/board-motor.dtbo"), "{e}");
    }

    /// The R36XX's own Wi-Fi chip is powered only by its board's parts
    /// (board-r36xx.dtbo, docs/devices/r36s.md, "The R36XX"): its row
    /// writes them with its panel
    #[test]
    fn writes_the_r36xx_with_its_wifi_parts() {
        let b = find("r36xx-v21").unwrap();
        assert_eq!((b.group, b.panel, b.parts, b.handheld), ("other", Some("4v22"), Some("r36xx"), None));
        let text = boot_txt(&into_boot(r36s_boot(&PANELS), "r36xx-v21").unwrap()).unwrap();
        assert_eq!((panel_in(&text), parts_in(&text), handheld_in(&text)), (Some("4v22"), Some("r36xx"), None));
        let lines: Vec<&str> = text.lines().collect();
        let at = lines.iter().position(|l| *l == "#zy_board=r36xx").unwrap();
        assert_eq!(lines[at + 1], "zy_board=r36xx", "under its own example");
        // Another board over it takes the line out
        let v22 = boot_txt(&into_boot(into_boot(r36s_boot(&PANELS), "r36xx-v21").unwrap(), "v22").unwrap()).unwrap();
        assert_eq!((panel_in(&v22), parts_in(&v22)), (Some("4v22"), None));
    }
}
