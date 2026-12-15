// ZyperOS Installer's page: a few steps, one choice on each, Back and Next
// under them and the track at the top that says where the player is. The
// steps, in order (FLOW): the handheld (each one the newest release has a
// card image for, and an image file's own); the card (list_cards every two
// seconds, so a card put in or taken out shows by itself); what to do
// (update it, erase it and install, or add PICO-8 and PortMaster to a card
// that has started); the R36S's board; which ZyperOS (the latest release, or
// an image file on this computer); the extras (the player's own PICO-8, the
// Raspberry Pi zip they bought, which goes on this card only, and PortMaster
// for use without Wi-Fi, for a device that runs ports: PortMaster's own full
// installer onto a started card, which the handheld installs from with no
// network); and the review, which names the card and its size before
// anything is written, and for an erase has a box to tick. A step with
// nothing to ask for the choices made is skipped, never shown greyed
// (applies()); Next waits until the step on screen, and every one before it,
// is complete (problem()). Then the write with its progress ("progress" and
// "finished" events from the app), and how it ended. In the header, a chip
// when a newer installer is out, which on macOS and Windows updates the
// installer itself.
//
// Opened in a plain browser (no Tauri), it runs on made-up cards and a
// made-up write, to look at the design: demo() at the end.

"use strict";

const $ = (id) => document.getElementById(id);
const TAURI = window.__TAURI__ || null;
const invoke = TAURI ? TAURI.core.invoke : demo().invoke;
const listen = TAURI ? TAURI.event.listen : demo().listen;

// Every device the page knows, in its order: cards.rs's DEVICES, whose test
// the_page_has_the_same_devices holds this copy to it. Its name, its name in
// a sentence, whether its board is picked (boards), whether its system runs
// ports (ports: PortMaster's row), whether its images list closed files for
// the card (closed: the Brick's system's graphics and Wi-Fi files), the
// handheld whose card image it is written with (image: its own, or the one
// whose image carries it, the Brick's for the TrimUI Brick Pro, the R36S's for
// the Powkiddy RGB20S), and the line
// under its name (note). Which of them it offers is offered()'s
const DEVICES = /* devices */[
	{"id": "pixel2", "name": "GKD Pixel 2", "the": "the GKD Pixel 2", "boards": false, "ports": true, "closed": false, "image": "pixel2", "note": ""},
	{"id": "brick", "name": "TrimUI Brick", "the": "the TrimUI Brick", "boards": false, "ports": true, "closed": true, "image": "brick", "note": ""},
	{"id": "smartpro", "name": "TrimUI Smart Pro", "the": "the TrimUI Smart Pro", "boards": false, "ports": true, "closed": true, "image": "smartpro", "note": ""},
	{"id": "r36s", "name": "R36S", "the": "the R36S", "boards": true, "ports": true, "closed": false, "image": "r36s", "note": ""},
	{"id": "brickpro", "name": "TrimUI Brick Pro", "the": "the TrimUI Brick Pro", "boards": false, "ports": true, "closed": true, "image": "brick", "note": "TG4040 only"},
	{"id": "g350", "name": "BatleXP G350", "the": "the BatleXP G350", "boards": false, "ports": true, "closed": false, "image": "g350", "note": ""},
	{"id": "smartpros", "name": "TrimUI Smart Pro S", "the": "the TrimUI Smart Pro S", "boards": false, "ports": true, "closed": true, "image": "smartpros", "note": ""},
	{"id": "rgb20s", "name": "Powkiddy RGB20S", "the": "the Powkiddy RGB20S", "boards": false, "ports": true, "closed": false, "image": "r36s", "note": ""}
]/* /devices */;
const DEVICE = Object.fromEntries(DEVICES.map((d) => [d.id, d.name]));
const PORTS = Object.fromEntries(DEVICES.map((d) => [d.id, d.ports]));
const THE = Object.fromEntries(DEVICES.map((d) => [d.id, d.the]));
const BOARDS = Object.fromEntries(DEVICES.map((d) => [d.id, d.boards]));
const IMAGE_OF = Object.fromEntries(DEVICES.map((d) => [d.id, d.image]));
// A card with ZyperOS for `has` is one for handheld `d`: the same, or the one
// whose image carries `d` (a Brick Pro's card is the Brick's system with a
// line naming it)
const cardFor = (has, d) => has === d || has === IMAGE_OF[d];
// An image file is one for handheld `d`: its own, or one that carries it
// (its files for it are there: image.rs's carries)
const imageFor = (img, d) => img.device === d || (IMAGE_OF[d] === img.device && (img.carries || []).includes(d));
const CLOSED = Object.fromEntries(DEVICES.map((d) => [d.id, d.closed]));
// The devices this installer's own release carries (config/devices, which
// tools/release.sh builds an image of each for; cards.rs's test holds this
// copy to it). Every device stays in config/devices once it is there, so the
// newest release carries them too: they are released from the start, before
// GitHub answers and when it can't be reached, and the release only adds to
// them (a test kit's image of a device no release carries yet)
const CARRIED = /* carried-devices */["pixel2", "brick", "r36s", "smartpro", "g350", "smartpros"]/* /carried-devices */;
// The boards' groups, in the page's order (r36s.rs's BOARDS)
const BOARD_GROUPS = { common: "Most common", other: "Other boards", clone: "Clone boards", panel: "By panel" };
// Under the clone boards' heading: how to tell one, and what has run on them
const CLONE_HINT = "A board with one RAM chip at the top left, beside the Rockchip chip, is a clone, even one printed "
	+ "R36S-V12 (a genuine V12 has two). The names are dArkOS's. None has run ZyperOS yet.";
// The card's own panel, when no board is picked (r36s.rs's DEFAULT_PANEL)
const DEFAULT_PANEL = "4";
// A card this big is likely a drive, not a card: said on its row
const LARGE = 256e9;

// The home's systems, in the home's order (config/systems.cfg's sys lines:
// each one's tag and name), for the Systems step. The engines and apps, the
// ones with no console of their own, are the step's second group. Ports is
// there only for a device that runs ports
const SYSTEMS = /* systems */[
	{"tag": "A2600", "name": "Atari 2600"},
	{"tag": "GW", "name": "Game & Watch"},
	{"tag": "COLECO", "name": "ColecoVision"},
	{"tag": "A5200", "name": "Atari 5200"},
	{"tag": "VECTREX", "name": "Vectrex"},
	{"tag": "SG1000", "name": "SG-1000"},
	{"tag": "NES", "name": "NES"},
	{"tag": "MSX2", "name": "MSX2"},
	{"tag": "A7800", "name": "Atari 7800"},
	{"tag": "SMS", "name": "Master System"},
	{"tag": "GB", "name": "Game Boy"},
	{"tag": "MD", "name": "Genesis"},
	{"tag": "PCE", "name": "TurboGrafx-16"},
	{"tag": "LYNX", "name": "Atari Lynx"},
	{"tag": "GG", "name": "Game Gear"},
	{"tag": "NEOGEO", "name": "Neo Geo"},
	{"tag": "SFC", "name": "SNES"},
	{"tag": "SEGACD", "name": "Sega CD"},
	{"tag": "3DO", "name": "3DO"},
	{"tag": "DOOM", "name": "Doom", "app": true},
	{"tag": "32X", "name": "32X"},
	{"tag": "SATURN", "name": "Saturn"},
	{"tag": "VB", "name": "Virtual Boy"},
	{"tag": "PS1", "name": "PlayStation"},
	{"tag": "NEOCD", "name": "Neo Geo CD"},
	{"tag": "N64", "name": "Nintendo 64"},
	{"tag": "NGP", "name": "Neo Geo Pocket"},
	{"tag": "GBC", "name": "Game Boy Color"},
	{"tag": "WS", "name": "WonderSwan"},
	{"tag": "NGPC", "name": "Neo Geo Pocket Color"},
	{"tag": "DC", "name": "Dreamcast"},
	{"tag": "WSC", "name": "WonderSwan Color"},
	{"tag": "J2ME", "name": "J2ME", "app": true},
	{"tag": "GBA", "name": "Game Boy Advance"},
	{"tag": "SCUMMVM", "name": "ScummVM", "app": true},
	{"tag": "PKMINI", "name": "Pokémon Mini"},
	{"tag": "OPENBOR", "name": "OpenBOR", "app": true},
	{"tag": "NDS", "name": "Nintendo DS"},
	{"tag": "PSP", "name": "PSP"},
	{"tag": "PICO8", "name": "PICO-8", "app": true},
	{"tag": "TIC80", "name": "TIC-80", "app": true},
	{"tag": "ARCADE", "name": "Arcade"},
	{"tag": "MAME", "name": "MAME"},
	{"tag": "NAOMI", "name": "NAOMI"},
	{"tag": "AW", "name": "Atomiswave"},
	{"tag": "PRT", "name": "Ports", "app": true}
]/* /systems */;

// The steps, in their order, and their names on the track. Past the review,
// the track has one more, the write (working and finished)
const FLOW = ["device", "card", "action", "board", "source", "extras", "systems", "review"];
const TRACK = { device: "Handheld", card: "Card", action: "What to do", board: "Board", source: "ZyperOS",
	extras: "Extras", systems: "Systems", review: "Review", write: "Write" };

// The device picks, a card a device, from DEVICES: its picture, to scale
// with the others (its poster, once the site's list is in: readSite()), and
// its name under it, with In testing for one no release carries
// (released()), or one the site's list calls a test handheld ("test": true,
// testing()) though a release candidate carries it. All of them from the
// first frame (offered()), In testing on those this installer's release
// does not carry until the newest release says it has them too. The chosen
// one's picture turns into its model (renderModel())
for (const d of DEVICES) {
	const b = document.createElement("button");
	b.className = "pick";
	b.dataset.value = d.id;
	b.setAttribute("role", "radio");
	const pic = document.createElement("span");
	pic.className = "pic";
	pic.setAttribute("aria-hidden", "true");
	const shot = document.createElement("span");
	shot.className = "shot";
	pic.append(shot);
	const name = document.createElement("span");
	name.className = "pick-name";
	const b2 = document.createElement("b");
	b2.textContent = d.name;
	const test = document.createElement("span");
	test.className = "test";
	test.textContent = "In testing";
	test.hidden = CARRIED.includes(d.id);
	name.append(b2, test);
	// What a player checks before choosing it: the Brick Pro's TG4040
	if (d.note) {
		const note = document.createElement("span");
		note.className = "pick-note";
		note.textContent = d.note;
		name.append(note);
	}
	b.append(pic, name);
	document.querySelector("[data-group=device]").append(b);
}

const state = {
	// The screen (main, working, finished), and on main the step on it
	screen: "main",
	step: "device",
	cards: [],
	// No answer yet from the first look for cards: a slow system (diskutil
	// under load) can take seconds, and "put a card in" would be wrong
	listed: false,
	looking: false,
	// The card chosen. Past the Card step it stays chosen while it is out of
	// the computer, so the same card put back is the one chosen again
	cardId: null,
	// None until one is chosen, or a card with ZyperOS on it names it
	device: null,
	deviceByHand: false,
	source: "release",
	release: null,
	// The devices the release row installs (latest_zyperos): null until it
	// answers, and while GitHub can't be reached
	devices: null,
	releaseError: null,
	image: null,
	imageError: null,
	// The player's PICO-8 zip as check_pico8 found it ({path, name, version,
	// refused}), the name of one being checked, and why the file dialog
	// couldn't open
	pico8: null,
	pico8Checking: null,
	pico8Error: null,
	// PortMaster for use without Wi-Fi: on or off (off until clicked), and
	// PortMaster's latest release as portmaster_latest found it ({version,
	// bytes}), or why it couldn't
	portmaster: false,
	pmRelease: null,
	pmError: null,
	// The systems turned off on the Systems step, by tag: none, so every
	// system is on the home, until one is turned off
	systemsOff: new Set(),
	// update, fresh or add; none until chosen, or update when the card can
	// take it. Never fresh by itself: erasing is always the player's choice
	action: null,
	// The review's box, ticked for this card ("id size"), for an erase
	eraseFor: null,
	// The steps of the last write, for the track while it runs and after
	lastFlow: [],
	// The furthest step seen (its place in FLOW): the track goes back to any
	// step before it, and forward to one seen once every step before that one
	// is complete
	reached: 0,
	job: null,
	// Each device's boards (boards), by its id, for a device whose board is
	// picked; and the one picked: "not-sure", the card's own panel 4, until
	// another is
	boards: {},
	board: "not-sure",
	// A rumble motor the owner added (r36s.rs, MOTOR): ticked beside a
	// board that can take one (motorFits), off until it is
	motor: false,
	// Update over Flash Drive: the ZyperOS the handheld takes on its Update
	// Channel (handheld_release), by "<device> <channel>": {version} or
	// {error}, and the key being asked
	drive: {},
	driveAsking: null,
};

// ---- words ---------------------------------------------------------------

function plural(n, one, many) {
	return n.toLocaleString() + " " + (n === 1 ? one : many);
}

// Decimal, as a card's label is: a 64 GB card reads 64.0 GB, not 59.6
function size(bytes) {
	if (bytes >= 1e12) return (bytes / 1e12).toFixed(2) + " TB";
	if (bytes >= 1e9) return (bytes / 1e9).toFixed(1) + " GB";
	return Math.round(bytes / 1e6) + " MB";
}
const MB = (n) => Math.round(n / 1e6).toLocaleString();

function zyperos() {
	if (state.source === "file" && state.image) return state.image.name;
	return state.release ? "ZyperOS " + state.release : "ZyperOS";
}

// "PICO-8 0.2.7", or "PICO-8" when neither its manual nor its zip's name says
function p8(version) {
	return version ? "PICO-8 " + version : "PICO-8";
}
const lower = (t) => t.charAt(0).toLowerCase() + t.slice(1);
// A message from the app as a sentence, its full stop added when it has none
const sentence = (t) => (/[.!?]$/.test(t) ? t : t + ".");
const NOT_MOUNTED = "The card's ZYPEROS volume is not mounted.";
// A handheld's Flash Drive (cards.rs's flash_drive): only the ZYPEROS part of
// the card in it, never the card. Shown with this, never chosen (cards.rs's
// FLASH_DRIVE, held to it by a test)
const FLASH_DRIVE = "A handheld's Flash Drive: only the ZYPEROS part of its card. To install or update, put the card in a card reader.";
const PM_FOLDER = "Roms/Ports/PortMaster-offline";
// Add's name on the What to do step, before its extras are chosen
const addName = (device) => (PORTS[device] ? "Add PICO-8 or PortMaster" : "Add PICO-8");
// What a card whose first start is still to come says of PortMaster's file
const pmLater = (device) => "PortMaster for use without Wi-Fi goes on after the card's first start: put the card back here then, and choose "
	+ addName(device) + ".";

// A card not started yet has no games partition to name it by
function cardName(c) {
	if (c.device && !c.started) return "New " + DEVICE[c.device] + " card";
	return c.name || c.reader || "Card";
}

function contents(c) {
	const parts = [];
	if (c.games) parts.push(plural(c.games, "game", "games"));
	if (c.songs) parts.push(plural(c.songs, "song", "songs"));
	if (c.books) parts.push(plural(c.books, "audiobook", "audiobooks"));
	return parts;
}

// A handheld's Flash Drive whose handheld says what it is and takes
// updates: chosen for Update over Flash Drive (drive.rs), and for nothing
// else. Its handheld's note is null before a ZyperOS that writes it
function updatable(c) {
	return !!(c && c.flash_drive && c.handheld && !c.handheld.off);
}

// The handheld a card is for: what its system says, or on a Flash Drive
// what the handheld says of itself
function cardDevice(c) {
	return c ? c.device || (c.handheld && c.handheld.device) || null : null;
}

// "Stable" or "Test": the handheld's Update Channel
const channel = (h) => (h.test ? "Test" : "Stable");
const driveKey = (h) => h.device + " " + channel(h);

// A card that can be chosen: not locked, and no handheld's Flash Drive but
// one that can take an update
function choosable(c) {
	return !c.locked && (!c.flash_drive || updatable(c));
}

// One line for a card's row: what is on it, and the reader it is in
function describe(c) {
	const parts = [];
	if (c.flash_drive && !c.handheld) return [FLASH_DRIVE, true];
	if (c.flash_drive && c.handheld.off) return [c.handheld.off, true];
	if (c.flash_drive)
		return ["ZyperOS " + c.handheld.version + " for " + DEVICE[c.handheld.device] + " · its Flash Drive · "
			+ channel(c.handheld) + " channel", false];
	if (c.locked) return ["Locked: slide the switch on its side up", true];
	if (c.device) {
		const os = c.os || "ZyperOS";
		parts.push(os + (c.version ? " " + c.version : "") + " for " + DEVICE[c.device]);
		if (!c.started) parts.push("not started yet");
		else if (!c.volume) parts.push("games partition not mounted");
		else parts.push(contents(c).join(", ") || "no games yet");
		if (typeof c.pico8 === "string") parts.push(p8(c.pico8));
		if (c.portmaster) parts.push("PortMaster file");
	} else {
		parts.push("No ZyperOS on it");
		const has = contents(c);
		if (has.length) parts.push(has.join(", "));
	}
	if (c.reader && c.reader !== c.name) parts.push(c.reader);
	if (c.size_bytes > LARGE) return ["Large disk: make sure it is your card · " + parts.join(" · "), true];
	return [parts.join(" · "), false];
}

function selected() {
	return state.cards.find((c) => c.id === state.cardId) || null;
}

// The board picked, while the device is one whose board is picked (the
// R36S) and a system is written: null for every other device and for Add
function boardFor(device, action) {
	const boards = state.boards[device];
	if (action === "add" || !boards || !boards.length) return null;
	return boards.find((b) => b.id === state.board) || boards[0];
}

// Whether a board can take a motor its owner added (r36s.rs, motor_fits): a
// genuine board on the R36S's own tree with no zy_board= line of its own and
// no handheld named, Not sure included
function motorFits(b) {
	return !!b && !b.clone && !b.parts && !b.handheld;
}

// The motor ticked, for the board a write takes (boardFor)
function motorFor(b) {
	return state.motor && motorFits(b);
}

// What the write is told: the board's id, and "+motor" when the motor
// goes (r36s.rs, pick)
function boardValue(b, motor) {
	return b ? b.id + (motor ? "+motor" : "") : null;
}

// The R36S's board by its name, with its panel where the name doesn't say it
// (a clone board's name always does)
function boardLabel(b) {
	return /panel/i.test(b.name) ? b.name : b.name + " · panel " + (b.panel || DEFAULT_PANEL);
}

// The board, in a sentence for the review, and the motor added
function boardLine(b, motor) {
	return (b ? " Board: " + boardLabel(b) + "." : "")
		+ (motor ? " Your added rumble motor runs in games, not all the time." : "");
}

// The devices to choose from: every one the page knows, so a tester finds a
// test handheld without an image file chosen first. One no release carries
// is In testing on its pick (released()), and its card comes from an image
// file: the Source step says the release has none for it
function offered() {
	return Object.keys(DEVICE);
}

// A device a release has a card image for: this installer's own release, or
// the newest one once GitHub answers. One with neither (a test handheld's,
// as the BatleXP G350's is) is in testing, and its pick says so
function released(d) {
	return CARRIED.includes(d) || !!(state.devices && state.devices.includes(d));
}

// In testing on its pick: no release carries it, or the site's list (its
// copy in 3d/devices.json, once read: readSite()) says it is a test
// handheld, as it says of one a release candidate carries before anyone has
// run it
function testing(d) {
	return !released(d) || !!(state.siteTests && state.siteTests.includes(d));
}

// Why an update can't be done on this card, or null if it can (or there is
// no card yet to ask about)
function updateBlocked(card) {
	if (!card) return null;
	if (card.flash_drive) return "To update the card itself, put it in a card reader.";
	if (!card.device) return "There is no ZyperOS on this card to update.";
	if (!cardFor(card.device, state.device)) return otherDevice(card);
	return null;
}

// A card with ZyperOS for another handheld than the one chosen
function otherDevice(card) {
	return "This card is for " + THE[cardDevice(card)] + ": go back to Handheld to choose it.";
}

// Why this Flash Drive can't take the update, or null if it can
function driveBlocked(card) {
	if (!updatable(card)) return null;
	if (card.handheld.device !== state.device) return otherDevice(card);
	return null;
}

// A started card with ZyperOS: Add (PICO-8, PortMaster's file) is offered
// for it
function addable(card) {
	return !!(card && card.device && card.started && !card.flash_drive);
}

// Why Add can't be done on this card, which is addable(), or null if it can
function addBlocked(card) {
	if (!card) return null;
	if (!cardFor(card.device, state.device)) return otherDevice(card);
	if (!card.volume) return NOT_MOUNTED;
	return null;
}

// What the card can take, for each action: the default is Update, where it
// can be done; else nothing until the player chooses
function defaultAction(card) {
	if (updatable(card)) return state.device && !driveBlocked(card) ? "drive" : null;
	return card && state.device && !updateBlocked(card) ? "update" : null;
}

// The player's PICO-8: a zip checked and good
function pico8Ok() {
	return !!(state.pico8 && !state.pico8.refused && !state.pico8Checking);
}

// Whether PICO-8 can go with this action onto this card: always into a card
// that never started (it rides along in the image's boot partition, and the
// first start moves it), as every fresh install is; into a started card's
// mounted ZYPEROS volume on an update or Add, and not when it isn't mounted
function p8Possible(card, action) {
	if (!card || !action) return false;
	if (action === "add") return addable(card) && !addBlocked(card);
	return action === "fresh" || !card.started || !!card.volume;
}
function carries(card, action) {
	return pico8Ok() && p8Possible(card, action);
}
function rides(card, action) {
	return action === "fresh" || !card.started;
}

// Whether PortMaster's file can go with this action onto this card: only
// into a started card's mounted ZYPEROS volume, on an update or Add, for a
// device that runs ports. A card whose first start is still to come has no
// ZYPEROS volume (pmLater()), and the file is far too big to ride in the
// image's boot partition as PICO-8 does
function pmPossible(card, action) {
	if (!PORTS[state.device] || !card || !card.device || !card.started || !card.volume) return false;
	return action === "add" ? !addBlocked(card) : action === "update" && !updateBlocked(card);
}

// PortMaster for use without Wi-Fi asked for, on a device that runs ports
function pmWanted() {
	return state.portmaster && !!PORTS[state.device];
}
function pmGoes(card, action) {
	return pmWanted() && pmPossible(card, action);
}

// Waiting for PortMaster's latest release, or why it can't be had and what
// to do
function pmWait() {
	return state.pmError ? { text: sentence(state.pmError) + " Turn it off to go on without it, or turn it on again to look again.", warn: true }
		: { text: "Looking for PortMaster on GitHub." };
}

// "664 MB"
function pmSize() {
	return state.pmRelease ? size(state.pmRelease.bytes) : "";
}

// What Add adds to the card, once its extras are chosen: the review's title
// and button, and the working screen's
function addTitle(card) {
	const pm = pmGoes(card, "add");
	if (pico8Ok() && pm) return "Add to card";
	if (pm) return "Add PortMaster";
	return "Add PICO-8";
}

// ---- the steps -------------------------------------------------------------

// Whether a step has anything to ask, for the choices made so far: the
// board for a device whose board is picked when a system is written; which
// ZyperOS when a system is written; the extras when PICO-8 or PortMaster can
// go on this card with this action
function applies(step, card) {
	const a = state.action;
	// Update over Flash Drive: the handheld's own channel, nothing else
	if (a === "drive") return ["device", "card", "action", "review"].includes(step);
	switch (step) {
	case "board": return a !== "add" && !!BOARDS[state.device] && !!(state.boards[state.device] || []).length;
	case "source": return a !== "add";
	case "extras": return !card || !a || p8Possible(card, a) || pmPossible(card, a);
	// An erase only: the card's first start sets the home up from it. A
	// card that has started keeps the handheld's own setting
	case "systems": return a === "fresh";
	default: return true;
	}
}

// The systems on the Systems step for this device: Ports only where ports run
function systemsFor(device) {
	return SYSTEMS.filter((s) => s.tag !== "PRT" || !!PORTS[device]);
}

// The tags turned off that this device has
function systemsOff(device) {
	return systemsFor(device).filter((s) => state.systemsOff.has(s.tag)).map((s) => s.tag);
}

function flow(card) {
	return FLOW.filter((s) => applies(s, card));
}

// What keeps a step from being complete, as the note under it says it
// ({text, warn}); null when it is
function problem(step, card) {
	switch (step) {
	case "device":
		return state.device ? null : { text: "Choose the handheld." };
	case "card":
		if (!card && state.cardId) return { text: "The card isn't there anymore. Put it back in, or choose another.", warn: true };
		if (!state.cards.length) return { text: state.listed ? "Put a card in this computer." : "Looking for cards." };
		// A handheld's Flash Drive and no card that can be chosen: the card
		// itself has to go in a reader
		if (!card && !state.cards.some(choosable) && state.cards.some((c) => c.flash_drive))
			return { text: "Put the card in a card reader." };
		if (!card) return { text: "Choose the card." };
		if (card.flash_drive && !updatable(card)) return { text: card.handheld ? card.handheld.off : FLASH_DRIVE, warn: true };
		if (card.locked) return { text: "This card is locked: slide the switch on its side up.", warn: true };
		return null;
	case "action":
		if (!state.action) return { text: "Choose what to do." };
		if (state.action === "drive") {
			const why = driveBlocked(card);
			if (why) return { text: why, warn: true };
			const offer = card && state.drive[driveKey(card.handheld)];
			if (!offer) return { text: "Looking for ZyperOS on GitHub." };
			if (offer.error) return { text: sentence(offer.error), warn: true };
			if (offer.version === card.handheld.version)
				return { text: "The handheld has ZyperOS " + offer.version + ", the newest on its " + channel(card.handheld)
					+ " channel. There is no update to copy." };
		}
		return null;
	case "board":
		return null;
	case "source":
		if (state.source === "release") {
			if (!state.release)
				return state.releaseError ? { text: state.releaseError, warn: true } : { text: "Looking for ZyperOS on GitHub." };
			// Offered for its image file, chosen while the release row is
			if (state.devices && !state.devices.includes(state.device))
				return { text: zyperos() + " has no card image for " + THE[state.device] + ". Choose an image file for it.", warn: true };
			return null;
		}
		if (state.imageError) return { text: sentence(state.imageError) + " Choose another file.", warn: true };
		if (!state.image) return { text: "Choose an image file." };
		// A Brick image from before the Brick Pro has none of its files
		if (state.image.device === IMAGE_OF[state.device] && !imageFor(state.image, state.device))
			return { text: state.image.name + " is older than " + THE[state.device] + ". Choose a newer image file.",
				warn: true };
		if (!imageFor(state.image, state.device))
			return { text: state.image.name + " is for " + THE[state.image.device] + ". Choose the file for "
				+ THE[state.device] + ", or go back and choose " + THE[state.image.device] + ".", warn: true };
		return null;
	case "extras":
		// A zip that isn't PICO-8 for Raspberry Pi stops the write until it
		// is removed or another is chosen
		if (state.pico8Checking) return { text: "Checking the zip." };
		if (state.pico8 && state.pico8.refused)
			return { text: sentence(state.pico8.refused) + " Or remove it (×) to go on without PICO-8.", warn: true };
		if (state.action === "add" && !pico8Ok() && !pmGoes(card, "add"))
			return { text: PORTS[state.device] ? "Choose your PICO-8 zip, or turn on PortMaster." : "Choose your PICO-8 zip." };
		if (pmGoes(card, state.action) && !state.pmRelease) return pmWait();
		return null;
	case "systems":
		// A home with no system on it has nothing to play
		if (systemsOff(state.device).length === systemsFor(state.device).length)
			return { text: "Turn on at least one system." };
		return null;
	case "review":
		// Nothing starts while the installer is replacing itself, just
		// before it restarts
		if (update.state === "installing") return { text: "The installer is updating itself. It opens again in a moment." };
		if (state.action === "fresh" && state.eraseFor !== eraseKey(card)) return { text: "Tick the box to erase this card." };
		return null;
	}
	return null;
}

// What stops Next on this step: its own problem, or one a step before it has
// now (the card taken out, a file for another handheld), named by that step
function blocker(card) {
	for (const s of flow(card)) {
		const p = problem(s, card);
		if (p && s !== state.step) return { text: TRACK[s] + ": " + p.text, warn: true, step: s };
		if (p) return p;
		if (s === state.step) return null;
	}
	return null;
}

function eraseKey(card) {
	return card ? card.id + " " + card.size_bytes : null;
}

function go(step) {
	state.step = step;
	state.reached = Math.max(state.reached, FLOW.indexOf(step));
	state.eraseFor = null;
	render();
	$("main").scrollTop = 0;
	const first = document.querySelector(`.step[data-step="${step}"] button:not(:disabled):not([hidden])`);
	if (first && document.activeElement && document.activeElement.id !== "next" && document.activeElement.id !== "back") first.focus({ preventScroll: true });
}

function next() {
	const card = selected();
	if (blocker(card)) return;
	if (state.step === "review") return begin();
	const f = flow(card);
	const i = f.indexOf(state.step);
	if (i >= 0 && i + 1 < f.length) go(f[i + 1]);
}

function back() {
	const f = flow(selected());
	const i = f.indexOf(state.step);
	if (i > 0) go(f[i - 1]);
}

// ---- drawing ---------------------------------------------------------------

function setOn(group, value) {
	for (const b of document.querySelectorAll(`[data-group=${group}] [data-value]`)) {
		const on = b.dataset.value === value;
		b.classList.toggle("on", on);
		b.setAttribute("aria-checked", on);
	}
}

const HEADS = {
	device: () => ["Which handheld is the card for?", null],
	// With no card, the empty box says what to do
	card: () => ["Which card?", state.cards.length ? "Cards show up here by themselves when you put them in." : null],
	action: (card) => ["What do you want to do?", card ? cardName(card) + " · " + size(card.size_bytes) : null],
	board: () => ["Which board is in your " + DEVICE[state.device] + "?",
		"Its name is printed on the board, under the back cover. It tells the card which screen panel to drive. "
		+ "One RAM chip at the top left, beside the Rockchip chip, means a clone board, even one printed R36S-V12: "
		+ "it is under Clone boards."],
	source: () => ["Which ZyperOS?", !state.release && state.releaseError ? "No release can be downloaded now: choose an image file."
		: state.release && state.devices && !state.devices.includes(state.device)
			? "The latest release has no card image for " + THE[state.device] + ": choose an image file for it."
			: "The latest release is right for most players."],
	extras: () => state.action === "add"
		? ["What do you want to add?", "Nothing else on the card changes."]
		: ["Anything else for this card?", "Optional. Choose Next to skip."],
	systems: () => ["Which systems go on the home?", "All of them are on. Turn off the ones you won't play, or choose Next to keep them all."],
	review: (card) => [state.action === "add" ? addTitle(card) + "?" : state.action === "fresh" ? "Erase this card?"
		: state.action === "drive" ? "Copy the update to the handheld?" : "Update this card?",
		"Check the card and your choices, then start."],
};

function render() {
	const card = selected();
	const devices = offered();
	if (state.device && !devices.includes(state.device)) {
		state.device = null;
		state.deviceByHand = false;
		state.action = null;
	}
	// Tab comes to the chosen card, or the first; the arrows go to the others
	const tabTo = devices.includes(state.device) ? state.device : devices[0];
	for (const b of document.querySelectorAll("[data-group=device] [data-value]")) {
		b.hidden = !devices.includes(b.dataset.value);
		b.querySelector(".test").hidden = !testing(b.dataset.value);
		b.tabIndex = b.dataset.value === tabTo ? 0 : -1;
	}
	renderScale();
	// An action this card can no longer take is chosen again
	if (state.action === "update" && updateBlocked(card)) state.action = null;
	if (state.action === "add" && card && (!addable(card) || addBlocked(card))) state.action = null;
	if (state.action === "drive" && !updatable(card)) state.action = null;
	if (state.action !== "drive" && updatable(card)) state.action = defaultAction(card);
	askDrive(card);
	// A step with nothing to ask now: the one before it
	if (state.screen === "main" && !applies(state.step, card)) {
		const before = FLOW.slice(0, FLOW.indexOf(state.step)).filter((s) => applies(s, card));
		state.step = before[before.length - 1] || "device";
	}

	for (const s of document.querySelectorAll(".step")) s.hidden = s.dataset.step !== state.step;
	const [title, sub] = HEADS[state.step](card);
	$("step-title").textContent = title;
	$("step-sub").textContent = sub || "";
	$("step-sub").hidden = !sub;

	renderDevice(card);
	renderCards();
	renderAction(card);
	renderBoards();
	renderSource();
	renderPico8(card);
	renderPortMaster(card);
	renderSystems(card);
	renderReview(card);
	renderTrack(card);

	// Back and Next, and what keeps Next off
	const stop = blocker(card);
	const f = flow(card);
	$("back").classList.toggle("gone", f.indexOf(state.step) <= 0);
	const nextB = $("next");
	const review = state.step === "review";
	nextB.disabled = !!stop;
	nextB.textContent = !review ? "Next" : state.action === "add" ? addTitle(card)
		: state.action === "fresh" ? "Erase and install" : state.action === "drive" ? "Copy the update" : "Update card";
	nextB.classList.toggle("erase", review && state.action === "fresh");
	const note = $("note");
	note.classList.toggle("warn", !!(stop && stop.warn));
	// Set only when it changes: it is read out when it does
	const text = stop ? stop.text : "";
	if (note.textContent !== text) note.textContent = text;
	renderModel();
}

// The track: each step that applies, the one on screen, and those seen and
// complete, with a tick. A click goes to a step seen: back to any, forward
// to one whose steps before it are all complete. A step before this one
// that is no longer complete (its card taken out) is in warning's color
function renderTrack(card) {
	const main = state.screen === "main";
	const f = main ? flow(card) : state.lastFlow;
	const at = main ? f.indexOf(state.step) : f.length;
	const items = f.concat(["write"]);
	const seen = items.map((s, i) => s !== "write" && (!main || FLOW.indexOf(s) <= state.reached || i < at));
	const ok = items.map((s, i) => seen[i] && (!main || !problem(s, card)));
	const bad = items.map((s, i) => main && i < at && !ok[i]);
	const open = items.map((s, i) => main && i !== at && seen[i] && (i < at || ok.slice(0, i).every(Boolean)));
	// Drawn again only when it changes, so the focus stays on its buttons
	// through the look for cards every two seconds
	const key = JSON.stringify([items, at, main, ok, open]);
	const list = $("track-list");
	if (list.dataset.key === key) return;
	list.dataset.key = key;
	list.replaceChildren(...items.map((s, i) => {
		const li = document.createElement("li");
		li.classList.toggle("done", i !== at && ok[i]);
		li.classList.toggle("now", i === at);
		li.classList.toggle("bad", bad[i]);
		const b = document.createElement("button");
		b.type = "button";
		b.dataset.step = s;
		b.disabled = !open[i];
		if (i === at) b.setAttribute("aria-current", "step");
		const n = document.createElement("span");
		n.className = "n";
		n.textContent = i + 1;
		const label = document.createElement("span");
		label.className = "label";
		label.textContent = TRACK[s];
		b.append(n, label);
		li.append(b);
		return li;
	}));
	fitTrack();
}

// Every step's name when they fit on one line; else only the one on screen
function fitTrack() {
	const track = $("track");
	track.classList.remove("tight");
	const list = $("track-list");
	if (list.scrollWidth > list.clientWidth + 1) track.classList.add("tight");
}
window.addEventListener("resize", fitTrack);
// The names' widths change when ZyperOS's font is in
if (document.fonts) document.fonts.ready.then(fitTrack);

// The handheld: the one chosen, or the one a card with ZyperOS names until
// one is chosen by hand
function renderDevice(card) {
	setOn("device", state.device);
	if (state.step !== "device") return;
	const only = state.cards.length === 1 ? state.cards[0] : card;
	if (only && only.device && !state.deviceByHand && only.device === state.device)
		$("step-sub").textContent = "Your card has " + (only.os || "ZyperOS") + " for " + THE[only.device] + ".";
	else if (updatable(only) && !state.deviceByHand && only.handheld.device === state.device)
		$("step-sub").textContent = "The Flash Drive is " + THE[state.device] + "'s.";
	else if (state.image && imageFor(state.image, state.device) && state.source === "file")
		$("step-sub").textContent = "Your image file " + state.image.name + " is for " + THE[state.device] + ".";
	else $("step-sub").textContent = "Choose the one you want to put ZyperOS on.";
	$("step-sub").hidden = false;
}

function renderCards() {
	const list = $("cards");
	const key = JSON.stringify([state.cards, state.cardId]);
	if (list.dataset.key !== key) list.replaceChildren(...state.cards.map((c) => {
		const b = document.createElement("button");
		b.className = "row";
		b.dataset.id = c.id;
		b.setAttribute("role", "radio");
		b.disabled = !choosable(c);
		const [what, warn] = describe(c);
		b.innerHTML = `<span class="mark-glyph" aria-hidden="true"><svg viewBox="0 0 24 24"><path d="M7 3.5h8l3.5 3.5v13.5h-11.5z M10.5 6.5v3 M13 6.5v3"/></svg></span>
			<span class="text"><b></b><span></span></span><span class="value"></span>`;
		b.querySelector("b").textContent = cardName(c);
		const line = b.querySelector(".text > span");
		line.textContent = what;
		line.classList.toggle("warn", warn);
		b.querySelector(".value").textContent = size(c.size_bytes);
		b.classList.toggle("on", c.id === state.cardId);
		b.setAttribute("aria-checked", c.id === state.cardId);
		return b;
	}));
	list.dataset.key = key;
	list.hidden = !state.cards.length;
	$("no-card").hidden = !!state.cards.length;
	$("no-card-title").textContent = state.listed ? "Put a microSD card in this computer" : "Looking for cards";
	$("no-card-what").textContent = state.listed
		? "It shows up here by itself. Only removable cards and drives are listed."
		: "Asking this computer for its removable disks.";
}

// The ZyperOS a Flash Drive's handheld takes on its Update Channel, asked
// once for each handheld and channel (handheld_release), then drawn again
function askDrive(card) {
	if (!updatable(card)) return;
	const key = driveKey(card.handheld);
	if (state.drive[key] || state.driveAsking === key) return;
	state.driveAsking = key;
	invoke("handheld_release", { device: card.handheld.device, test: card.handheld.test }).then(
		(version) => { state.drive[key] = { version }; },
		(e) => { state.drive[key] = { error: String(e) }; },
	).finally(() => {
		state.driveAsking = null;
		render();
	});
}

// What to do: Update where the card has ZyperOS for this handheld (else it
// says why not), Erase and install always, and Add for a card that has
// started
function renderAction(card) {
	const blocked = updateBlocked(card);
	const row = (v) => document.querySelector(`[data-group=action] [data-value="${v}"]`);
	// A handheld's Flash Drive: Update over Flash Drive alone
	const drive = updatable(card);
	const up = row("update");
	up.hidden = drive;
	up.disabled = drive || !!blocked;
	$("update-what").textContent = blocked || "Writes the new system. Keeps the games, music and saves.";
	row("fresh").hidden = drive;
	row("fresh").disabled = drive;
	row("drive").hidden = !drive;
	row("drive").disabled = !drive || !!driveBlocked(card);
	$("drive-what").textContent = driveBlocked(card)
		|| "Copies it to the handheld's card. The handheld installs it from MENU > System Update.";
	const offer = drive && state.drive[driveKey(card.handheld)];
	$("drive-value").textContent = offer && offer.version ? offer.version : "";
	const add = row("add");
	const why = addBlocked(card);
	add.hidden = !addable(card);
	add.disabled = add.hidden || !!why;
	$("add-title").textContent = addName(state.device);
	$("add-what").textContent = why || "Writes no system. Keeps everything else.";
	setOn("action", state.action);
}

// The R36S's boards as a list: the names printed on its boards, the most
// common first, then the rest, the clone boards, then each panel by its own
// name. "Not sure" is the card's own panel 4 and writes nothing
function renderBoards() {
	const box = $("boards");
	const boards = state.boards[state.device];
	if (!boards || !BOARDS[state.device]) return;
	if (box.dataset.device !== state.device) {
		box.replaceChildren();
		box.dataset.device = state.device;
		let list = null, group = null;
		for (const b of boards) {
			if (b.group !== group) {
				group = b.group;
				const g = document.createElement("div");
				g.className = "group";
				const head = document.createElement("h2");
				head.id = "board-group-" + b.group;
				head.textContent = BOARD_GROUPS[b.group] || b.group;
				list = document.createElement("div");
				list.className = "list boards";
				list.dataset.group = "board";
				list.setAttribute("role", "radiogroup");
				list.setAttribute("aria-labelledby", head.id);
				g.append(head);
				if (b.group === "clone") {
					const hint = document.createElement("p");
					hint.className = "hint group-hint";
					hint.textContent = CLONE_HINT;
					g.append(hint);
				}
				g.append(list);
				box.append(g);
			}
			const o = document.createElement("button");
			o.className = "row";
			o.dataset.value = b.id;
			o.setAttribute("role", "radio");
			const text = document.createElement("span");
			text.className = "text";
			const name = document.createElement("b");
			name.textContent = b.name;
			text.append(name);
			if (b.id === "not-sure") {
				const line = document.createElement("span");
				line.textContent = "Writes nothing: the card drives panel " + DEFAULT_PANEL + ", its own default.";
				text.append(line);
			}
			if (b.clone) {
				const line = document.createElement("span");
				line.textContent = b.tested ? "dArkOS runs on it. Not tried with ZyperOS yet." : "Not tried with ZyperOS or dArkOS yet.";
				text.append(line);
			}
			const value = document.createElement("span");
			value.className = "value";
			value.textContent = /panel/i.test(b.name) || b.id === "not-sure" ? "" : "panel " + (b.panel || DEFAULT_PANEL);
			o.append(text, value);
			list.append(o);
		}
	}
	for (const b of box.querySelectorAll("[data-value]")) {
		const on = b.dataset.value === state.board;
		b.classList.toggle("on", on);
		b.setAttribute("aria-checked", on);
	}
	renderMotor();
}

// The motor's switch, beside a board that can take one: what it does, and
// its state
function renderMotor() {
	const b = boardFor(state.device, state.action);
	const fits = motorFits(b);
	$("motor-group").hidden = !fits;
	if (!fits) return;
	const on = state.motor;
	$("motor-row").classList.toggle("on", on);
	$("motor-row").setAttribute("aria-checked", on);
	$("motor-value").textContent = on ? "On" : "Off";
	$("motor-what").textContent = on
		? "It runs when a game rumbles, and stays still the rest of the time."
		: "Only if you or a shop fitted one inside it. Without this, it runs all the time.";
}

function renderSource() {
	const rel = document.querySelector('[data-group=source] [data-value="release"]');
	rel.disabled = !state.release && !!state.releaseError;
	const noImage = state.release && state.devices && state.device && !state.devices.includes(state.device);
	$("release-what").textContent = !state.release ? state.releaseError || "Looking on GitHub"
		: noImage ? "Has no card image for " + THE[state.device]
		: "From GitHub, checked against the release's SHA256SUMS";
	$("release-what").classList.toggle("warn", !!noImage && state.source === "release");
	$("release-value").textContent = state.release ? state.release : "";
	const line = $("file-what");
	let warn = false;
	if (state.image) {
		const img = state.image;
		$("file-title").textContent = img.name;
		line.textContent = "For " + THE[img.device] + " · " + size(img.image_bytes)
			+ (img.checksum ? " · checked against the SHA256SUMS beside it" : " · no SHA256SUMS beside it");
		warn = !imageFor(img, state.device);
		$("file-value").textContent = "Change";
	} else {
		$("file-title").textContent = "Image file";
		line.textContent = "An .img.xz or .img on this computer. You can drop one on this window.";
		$("file-value").textContent = "Choose";
	}
	if (state.imageError) {
		line.textContent = state.imageError;
		warn = true;
	}
	line.classList.toggle("warn", warn && state.source === "file");
	setOn("source", state.source);
}

// The PICO-8 row: nothing chosen (or what the card has already), a zip being
// checked, a good one (on, as a chosen row), or one refused, in warning's
// color, until it is removed or another is chosen
function renderPico8(card) {
	const z = state.pico8;
	const row = $("pico8-row");
	let title, what, value = "Choose", on = false, warn = false;
	if (state.pico8Checking) {
		title = state.pico8Checking;
		what = "Checking the zip";
		value = "";
	} else if (z && z.refused) {
		title = z.name;
		what = z.refused;
		warn = true;
	} else if (z) {
		title = z.name;
		what = p8(z.version) + " · the Raspberry Pi build · "
			+ (card && state.action !== "add" && rides(card, state.action)
				? "rides in the card image, and its first start moves it to Bios/PICO-8" : "goes in Bios/PICO-8");
		value = "Change";
		on = true;
	} else if (card && typeof card.pico8 === "string") {
		title = p8(card.pico8) + " is on this card";
		what = "Choose a newer zip to replace it.";
	} else {
		title = "Your PICO-8";
		what = "The PICO-8 for Raspberry Pi zip you bought. Choose it, or drop it on this window.";
	}
	if (state.pico8Error && !state.pico8Checking) {
		what = state.pico8Error;
		warn = true;
	}
	$("pico8-title").textContent = title;
	const line = $("pico8-what");
	line.textContent = what;
	line.classList.toggle("warn", warn);
	$("pico8-value").textContent = value;
	row.classList.toggle("on", on);
	const x = !!z && !state.pico8Checking;
	row.classList.toggle("with-x", x);
	$("pico8-clear").hidden = !x;
}

// The PortMaster row, for a device that runs ports, on an update or Add of a
// started card: off until clicked; on, as a chosen row, with PortMaster's
// version and size and where it goes; GitHub not answering in warning's
// color. A card with the file already says so. On a card whose first start
// is still to come, a line says when it can go on instead
function renderPortMaster(card) {
	const possible = pmPossible(card, state.action);
	$("pm-group").hidden = !possible;
	const later = !!PORTS[state.device] && !possible && state.action !== "add" && !!card
		&& (state.action === "fresh" || !card.started);
	$("pm-later").hidden = !later;
	$("pm-later").textContent = later ? pmLater(state.device) : "";
	if (!possible) return;
	const row = $("pm-row");
	const r = state.pmRelease;
	const on = state.portmaster;
	let what, warn = false;
	if (!r) {
		what = state.pmError || "Looking for PortMaster's latest release.";
		warn = on && !!state.pmError;
	} else if (!on) {
		what = card.portmaster
			? "Its file is on this card. Turn on to put PortMaster " + r.version + " there instead."
			: "PortMaster's full installer, " + pmSize() + ", for its Install on the Ports shelf with no Wi-Fi.";
	} else {
		what = "PortMaster " + r.version + " · " + pmSize() + " · goes in " + PM_FOLDER;
	}
	const line = $("pm-what");
	line.textContent = what;
	line.classList.toggle("warn", warn);
	$("pm-value").textContent = on ? "On" : "Off";
	row.classList.toggle("on", on);
	row.setAttribute("aria-checked", on);
}

// The Systems step: a box a system, in the home's order, the systems first
// and the engines and apps after them, each group with its count and All
// and None. Made once; then each box follows state.systemsOff. With the
// player's PICO-8 going on the card, PICO-8 says so: on for it, and the zip
// still goes on the card when it is turned off
function renderSystems(card) {
	const groups = { systems: $("sys-systems"), apps: $("sys-apps") };
	if (!groups.systems.childElementCount) {
		for (const s of SYSTEMS) {
			const label = document.createElement("label");
			label.className = "sys";
			label.dataset.tag = s.tag;
			const box = document.createElement("input");
			box.type = "checkbox";
			box.value = s.tag;
			const name = document.createElement("span");
			name.textContent = s.name;
			if (s.tag === "PICO8") {
				const note = document.createElement("small");
				note.className = "sys-note";
				note.id = "sys-pico8-note";
				note.hidden = true;
				name.append(note);
			}
			label.append(box, name);
			(s.app ? groups.apps : groups.systems).append(label);
		}
	}
	if (state.step !== "systems") return;
	const shown = new Set(systemsFor(state.device).map((s) => s.tag));
	for (const label of document.querySelectorAll(".sys")) {
		const tag = label.dataset.tag;
		label.hidden = !shown.has(tag);
		const on = !state.systemsOff.has(tag);
		label.querySelector("input").checked = on;
		label.classList.toggle("off", !on);
	}
	const note = $("sys-pico8-note");
	note.hidden = !carries(card, "fresh");
	note.textContent = state.systemsOff.has("PICO8") ? "Your PICO-8 still goes on the card" : "On, for the PICO-8 you added";
	for (const [group, list] of Object.entries(groups)) {
		const tags = SYSTEMS.filter((s) => !!s.app === (group === "apps") && shown.has(s.tag)).map((s) => s.tag);
		const on = tags.filter((t) => !state.systemsOff.has(t)).length;
		$("sys-" + group + "-count").textContent = on + " of " + tags.length;
		const box = list.closest(".group");
		box.querySelector("[data-sys=all]").disabled = on === tags.length;
		box.querySelector("[data-sys=none]").disabled = on === 0;
	}
}

// The review: the card by name, reader, disk and size; each choice with a
// way back to its step; what happens to the card; for an erase, a box to
// tick that names the card and its size
function renderReview(card) {
	if (state.step !== "review") return;
	for (const id of ["summary", "review-box", "review-hint"]) $(id).hidden = !card;
	if (!card) {
		$("review-name").textContent = "The card isn't there anymore";
		$("review-detail").textContent = "Put it back in, or go back to Card and choose another.";
		$("review-size").textContent = "";
		return;
	}
	const action = state.action;
	const add = action === "add";
	const fresh = action === "fresh";
	const drive = action === "drive";
	const plan = planFor(card);
	$("review-name").textContent = cardName(card);
	const [line] = describe(card);
	$("review-detail").textContent = [line, card.id].filter(Boolean).join(" · ");
	$("review-size").textContent = size(card.size_bytes);

	const rows = [
		["device", "Handheld", DEVICE[state.device] + (plan.board ? " · " + boardLabel(plan.board) : "")
			+ (plan.motor ? " · rumble motor added" : "")],
		["action", "What to do", add ? addTitle(card) : fresh ? "Erase and install" : drive ? "Update over Flash Drive" : "Update card"],
	];
	// The handheld's own Update Channel picks it: nothing to change here
	if (drive) rows.push([null, "ZyperOS", "ZyperOS " + driveVersion(card) + ", from GitHub · " + channel(card.handheld) + " channel"]);
	else if (!add) rows.push(["source", "ZyperOS", state.source === "file" && state.image
		? state.image.name + (state.image.checksum ? "" : ", no SHA256SUMS beside it") : zyperos() + ", from GitHub"]);
	if (applies("extras", card)) {
		const ex = [];
		if (plan.pico8) ex.push("Your " + p8(plan.pico8.version));
		if (plan.portmaster) ex.push("PortMaster " + state.pmRelease.version + ", " + pmSize());
		rows.push(["extras", "Extras", ex.join(" · ") || "None"]);
	}
	if (applies("systems", card)) {
		const all = systemsFor(state.device).length, off = plan.systemsOff.length;
		rows.push(["systems", "Systems", off ? (all - off) + " of " + all + " on the home" : "All " + all]);
	}
	const sum = $("summary");
	const key = JSON.stringify(rows);
	if (sum.dataset.key !== key) sum.replaceChildren(...rows.map(([step, key, value]) => {
		const r = document.createElement("div");
		r.className = "row";
		const k = document.createElement("span");
		k.className = "key";
		k.textContent = key;
		const v = document.createElement("span");
		v.className = "text";
		const b = document.createElement("b");
		b.textContent = value;
		v.append(b);
		const change = document.createElement("button");
		change.className = "link";
		change.type = "button";
		change.dataset.goto = step;
		change.textContent = "Change";
		change.setAttribute("aria-label", "Change " + key.toLowerCase());
		change.hidden = !step;
		r.append(k, v, change);
		return r;
	}));
	sum.dataset.key = key;

	const yours = plan.pico8 ? "Your " + p8(plan.pico8.version) : "";
	const pmLine = plan.portmaster ? " PortMaster's full installer, " + pmSize() + ", goes in " + PM_FOLDER + "." : "";
	const has = contents(card);
	let what = drive
		? "ZyperOS " + driveVersion(card) + "'s update goes in one folder on the handheld's card, each file checked against the release's SHA256SUMS. "
			+ "Nothing else on the card changes, and no password is asked. Then the Flash Drive is ejected."
		: add ? (plan.pico8 ? yours + " goes in Bios/PICO-8." : "") + pmLine + " Nothing else on the card changes, and no password is asked."
		: fresh
			? "Everything on it is erased" + (has.length ? ", " + has.join(", ") + " included" : "")
				+ ". Then " + zyperos() + " for " + THE[state.device] + " goes on." + (plan.pico8 ? " " + yours + " goes with it." : "")
			: zyperos() + " replaces the system on it. The games, music and saves stay."
				+ (plan.pico8 ? " " + yours + (plan.rides ? " goes with it." : " goes in Bios/PICO-8.") : "")
				+ pmLine;
	what = what.trim() + boardLine(plan.board, plan.motor);
	// What was chosen that can't go on this card, and why
	if (!add && !drive && pico8Ok() && !plan.pico8) what += " Your PICO-8 is left out: " + lower(NOT_MOUNTED);
	if (!add && !drive && pmWanted() && !plan.portmaster && card.started && !fresh) what += " PortMaster is left out: " + lower(NOT_MOUNTED);
	if (!add && !fresh && card.started && !card.volume && !pico8Ok() && !pmWanted())
		what += " PICO-8 and PortMaster can't be added now: " + lower(NOT_MOUNTED);
	$("review-what").textContent = what;
	$("review-box").classList.toggle("erase", fresh);
	$("erase-row").hidden = !fresh;
	$("erase-check").checked = fresh && state.eraseFor === eraseKey(card);
	$("erase-text").textContent = "Erase " + cardName(card) + ", " + size(card.size_bytes);
	$("review-hint").textContent = add || drive ? "" : "Your computer may ask for your password to write the card.";
	$("review-hint").hidden = add || drive;
}

// The version Update over Flash Drive copies, once GitHub has said it
function driveVersion(card) {
	const offer = updatable(card) && state.drive[driveKey(card.handheld)];
	return offer && offer.version ? offer.version : "";
}

// What the write does, from the choices: the card, the device, the action,
// the PICO-8 zip and PortMaster's file when they go, where PICO-8 goes, the
// board, and whether the finished page says to add PortMaster later
function planFor(card) {
	const action = state.action;
	// Update over Flash Drive takes nothing but the update
	if (action === "drive")
		return { card, device: state.device, action, pico8: null, rides: false, board: null, portmaster: false,
			pmLater: false, systemsOff: [], version: driveVersion(card) };
	const add = action === "add";
	const withP8 = carries(card, action);
	const withPM = pmGoes(card, action);
	const board = boardFor(state.device, action);
	return { card, device: state.device, action, pico8: withP8 ? state.pico8 : null,
		rides: withP8 && !add && rides(card, action), board, motor: motorFor(board),
		portmaster: withPM, pmLater: !!PORTS[state.device] && !add && !withPM && (action === "fresh" || !card.started),
		systemsOff: applies("systems", card) ? systemsOff(state.device) : [] };
}

// ---- choices ---------------------------------------------------------------

// The device, chosen by hand or named by a card or an image file: what to do
// is chosen again for it
function setDevice(id, byHand) {
	state.device = id;
	state.deviceByHand = byHand;
	state.action = defaultAction(selected());
}

// A card chosen: its device, unless the device was chosen by hand or isn't
// offered; and what to do, again
function cardChanged() {
	const card = selected();
	// GitHub asked again for a Flash Drive's update, once it couldn't answer
	for (const k of Object.keys(state.drive)) if (state.drive[k].error) delete state.drive[k];
	const d = cardDevice(card);
	if (d && !state.deviceByHand && offered().includes(d)) state.device = d;
	state.action = defaultAction(card);
	render();
}

async function refresh() {
	// One look at a time: a look that takes longer than the two seconds
	// between them is waited for, not piled on
	if (state.screen !== "main" || state.looking) return;
	state.looking = true;
	let cards;
	try { cards = await invoke("list_cards"); } catch (_) { return; } finally { state.looking = false; }
	state.listed = true;
	if (state.screen !== "main") return;
	const before = state.cardId;
	state.cards = cards;
	// Up to the Card step, the only card is chosen; with several, none until
	// one is clicked. Past it, the card chosen stays chosen while it is out,
	// and nothing else is chosen in its place
	if (!cards.some((c) => c.id === state.cardId) && FLOW.indexOf(state.step) <= FLOW.indexOf("card"))
		state.cardId = cards.length === 1 && choosable(cards[0]) ? cards[0].id : null;
	if (state.cardId !== before) cardChanged(); else render();
}

// A zip chosen or dropped: checked (check_pico8), "Checking the zip"
// meanwhile. Only the latest one counts
let pico8Asked = 0;
async function usePico8(path) {
	if (!path) return;
	const ask = ++pico8Asked;
	state.pico8 = null;
	state.pico8Error = null;
	state.pico8Checking = path.split(/[\\/]/).pop();
	render();
	let z;
	try {
		z = await invoke("check_pico8", { path });
	} catch (e) {
		z = { path, name: state.pico8Checking, version: "", refused: String(e) };
	}
	if (ask !== pico8Asked) return;
	state.pico8Checking = null;
	state.pico8 = z;
	// A PICO-8 added is one to play: on the home, until turned off there
	if (pico8Ok()) state.systemsOff.delete("PICO8");
	render();
}

// An image file chosen or dropped. On the Handheld step (or before one is
// chosen) the handheld becomes the file's; later, a file for another
// handheld says so on the ZyperOS step, and nothing chosen changes by itself
async function useImage(promise) {
	state.imageError = null;
	try {
		const img = await promise;
		if (!img) return render();
		state.image = img;
		state.source = "file";
		if ((state.step === "device" || !state.device) && !imageFor(img, state.device)) setDevice(img.device, true);
	} catch (e) {
		state.image = null;
		state.source = "file";
		state.imageError = String(e);
	}
	render();
}

document.querySelector("[data-group=device]").addEventListener("click", (e) => {
	const b = e.target.closest("[data-value]");
	if (!b || b.disabled) return;
	setDevice(b.dataset.value, true);
	render();
});
$("cards").addEventListener("click", (e) => {
	const b = e.target.closest("[data-id]");
	if (!b || b.disabled) return;
	state.cardId = b.dataset.id;
	cardChanged();
});
document.querySelector("[data-group=action]").addEventListener("click", (e) => {
	const b = e.target.closest("[data-value]");
	if (!b || b.disabled) return;
	state.action = b.dataset.value;
	render();
});
$("motor-row").addEventListener("click", () => {
	state.motor = !state.motor;
	render();
});
$("boards").addEventListener("click", (e) => {
	const b = e.target.closest("[data-value]");
	if (!b) return;
	state.board = b.dataset.value;
	render();
});
document.querySelector("[data-group=source]").addEventListener("click", (e) => {
	const b = e.target.closest("[data-value]");
	if (!b || b.disabled) return;
	if (b.dataset.value === "file" && (!state.image || state.source === "file")) {
		useImage(invoke("pick_image"));
		return;
	}
	state.source = b.dataset.value;
	state.imageError = null;
	render();
});
$("pico8-row").addEventListener("click", async () => {
	if (state.pico8Checking) return;
	let path;
	try { path = await invoke("pick_pico8"); } catch (e) {
		state.pico8Error = String(e);
		render();
		return;
	}
	usePico8(path);
});
$("pico8-clear").addEventListener("click", () => {
	state.pico8 = null;
	state.pico8Error = null;
	render();
});
$("pm-row").addEventListener("click", () => {
	state.portmaster = !state.portmaster;
	// GitHub didn't answer before: asked again
	if (state.portmaster && !state.pmRelease) findPortMaster();
	render();
});
// A system's box turned over, or a group's All or None
document.querySelector("[data-step=systems]").addEventListener("change", (e) => {
	const box = e.target.closest(".sys input");
	if (!box) return;
	if (box.checked) state.systemsOff.delete(box.value);
	else state.systemsOff.add(box.value);
	render();
});
document.querySelector("[data-step=systems]").addEventListener("click", (e) => {
	const b = e.target.closest("[data-sys]");
	if (!b) return;
	const apps = b.closest(".group").querySelector("#sys-apps") !== null;
	for (const s of SYSTEMS) {
		if (!!s.app !== apps) continue;
		if (b.dataset.sys === "all") state.systemsOff.delete(s.tag);
		else state.systemsOff.add(s.tag);
	}
	render();
});

$("erase-check").addEventListener("change", (e) => {
	state.eraseFor = e.target.checked ? eraseKey(selected()) : null;
	render();
});
$("summary").addEventListener("click", (e) => {
	const b = e.target.closest("[data-goto]");
	if (b) go(b.dataset.goto);
});
$("track-list").addEventListener("click", (e) => {
	const b = e.target.closest("[data-step]");
	if (b && !b.disabled) go(b.dataset.step);
});
$("next").addEventListener("click", next);
$("back").addEventListener("click", back);

// ---- screens -------------------------------------------------------------

function show(name) {
	for (const s of ["main", "working", "finished"]) $(s).hidden = s !== name;
	$("bottom").hidden = name !== "main";
	state.screen = name;
	renderUpdate();
	renderTrack(selected());
	renderModel();
}

// ---- the write -----------------------------------------------------------

const STEPS = ["get", "pico8", "portmaster", "write", "check", "eject"];
const STEP_OF = { reading: "get", fetching: "get", downloading: "get", verifying: "get", pmdownload: "get", pico8: "pico8",
	pico8check: "pico8", pmcopy: "portmaster", pmcheck: "portmaster", writing: "write", checking: "check",
	ejecting: "eject" };

function step(now) {
	const at = STEPS.indexOf(now);
	for (const li of $("steps").children) {
		const i = STEPS.indexOf(li.dataset.step);
		li.classList.toggle("done", i < at);
		li.classList.toggle("now", i === at);
	}
}

// Where the PICO-8 step says the files go
function pico8Where(job) {
	return job.rides ? "Into the card image's boot partition. The handheld's first start moves it to Bios/PICO-8."
		: "Into Bios/PICO-8 on " + cardName(job.card) + ". Only this card gets it.";
}

async function begin() {
	const card = selected();
	if (!card || blocker(card) || state.step !== "review") return;
	const c = planFor(card);
	const add = c.action === "add";
	const drive = c.action === "drive";
	const local = !add && !drive && state.source === "file" && state.image;
	state.lastFlow = flow(card);
	state.job = { ...c, local: !!local, wrote: false, copied: false, pmCopied: false, phase: null, samples: [] };
	$("working-title").textContent = add ? (c.portmaster ? (c.pico8 ? "Adding PICO-8 and PortMaster" : "Adding PortMaster")
		: "Adding your PICO-8") : c.action === "fresh" ? "Installing ZyperOS" : drive ? "Copying the update" : "Updating the card";
	$("working-card").textContent = cardName(c.card) + " · " + size(c.card.size_bytes) + " · for " + THE[c.device];
	// A local image without a SHA256SUMS has nothing to check first; Add
	// PICO-8 neither gets nor writes a system
	const unchecked = local && !state.image.checksum;
	$("step-get").textContent = local && !c.portmaster ? "Check" : "Download";
	const li = (name) => $("steps").querySelector(`[data-step="${name}"]`);
	li("get").hidden = (add || unchecked) && !c.portmaster;
	li("pico8").hidden = !c.pico8;
	li("portmaster").hidden = !c.portmaster;
	// Update over Flash Drive's files are checked as they download, onto
	// the card: no write or read-back of their own
	li("write").hidden = add || drive;
	// Add's read-backs are each in its own step when PortMaster's is one
	li("check").hidden = (add && c.portmaster) || drive;
	step(c.portmaster ? "get" : add ? "pico8" : unchecked ? (c.pico8 ? "pico8" : "write") : "get");
	$("bar-fill").style.width = "0";
	$("phase").textContent = c.portmaster ? "Getting PortMaster" : add ? "Copying pico8_64 · 1 of 2"
		: local ? "Opening the card" : drive ? "Getting ZyperOS " + c.version : "Getting " + zyperos();
	$("detail").textContent = c.portmaster ? "" : add ? pico8Where(state.job)
		: unchecked ? "Your computer may ask for your password to write the card." : "";
	$("cancel").disabled = false;
	show("working");
	try {
		await invoke("start", { card: c.card.id, size: c.card.size_bytes, device: c.device, action: c.action,
			image: local ? state.image.path : null, pico8: c.pico8 ? c.pico8.path : null,
			portmaster: !!c.portmaster, board: boardValue(c.board, c.motor), systemsOff: c.systemsOff });
	} catch (e) {
		finish({ ok: false, cancelled: false, message: String(e) });
	}
}

// Speed over the last few seconds of a phase, in bytes a second
function rate(job, done) {
	const now = performance.now();
	job.samples.push([now, done]);
	while (job.samples.length > 2 && now - job.samples[0][0] > 3000) job.samples.shift();
	const [t0, d0] = job.samples[0];
	return now - t0 > 400 ? ((done - d0) * 1000) / (now - t0) : 0;
}

function eta(seconds) {
	if (!isFinite(seconds) || seconds <= 0) return "";
	if (seconds < 60) return " · about " + Math.max(5, Math.round(seconds / 5) * 5) + " s left";
	return " · about " + Math.round(seconds / 60) + " min left";
}

const WORDS = {
	reading: ["Reading the image",
		"For the list of graphics and Wi-Fi files its own system needs, so this card gets exactly those."],
	fetching: ["Getting the graphics and Wi-Fi files",
		"From where the image's list says they are published, each one checked against its checksum, then put on this card only. ZyperOS can't include them itself."],
	downloading: ["Downloading", "From GitHub, then checked against the release's SHA256SUMS."],
	verifying: ["Checking the image", "Against the SHA256SUMS beside it, before anything is written."],
	writing: ["Writing", null],
	checking: ["Reading back", "Everything written is read back and compared, to be sure the card holds it."],
};

function progress(p) {
	const job = state.job;
	if (!job || state.screen !== "working") return;
	if (p.phase !== job.phase) {
		job.phase = p.phase;
		job.samples = [];
	}
	// On Linux the writer reads the image's list again itself, after PICO-8
	// or PortMaster may have gone onto the card: the steps never go back
	const now = STEP_OF[p.phase];
	if (p.phase !== "reading" || STEPS.indexOf(now) >= STEPS.indexOf(job.step)) job.step = now;
	step(job.step);
	const bar = $("bar-fill");
	if (p.phase === "ejecting") {
		bar.style.width = "100%";
		$("phase").textContent = job.action === "drive" ? "Ejecting the Flash Drive" : "Ejecting the card";
		$("detail").textContent = job.action === "drive" ? "So the handheld has its card back, and finds the update."
			: "So it can come out safely.";
		$("cancel").disabled = true;
		return;
	}
	if (p.phase === "writing" || p.phase === "checking") job.wrote = true;
	const part = p.total ? p.done / p.total : 0;
	bar.style.width = part * 100 + "%";
	// The player's PICO-8, by its two files: copied (into Bios/PICO-8, or the
	// image's boot partition), then read back from Bios/PICO-8 (Add PICO-8's
	// Read back step)
	if (p.phase === "pico8" || p.phase === "pico8check") {
		const add = job.action === "add";
		if (p.phase === "pico8check") {
			if (add && !job.portmaster) step("check");
			if (p.done === p.total) job.copied = true;
		}
		$("phase").textContent = p.phase === "pico8check" ? "Reading back · 2 files"
			: p.done === 0 ? "Copying pico8_64 · 1 of 2" : "Copying pico8.dat · 2 of 2";
		$("detail").textContent = p.phase !== "pico8check" ? pico8Where(job)
			: add ? "Each file is compared with the zip's."
			// Copied: next the card is opened, which asks for the password
			: p.done === p.total && !job.portmaster ? "Your computer may ask for your password to write the card."
				: pico8Where(job);
		return;
	}
	// PortMaster's file: downloaded (or the one kept from before), copied
	// to the card, read back
	if (p.phase === "pmdownload" || p.phase === "pmcopy" || p.phase === "pmcheck") {
		if (p.phase === "pmcheck" && p.done === p.total) job.pmCopied = true;
		const speed = rate(job, p.done);
		const verb = { pmdownload: "Downloading PortMaster", pmcopy: "Copying PortMaster", pmcheck: "Reading back" }[p.phase];
		$("phase").textContent = verb + " · " + MB(p.done) + " of " + MB(p.total) + " MB"
			+ (speed > 0 ? " · " + (speed / 1e6).toFixed(1) + " MB/s" + eta((p.total - p.done) / speed) : "");
		$("detail").textContent = {
			pmdownload: "Its full installer, from PortMaster's GitHub, checked against GitHub's checksum. Kept on this computer for the next card.",
			pmcopy: "Into " + PM_FOLDER + " on " + cardName(job.card) + ".",
			pmcheck: "Read back from the card and compared.",
		}[p.phase];
		// Copied and read back: next the card is opened, which asks for the
		// password
		if (p.phase === "pmcheck" && p.done === p.total && job.action === "update")
			$("detail").textContent = "Your computer may ask for your password to write the card.";
		return;
	}
	const speed = rate(job, p.done);
	const [verb, what] = WORDS[p.phase];
	$("phase").textContent = verb + " · " + MB(p.done) + " of " + MB(p.total) + " MB"
		+ (speed > 0 ? " · " + (speed / 1e6).toFixed(1) + " MB/s" + eta((p.total - p.done) / speed) : "");
	$("detail").textContent = what || (job.action === "fresh"
		? "The whole card: ZyperOS and the system under it."
		: "The system part only. The games, music and saves stay.");
	// The download is checked (and the image's graphics and Wi-Fi files got,
	// for a Brick or a Smart Pro): next the card is opened, which asks for the
	// password. A phase after it says its own words at once
	if (job.action === "drive") {
		$("detail").textContent = p.phase === "fetching" ? WORDS.fetching[1]
			: "From GitHub into one folder on the handheld's card, each file checked against the release's SHA256SUMS.";
		return;
	}
	if (["downloading", "verifying", "reading", "fetching"].includes(p.phase) && p.done === p.total)
		$("detail").textContent = "Your computer may ask for your password to write the card.";
}

function finish(f) {
	const job = state.job || {};
	const zy = $("zyper");
	zy.classList.remove("hop", "tilt");
	const head = $("finished-head");
	head.classList.remove("bad");
	const where = THE[job.device] || "the handheld";
	const yours = job.pico8 ? "your " + p8(job.pico8.version) : "";
	// Only an update's copies (into Bios/PICO-8, and PortMaster's file) are
	// on the card before its write
	const copied = [job.copied && yours, job.pmCopied && "PortMaster's file"].filter(Boolean);
	const onlyCopies = copied.length > 0 && job.action !== "add" && !job.wrote;
	const copiedLine = "Only " + copied.join(" and ") + (copied.length > 1 ? " were" : " was") + " copied.";
	// Where PortMaster's file is now, and what takes it
	const pmDone = " PortMaster's file is in " + PM_FOLDER + ": Install on the Ports shelf's PortMaster takes it, with no Wi-Fi.";
	if (f.ok && job.action === "drive") {
		// The card stays in the handheld: its Flash Drive ends with the eject
		head.textContent = f.ejected ? "The Flash Drive is ejected. You can unplug the cable."
			: "Eject the Flash Drive before you unplug the cable." + (f.eject_error ? " " + f.eject_error : "");
		$("finished-title").textContent = "The update is on the handheld's card";
		$("finished-what").textContent = "On " + where + ", open MENU > System Update and choose Install. "
			+ "Then choose Restart Now. The games, music and saves stay as they are.";
		void zy.offsetWidth;
		zy.classList.add("hop");
	} else if (f.ok) {
		head.textContent = f.ejected ? "The card is ejected. You can take it out."
			: "Eject the card before you take it out." + (f.eject_error ? " " + f.eject_error : "");
		if (job.action === "add") {
			$("finished-title").textContent = job.pico8 && job.portmaster ? "PICO-8 and PortMaster are on the card"
				: job.portmaster ? "PortMaster's file is on the card" : "Your PICO-8 is on the card";
			$("finished-what").textContent = "Put it in " + where + " and turn it on."
				+ (job.pico8 ? " PICO-8 carts open in it now, and Splore is the PICO-8 shelf's first entry." : "")
				+ (job.portmaster ? pmDone : "");
		} else {
			$("finished-title").textContent = job.action === "fresh" ? "ZyperOS is on the card" : "The card is updated";
			$("finished-what").textContent = "Put it in " + where + " and turn it on."
				+ (job.action === "fresh"
					? " Its first start makes the ZYPEROS partition for your games, so it takes a little longer."
						+ (job.pico8 ? " It moves your PICO-8 there too." : "")
					: " The games, music and saves are as they were."
						+ (!job.pico8 ? "" : job.rides ? " Its first start moves " + yours + " to Bios/PICO-8."
							: " Your " + p8(job.pico8.version) + " is in Bios/PICO-8."))
				+ (job.portmaster ? pmDone : "")
				+ (job.pmLater ? " For PortMaster with no Wi-Fi, put the card back here after that first start, and choose "
					+ addName(job.device) + "." : "")
				+ (job.board ? " If the screen stays black, pick another board and install again." : "");
		}
		// This card has them now: the next card gets PICO-8 and PortMaster's
		// file only if they are chosen again
		if (job.pico8) state.pico8 = null;
		if (job.portmaster) state.portmaster = false;
		void zy.offsetWidth;
		zy.classList.add("hop");
	} else if (f.cancelled && onlyCopies) {
		$("finished-title").textContent = "Stopped";
		head.textContent = copiedLine;
		$("finished-what").textContent = "The system on the card is as it was. Go back to try again.";
	} else if (f.cancelled && !job.wrote) {
		$("finished-title").textContent = "Stopped";
		head.textContent = "Nothing was written.";
		$("finished-what").textContent = "The card is as it was. Go back to try again.";
	} else if (f.cancelled) {
		$("finished-title").textContent = "Stopped partway";
		head.textContent = job.action === "fresh" ? "The card has no system on it now."
			: "The card won't start until the update is finished.";
		$("finished-what").textContent = job.action === "fresh" ? "Go back and install again to finish."
			: "Go back and update again. The games, music and saves are still there.";
	} else {
		$("finished-title").textContent = "That didn't work";
		head.textContent = f.message || "Something went wrong.";
		head.classList.add("bad");
		$("finished-what").textContent = job.action === "drive" ? "Nothing of the update is left on the card. Go back to try again."
			: job.wrote ? "Nothing on the card is to be trusted now. Go back and install again."
			: onlyCopies ? copiedLine + " The system on the card is as it was. Go back to try again."
				: "Nothing was written to the card. Go back to try again.";
		zy.classList.add("tilt");
	}
	$("finished-back").textContent = f.ok ? "Done" : "Back";
	state.finishedOk = !!f.ok;
	state.job = null;
	show("finished");
}

$("cancel").addEventListener("click", () => {
	$("cancel").disabled = true;
	$("phase").textContent = "Stopping";
	invoke("cancel");
});
// Done: the next card, for the same handheld. Back (a stop, a problem): the
// review again, every choice as it was
$("finished-back").addEventListener("click", () => {
	if (state.finishedOk) {
		state.cardId = null;
		state.action = null;
		state.step = "card";
		state.reached = FLOW.indexOf("card");
	} else {
		state.step = "review";
	}
	state.eraseFor = null;
	show("main");
	render();
	refresh();
});

// ---- an image or a PICO-8 zip dropped on the window ----------------------

const isZip = (path) => /\.zip$/i.test(path || "");

function dropEvents(handler) {
	const wv = TAURI && TAURI.webview && TAURI.webview.getCurrentWebview && TAURI.webview.getCurrentWebview();
	if (wv && wv.onDragDropEvent) return wv.onDragDropEvent((e) => handler(e.payload));
	// Plain browser: nothing to drop paths from
}
dropEvents((p) => {
	if (state.screen !== "main") return;
	if (p.type === "enter" && p.paths && p.paths.length)
		$("drop-what").textContent = isZip(p.paths[0]) ? "Drop your PICO-8 zip to use it" : "Drop the card image to use it";
	if (p.type === "enter" || p.type === "over") $("drop").hidden = false;
	else $("drop").hidden = true;
	if (p.type !== "drop" || !p.paths || !p.paths.length) return;
	// A .zip is the player's PICO-8; an .img or .img.xz the card image
	if (isZip(p.paths[0])) usePico8(p.paths[0]);
	else useImage(invoke("check_image", { path: p.paths[0] }));
});

// ---- the installer's own update ------------------------------------------
//
// One look on open (installer_update). Nothing shows while it runs, when this
// is the newest installer, or when GitHub can't be asked: a notice, never in
// the way. A newer one is a chip in the header:
// - "Update to 1.0.7" where the installer can replace itself (macOS, Windows):
//   it downloads the new one and checks its signature ("Downloading 1.0.7 ·
//   42%", a line under the words), then waits for "Restart to update", so it
//   never restarts under the hand. That click puts the new one in place and
//   opens it.
// - "Installer 1.0.7 is out" where it can't (Linux's packages; a Mac app
//   macOS runs from a read-only copy, when the original can't be found): the
//   releases page, as before.
// - An update that didn't work says so, and its click is the releases page
//   too.
// Never during a write: the chip is hidden on the working screen, and the app
// refuses to restart while a card is being written.

const update = { state: null, version: null, part: null, error: null, why: null };

function renderUpdate() {
	const chip = $("newer");
	const u = update;
	chip.hidden = !u.state || state.screen === "working";
	if (!u.state) return;
	const v = u.version;
	chip.classList.toggle("ready", u.state === "ready");
	chip.classList.toggle("failed", u.state === "failed");
	chip.classList.toggle("loading", u.state === "downloading");
	chip.disabled = u.state === "downloading" || u.state === "installing";
	chip.style.setProperty("--part", (u.part || 0) * 100 + "%");
	chip.textContent = {
		available: "Update to " + v,
		downloading: "Downloading " + v + (u.part != null ? " · " + Math.floor(u.part * 100) + "%" : ""),
		ready: "Restart to update",
		installing: "Installing " + v,
		failed: "Couldn't update · Get " + v + " on GitHub",
		page: "Installer " + v + " is out",
	}[u.state];
	chip.title = {
		available: "Downloads ZyperOS Installer " + v + ", checks its signature, then asks to restart into it.",
		downloading: "The card choices still work meanwhile.",
		ready: "ZyperOS Installer " + v + " is downloaded and its signature checked. Restart to use it.",
		installing: "",
		failed: u.error || "",
		page: u.why || "Opens the releases page, to download it.",
	}[u.state];
}

async function downloadUpdate() {
	update.state = "downloading";
	update.part = null;
	renderUpdate();
	try {
		await invoke("download_update");
		update.state = "ready";
	} catch (e) {
		update.state = "failed";
		update.error = String(e);
	}
	renderUpdate();
}

async function restartToUpdate() {
	update.state = "installing";
	renderUpdate();
	render();
	try {
		// Ends this window when it works
		await invoke("restart_to_update");
	} catch (e) {
		// A card being written: the restart waits for it, still offered
		if (/being written/.test(String(e))) update.state = "ready";
		else { update.state = "failed"; update.error = String(e); }
	}
	renderUpdate();
	render();
}

$("newer").addEventListener("click", () => {
	switch (update.state) {
	case "available": return downloadUpdate();
	case "ready": return restartToUpdate();
	case "failed": case "page": return invoke("open_installer_releases");
	}
});
listen("update-progress", (e) => {
	if (update.state !== "downloading") return;
	update.part = e.payload.total ? Math.min(1, e.payload.done / e.payload.total) : null;
	renderUpdate();
});

async function findUpdate() {
	let offer = null;
	try { offer = await invoke("installer_update"); } catch (_) { return; }
	if (!offer) return;
	update.version = offer.version;
	update.why = offer.why || null;
	update.state = offer.in_place ? "available" : "page";
	renderUpdate();
}

// ---- the handheld's model ------------------------------------------------
//
// The handheld the card is for, as zyperos.com shows it, from the site's own
// files: its renderer (3d/pixel2.js), each handheld's model and poster, the
// ZyperOS screen the site puts on it, and the list that frames and lights
// each one (3d/devices.json), all copied from site/ by tools/site-3d.py. On
// the Handheld step each card has its poster, all to scale, and the chosen
// card's picture is its model; no other step has one. In its card it turns
// slowly, as on the site: a drag turns it,
// a hover pauses it, and reduced motion, a hidden window or a model out of
// sight stop it. One canvas and one WebGL context, moved to where the model
// is: three.js and each model are loaded the first time they are needed,
// then kept (pixel2.js's show()). The poster shows until the model draws,
// and stays when the web view has no WebGL or a model can't load: the window
// never waits for it.

const site = {
	// The site's list by id, once it is read; null until then, and when it
	// can't be: the cards have only their names then
	info: null,
	// The view (pixel2.js's mount()) once it is up, and its promise meanwhile
	view: null,
	mounting: null,
	// Handhelds whose model can't be drawn here: their poster stays
	broken: new Set(),
	// The handheld asked for, and the one the view shows
	shown: null,
	drawn: null,
};

// A handheld's poster frame and the body in it, in millimetres, as
// mk/site_devices.py's frame() has them, for the pictures to scale
function frameOf(d) {
	const [pw, ph] = d.model.poster_px;
	const fh = d.model.frame_mm;
	return { fw: fh * pw / ph, fh, bw: d.size_mm[0], bh: d.size_mm[1], ratio: pw / ph };
}
function toScale(el, d) {
	const f = frameOf(d);
	el.style.setProperty("--frame-w", f.fw.toFixed(2));
	el.style.setProperty("--frame-h", f.fh.toFixed(2));
	el.style.setProperty("--body-w", f.bw);
	el.style.setProperty("--body-h", f.bh);
}

// The screen the site's model shows first (site/landing.js, shot()): the
// handheld's own home capture, or the page's own. From pixel2.js's folder
function homeShot(d) {
	const name = (d.swap && d.swap.systems) || "systems";
	return "img/" + (d.captures ? d.captures + "/" : "") + name + ".png";
}

const pickOf = (id) => document.querySelector(`[data-group=device] [data-value="${id}"]`);

// The site's list: each card's poster
async function readSite() {
	try {
		const r = await fetch("3d/devices.json");
		if (!r.ok) return;
		site.info = Object.fromEntries((await r.json()).devices.map((d) => [d.id, d]));
		state.siteTests = Object.values(site.info).filter((d) => d.test).map((d) => d.id);
	} catch (_) { return; }
	for (const b of document.querySelectorAll("[data-group=device] [data-value]")) {
		const d = site.info[b.dataset.value];
		if (!d) continue;
		const shot = b.querySelector(".shot");
		const img = document.createElement("img");
		img.className = "pick-poster";
		img.src = "3d/" + d.model.poster;
		img.alt = "";
		img.draggable = false;
		toScale(shot, d);
		shot.replaceChildren(img);
		b.classList.add("pictured");
	}
	render();
}

// The cards' scale, one for all of them, so they stand to scale with each
// other, and as large as the window lets them be: each card as wide as its
// body at that scale (and its name), wrapping into rows as the line fills
// (style.css's .picks), every picture as tall as the tallest body with a
// little room over it, so the bodies stand on one line in each row. The
// largest scale whose rows all fit between the step's title and the bar
// under it, down to a floor where the step scrolls instead. Again when the
// window's size changes
const PICK_SIDE = 28;    // a card's room either side of its body, px
const PICK_ROOM = 12;    // over the tallest body, px
const PICK_GAP = 12;     // between cards and rows (.picks's gap), px
const PICK_MIN = 120;    // a card's least width, for its name, px
function renderScale() {
	if (!site.info) return;
	const box = document.querySelector("[data-group=device]");
	const shown = [...box.querySelectorAll(".pictured")].filter((b) => !b.hidden);
	const width = box.clientWidth;
	if (!shown.length || !width) return;
	const sizes = shown.map((b) => site.info[b.dataset.value].size_mm);
	const tall = Math.max(...sizes.map((s) => s[1]));
	// What a card has besides its picture: its name, its padding and frame
	const chrome = Math.max(...shown.map((b) => b.offsetHeight - b.querySelector(".pic").offsetHeight));
	// The room: from the cards' top to the bottom of the screen they scroll in
	const screen = $("main");
	const room = screen.getBoundingClientRect().bottom - box.getBoundingClientRect().top - screen.scrollTop
		- parseFloat(getComputedStyle(screen).paddingBottom);
	const cardW = (s, k) => Math.max(PICK_MIN, Math.ceil(s[0] * k) + PICK_SIDE);
	const heightAt = (k) => {
		let rows = 1, line = 0;
		for (const s of sizes) {
			const w = cardW(s, k);
			if (line && line + PICK_GAP + w > width) { rows++; line = w; } else line += (line ? PICK_GAP : 0) + w;
		}
		return rows * (Math.ceil(tall * k) + PICK_ROOM + chrome) + (rows - 1) * PICK_GAP;
	};
	// The largest scale that fits, by halving: from a floor where the step
	// scrolls to a ceiling near the posters' own pixels
	let lo = 0.6, hi = 6;
	if (heightAt(lo) <= room) {
		for (let i = 0; i < 24; i++) {
			const mid = (lo + hi) / 2;
			if (heightAt(mid) <= room) lo = mid; else hi = mid;
		}
	}
	const k = lo;
	box.style.setProperty("--px-mm", k.toFixed(3) + "px");
	box.style.setProperty("--pic-h", Math.ceil(tall * k) + PICK_ROOM + "px");
	shown.forEach((b, i) => b.style.setProperty("--card-w", cardW(sizes[i], k) + "px"));
}
new ResizeObserver(() => renderScale()).observe(document.querySelector("[data-group=device]"));
new ResizeObserver(() => renderScale()).observe($("main"));

// The model is in the chosen card's picture on the Handheld step; nowhere
// else. It shows once that handheld's model has drawn, over its poster
const modelCanvas = document.createElement("canvas");
modelCanvas.id = "model-canvas";
modelCanvas.setAttribute("role", "img");
function renderModel() {
	const id = state.device;
	const d = id && site.info ? site.info[id] || null : null;
	if (!d) {
		for (const b of document.querySelectorAll("[data-group=device] .ready")) b.classList.remove("ready");
		return;
	}
	if (state.screen !== "main" || state.step !== "device") return;
	if (site.shown !== id) {
		site.shown = id;
		modelCanvas.setAttribute("aria-label", d.model.label + " running ZyperOS. Drag it to turn it.");
		drawModel(id, d);
	}
	const host = pickOf(id).querySelector(".shot");
	if (modelCanvas.parentNode !== host) host.append(modelCanvas);
	const ready = site.drawn === id;
	for (const b of document.querySelectorAll("[data-group=device] [data-value]")) b.classList.toggle("ready", ready && b.dataset.value === id);
	// The card's name says it all
	modelCanvas.setAttribute("aria-hidden", "true");
	if (site.view) site.view.setFrameRate(0);
}

async function drawModel(id, d) {
	if (site.broken.has(id)) return;
	const options = { glb: d.model.glb, frameMm: d.model.frame_mm, studio: d.model.studio, shots: [homeShot(d)] };
	try {
		if (!site.view) {
			site.mounting = site.mounting || import("./3d/pixel2.js")
				.then((m) => m.mount(modelCanvas, options));
			site.view = await site.mounting;
		}
		if (!(await site.view.show(options))) return;
	} catch (_) {
		// No WebGL, no import maps, or a model that can't load: its poster
		site.mounting = null;
		site.broken.add(id);
		return;
	}
	if (site.shown !== id) return;
	site.drawn = id;
	renderModel();
}

// Arrow keys go from card to card; Enter or Space chooses the one in focus
document.querySelector("[data-group=device]").addEventListener("keydown", (e) => {
	const step = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1 }[e.key];
	if (!step) return;
	const picks = [...document.querySelectorAll("[data-group=device] [data-value]")].filter((b) => !b.hidden);
	const i = picks.indexOf(document.activeElement);
	if (i < 0) return;
	e.preventDefault();
	picks[(i + step + picks.length) % picks.length].focus();
});


// ---- start ---------------------------------------------------------------

// Which ZyperOS the release row installs, and for which devices, asked once;
// again every half minute while GitHub can't be reached. No release at all:
// the image file is the way, and is chosen.
async function findRelease() {
	try {
		const latest = await invoke("latest_zyperos");
		state.release = latest.version;
		state.devices = latest.devices;
		state.releaseError = null;
	} catch (e) {
		state.releaseError = String(e);
		if (state.source === "release") state.source = "file";
		if (!/no release/.test(state.releaseError)) setTimeout(findRelease, 30000);
	}
	if (state.screen === "main") render();
}

// PortMaster's latest release, for its row: asked once, and again when the
// row is turned on while GitHub hasn't answered
let pmAsked = 0;
async function findPortMaster() {
	const ask = ++pmAsked;
	state.pmError = null;
	try {
		const r = await invoke("portmaster_latest");
		if (ask !== pmAsked) return;
		state.pmRelease = r;
	} catch (e) {
		if (ask !== pmAsked) return;
		state.pmError = String(e);
	}
	if (state.screen === "main") render();
}

listen("progress", (e) => progress(e.payload));
listen("finished", (e) => finish(e.payload));
if (TAURI) TAURI.app.getVersion().then((v) => { $("ver").textContent = v; });
findUpdate();
findRelease();
findPortMaster();
readSite();
for (const d of DEVICES.filter((d) => d.boards)) {
	invoke("boards", { device: d.id }).then((boards) => { state.boards[d.id] = boards; render(); }, () => {});
}
render();
refresh();
setInterval(refresh, 2000);

// ---- demo: the page in a plain browser -----------------------------------

function demo() {
	if (demo.api) return demo.api;
	const handlers = {};
	const emit = (name, payload) => (handlers[name] || []).forEach((h) => h({ payload }));
	const q = new URLSearchParams(location.search);
	// ?no3d: a web view with no WebGL (as WebKitGTK can be), so the cards
	// show each handheld's poster
	if (q.has("no3d")) {
		const get = HTMLCanvasElement.prototype.getContext;
		HTMLCanvasElement.prototype.getContext = function (type, ...rest) {
			return /webgl/.test(type) ? null : get.call(this, type, ...rest);
		};
	}
	// ?more: a started Brick card with PICO-8 and PortMaster's file on it, a
	// new R36S card, a Pixel 2 card whose games partition isn't mounted, a
	// locked card and a handheld's Flash Drive, beside the two; ?flash: the
	// Flash Drive alone, as a handheld on the cable with no card reader shows.
	// ?handheld: its handheld's note on it, a Pixel 2 with 1.1.1 on Stable
	// (?handheld=test for Test, =off for one that takes no update, =brick
	// for a Brick), for Update over Flash Drive
	const hh = q.get("handheld");
	const flash = { id: "disk35", name: "ZYPEROS", size_bytes: 59861106688, reader: "Games partition", locked: false,
		flash_drive: true, device: null, os: null, version: null, games: 0, songs: 0, books: 0, volume: null, started: true,
		handheld: hh === null ? null : { device: hh === "brick" ? "brick" : "pixel2", version: "1.1.1", system: "1.1.1",
			slots: true, test: hh === "test", off: hh === "off"
				? "This handheld's system has no key to check an update with, so it takes none this way. Put its card in a card reader to update it."
				: null } };
	if (flash.handheld) flash.volume = "/Volumes/ZYPEROS";
	const cards = q.has("nocard") ? [] : q.has("flash") ? [flash] : [
		{ id: "disk29", name: "ZYPEROS", size_bytes: 31914983424, reader: "USB3.0 CRW -SD", locked: false, device: "pixel2",
			os: "ZyperOS", version: "0.1.0", games: 142, songs: 380, books: 3, volume: "/Volumes/ZYPEROS", started: true,
				portmaster: false },
		{ id: "disk28", name: "ROMS", size_bytes: 127865454592, reader: "Built In SDXC Reader", locked: false, device: null,
			os: null, version: null, games: 0, songs: 0, books: 0, volume: "/Volumes/ROMS", started: true },
	].concat(!q.has("more") ? [] : [
		{ id: "disk31", name: "ZYPEROS", size_bytes: 63864569856, reader: "Card Reader", locked: false, device: "brick",
			os: "ZyperOS", version: "0.1.0", games: 57, songs: 0, books: 0, volume: "/Volumes/ZYPEROS 1", started: true,
			pico8: "0.2.6", portmaster: true },
		{ id: "disk32", name: "R36SBOOT", size_bytes: 31914983424, reader: "USB Reader", locked: false, device: "r36s",
			os: "ZyperOS", version: "0.1.0", games: 0, songs: 0, books: 0, volume: null, started: false },
		{ id: "disk33", name: "ZYPEROS", size_bytes: 15931539456, reader: "USB Reader 2", locked: false, device: "pixel2",
			os: "ZyperOS", version: "0.1.0", games: 12, songs: 0, books: 0, volume: null, started: true },
		{ id: "disk34", name: "NO NAME", size_bytes: 7948206080, reader: "USB Reader 3", locked: true, device: null,
			os: null, version: null, games: 0, songs: 0, books: 0, volume: null, started: true },
		flash,
	]);
	let stop = false;
	// The R36S's boards for the demo: r36s.rs's BOARDS, as JSON
	const boards = /* r36s-boards */[
		{"id": "not-sure", "name": "Not sure", "group": "common", "panel": null},
		{"id": "v12-panel4", "name": "R36S-V12 · panel 4", "group": "common", "panel": "4"},
		{"id": "v12-panel0", "name": "R36S-V12 · panel 0", "group": "common", "panel": "0"},
		{"id": "v21", "name": "R36S-V21", "group": "common", "panel": "4v22"},
		{"id": "v21-2537", "name": "R36S-V21 2537 or 2547", "group": "common", "panel": "4"},
		{"id": "v22", "name": "R36S-V22", "group": "common", "panel": "4v22"},
		{"id": "v30", "name": "R36S-V30", "group": "common", "panel": "4v22"},
		{"id": "plus-v20", "name": "R36S Plus-V20", "group": "common", "panel": "plus"},
		{"id": "rgb20s", "name": "Powkiddy RGB20S", "group": "common", "panel": "rgb20s", "parts": "rgb20s"},
		{"id": "hl-r36h-v20", "name": "HL-R36H-V20", "group": "common", "panel": "4", "handheld": "r36h"},
		{"id": "hl-r36h-v21", "name": "HL-R36H-V21", "group": "common", "panel": "4v22", "handheld": "r36h"},
		{"id": "y02", "name": "R36S-Y02", "group": "other", "panel": "0"},
		{"id": "r36xx-v21", "name": "R36XX-V21", "group": "other", "panel": "4v22", "parts": "r36xx"},
		{"id": "rk3326-d3", "name": "RK3326-D3", "group": "other", "panel": "4"},
		{"id": "v1p3a", "name": "R36S-V12 Variant 1 · Panel 3 A", "group": "clone", "panel": null, "clone": "v1p3a"},
		{"id": "v1p8a", "name": "R36S-V12 Variant 1 · Panel 8 A", "group": "clone", "panel": null, "clone": "v1p8a"},
		{"id": "v2p1", "name": "R36S-V12 Variant 2 · Panel 1", "group": "clone", "panel": null, "clone": "v2p1", "tested": true},
		{"id": "v2p1a", "name": "R36S-V12 Variant 2 · Panel 1 A", "group": "clone", "panel": null, "clone": "v2p1a"},
		{"id": "v3p3", "name": "R36S-V12 Variant 3 · Panel 3", "group": "clone", "panel": null, "clone": "v3p3", "tested": true},
		{"id": "v3pa", "name": "R36S-V12 Variant 3 · Panel A", "group": "clone", "panel": null, "clone": "v3pa", "tested": true},
		{"id": "g80p8", "name": "G80C-MB or G80CA-MB · Panel 8", "group": "clone", "panel": null, "clone": "g80p8", "tested": true},
		{"id": "g80p9", "name": "G80C-MB or G80CA-MB · Panel 9", "group": "clone", "panel": null, "clone": "g80p9"},
		{"id": "eep1", "name": "R36S-V12 EE clone · Panel 1", "group": "clone", "panel": null, "clone": "eep1"},
		{"id": "k36p1", "name": "K36 · Panel 1", "group": "clone", "panel": null, "clone": "k36p1"},
		{"id": "k36p4", "name": "K36 · Panel 4", "group": "clone", "panel": null, "clone": "k36p4"},
		{"id": "ultrav1", "name": "R36 Ultra · V1", "group": "clone", "panel": null, "clone": "ultrav1"},
		{"id": "ultrav2", "name": "R36 Ultra · V2", "group": "clone", "panel": null, "clone": "ultrav2"},
		{"id": "panel-0", "name": "Panel 0", "group": "panel", "panel": "0"},
		{"id": "panel-1", "name": "Panel 1", "group": "panel", "panel": "1"},
		{"id": "panel-2", "name": "Panel 2", "group": "panel", "panel": "2"},
		{"id": "panel-3", "name": "Panel 3", "group": "panel", "panel": "3"},
		{"id": "panel-4", "name": "Panel 4", "group": "panel", "panel": "4"},
		{"id": "panel-4v22", "name": "Panel 4v22", "group": "panel", "panel": "4v22"},
		{"id": "panel-plus", "name": "Panel Plus (720x720)", "group": "panel", "panel": "plus"}
	]/* /r36s-boards */;
	$("ver").textContent = q.get("ver") || "1.0.6";
	demo.api = {
		listen: (name, h) => { (handlers[name] = handlers[name] || []).push(h); return Promise.resolve(); },
		invoke: (cmd, args) => {
			switch (cmd) {
			case "list_cards": return Promise.resolve(cards);
			// ?release for a release to download, the Pixel 2's only; with
			// ?brick, the Brick's too
			case "latest_zyperos": return q.has("release")
				? Promise.resolve({ version: "0.1.0", devices: q.has("brick") ? ["pixel2", "brick"] : ["pixel2"] })
				: Promise.reject("ZyperOS has no release to download yet. Choose an image file instead.");
			// ?update=available (or page, for Linux's chip) shows a newer
			// installer; downloading, ready, installing and failed show that
			// state and stay in it, for a look at each
			case "installer_update": {
				const u = q.get("update");
				if (!u) return Promise.resolve(null);
				if (["downloading", "ready", "installing", "failed"].includes(u)) {
					setTimeout(() => {
						Object.assign(update, { state: u, part: 0.42,
							error: "The download's signature didn't match ZyperOS's key, so it wasn't used." });
						renderUpdate();
						render();
					});
				}
				return Promise.resolve({ version: "1.0.7", in_place: u !== "page" });
			}
			case "download_update":
				return new Promise((resolve) => {
					const total = 6.1e6;
					let done = 0;
					const tick = () => {
						done = Math.min(total, done + total / 25);
						emit("update-progress", { done, total });
						if (done < total) setTimeout(tick, 80); else resolve();
					};
					tick();
				});
			case "restart_to_update":
				setTimeout(() => { location.search = q.has("release") ? "?release" : ""; }, 700);
				return new Promise(() => {});
			// PortMaster's latest release; ?pm=offline for GitHub not answering
			case "portmaster_latest": return q.get("pm") === "offline"
				? Promise.reject("Couldn't reach GitHub, where PortMaster is downloaded from: no network")
				: Promise.resolve({ version: "2026.11.17-0700", bytes: 663978984 });
			// ?zip=windows for a zip that isn't the Raspberry Pi one
			case "pick_pico8":
				return Promise.resolve("/tmp/pico-8_0.2.7_" + (q.get("zip") === "windows" ? "windows" : "raspi") + ".zip");
			case "check_pico8": {
				const name = args.path.split("/").pop();
				return new Promise((resolve) => setTimeout(() => resolve(/windows/.test(name)
					? { path: args.path, name, version: "", refused: "This is PICO-8 for Windows. Choose the Raspberry Pi zip: only it has pico8_64, the build the handheld runs." }
					: { path: args.path, name, version: "0.2.7", refused: null }), 600));
			}
			// ?r36s: the image file is the R36S's test card; ?image=smartpro,
			// the TrimUI Smart Pro's (a device offered only for its file);
			// ?image=brickpro, a Brick image that carries the TrimUI Brick
			// Pro (offered for it); ?image=bad, a file that isn't ZyperOS's
			case "pick_image": case "check_image":
				if (q.get("image") === "bad")
					return Promise.reject("photo.img isn't a ZyperOS card image: it has no ZyperOS boot partition.");
				if (q.get("image") === "brickpro")
					return Promise.resolve({ path: "/tmp/ZyperOS-v0.1.0-brick.img.xz", name: "ZyperOS-v0.1.0-brick.img.xz",
						file_bytes: 92e6, image_bytes: 1610612736, device: "brick", carries: ["brickpro"], checksum: true });
				if (q.get("image") === "smartpro")
					return Promise.resolve({ path: "/tmp/ZyperOS-v0.1.0-smartpro.img.xz", name: "ZyperOS-v0.1.0-smartpro.img.xz",
						file_bytes: 90e6, image_bytes: 1610612736, device: "smartpro", checksum: false });
				return Promise.resolve(q.has("r36s")
					? { path: "/tmp/ZyperOS-v0.1.0-r36s.img.xz", name: "ZyperOS-v0.1.0-r36s.img.xz",
						file_bytes: 71e6, image_bytes: 1090519040, device: "r36s", checksum: true }
					: { path: "/tmp/ZyperOS-v0.1.0-pixel2.img.xz", name: "ZyperOS-v0.1.0-pixel2.img.xz",
						file_bytes: 74e6, image_bytes: 352321536, device: "pixel2", checksum: true });
			// r36s.rs's BOARDS, as the app gives them (its test
			// the_pages_demo_has_the_same_boards keeps the two the same)
			case "boards": return Promise.resolve(args.device === "r36s" ? boards : []);
			case "cancel": stop = true; return Promise.resolve();
			// The release a Flash Drive's handheld takes: 1.1.2 on Stable,
			// 1.1.3-rc.2 on Test; ?offline for GitHub not answering
			case "handheld_release": return q.has("offline")
				? Promise.reject("Couldn't reach GitHub: no network")
				: new Promise((resolve) => setTimeout(() => resolve(args.test ? "1.1.3-rc.2" : "1.1.2"), 400));
			// ?fail=get for a download that fails before anything is
			// written, ?fail=write for a write that fails partway
			case "start": {
				stop = false;
				let phase = 0, done = 0;
				const p8 = args.pico8 ? ["pico8", "pico8check"] : [];
				const pm = args.portmaster ? ["pmcopy", "pmcheck"] : [];
				const closed = CLOSED[args.device] ? ["reading", "fetching"] : [];
				const phases = args.action === "drive" ? (CLOSED[args.device] ? ["fetching"] : []).concat(["downloading"])
					: args.action === "add" ? (args.portmaster ? ["pmdownload"] : []).concat(p8, pm)
					: (args.portmaster ? ["pmdownload"] : []).concat(["verifying"], closed, p8, pm, ["writing", "checking"]);
				const fail = q.get("fail");
				const tick = () => {
					if (stop) return emit("finished", { ok: false, cancelled: true, message: "cancelled" });
					if (fail === "get" && phase === 0 && done > 0)
						return emit("finished", { ok: false, cancelled: false,
							message: "Couldn't download from GitHub: the connection was cut. Check the network and try again." });
					if (fail === "write" && phases[phase] === "writing" && done > 0)
						return emit("finished", { ok: false, cancelled: false,
							message: "The card stopped answering while it was written (Input/output error). Try another reader or card." });
					// PICO-8's two files, PortMaster's file, or the image's bytes
					const total = phases[phase].startsWith("pico8") ? 2 : phases[phase].startsWith("pm") ? 663978984 : 352321536;
					done = Math.min(total, done + (total === 2 ? 1 : total / (phase === 0 ? 8 : 40)));
					emit("progress", { phase: phases[phase], done, total });
					if (done >= total) { phase++; done = 0; }
					if (phase < phases.length) return setTimeout(tick, 120);
					emit("progress", { phase: "ejecting", done: 0, total: 0 });
					setTimeout(() => emit("finished", { ok: true, cancelled: false, message: "", ejected: true, eject_error: "" }), 600);
				};
				setTimeout(tick, 300);
				return Promise.resolve();
			}
			default: return Promise.resolve(null);
			}
		},
	};
	return demo.api;
}
