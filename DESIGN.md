# ZyperOS design

This is the design system for everything ZyperOS puts on a screen: the shelf,
the menus, MP4, the keyboard, the volume bar over a game or a port, the
notices Diatom shows, the loading screen, the tutorial, and the sounds they
make. A screen that is not described here is described by the nearest thing
that is, and then it is added here.

Every value in this document has a name, and the code uses the name. The
tables marked *generated* are written by `tools/designdef.py`, which is the
one place a value is typed; `make design` writes them here, into
`src/design.h` for the launcher, Diatom's overlay and portkeys, and into
`docs/design/mock/tokens.js` for the mock kit. `make check` fails when any of
those disagree, and when a text color falls under the contrast it is owed.
To change a value, change `tools/designdef.py`, run `make design`, and say
why in the commit.

The choices here were made by me on 2026-11-04 in the first design lab,
from options drawn on live screens: two themes,
**Beard** (light, the default) and **Salt & Pepper** (dark); focus as an
accent fill; Lexend; soft corners; snappy motion; Zyper as a companion; soft
interface sounds; and a full reward in the tutorial. Where this document
settles something the lab did not ask about, it says so and gives the reason.

---

## 1. Principles

1. **The games are the content; the system is the frame.** Color, light and
   motion belong first to the shelf of covers. The chrome around them is
   quiet greys and one accent, so a cover never competes with a button.
2. **Every press is answered in the next frame.** A move moves, a press
   presses, a dead row says why it is dead. Nothing waits in silence, and a
   press nobody can act on still gets a sound and a reason.
3. **One meaning per color.** Lime is ZyperOS: the focus, the chrome that is
   the system's, success. A system's color is that system's. Warm is light,
   pink is love, red-orange is a warning. A color is never borrowed for
   decoration.
4. **Motion says where something came from and where it went.** It is
   short, it starts from wherever the thing is now, a new press redirects it
   rather than queuing behind it, and it never makes anyone wait for it.
5. **Built for a 640x480 panel at arm's length.** Everything is designed in
   the launcher's 1024x768 space and shown at 0.625. Text is never smaller
   than 37 units (23 panel pixels) and always meets its contrast; marks meet
   theirs.
6. **Say it plainly.** Short words, the button's own name, the state in the
   value column rather than a row that vanishes (src/sys_menu.c says why).
7. **Zyper is the warmth, and he is rationed.** He is at the moments that
   matter and in the corner of the menus, never in the way of a game.
8. **Nothing is cut off.** Truncation destroys information (src/ui.h); text
   that does not fit scrolls.

---

## 2. Canvas

| | |
|---|---|
| Design space (the canvas) | At least 1024 x 768 units on every handheld, the 4:3 block every screen is made in; a panel wider than 4:3 makes it wider, a narrower one taller, to the grid: 1024 x 768 on 4:3, 1368 x 768 on 16:9, 1024 x 1024 on 1:1 (`ZYPEROS_SCREEN_W/H`, `src/canvasfit.h`). A screen takes its places from the canvas's edges, middle, columns and rows, never from a typed 1024 or 768 |
| GKD Pixel 2 panel | 640 x 480 shown, 0.625 px per unit; the panel is 480x640 portrait mounted turned, and the picture is turned onto it (`plat_save_screen`, plastron's SDL patch) |
| TrimUI Brick | 1024 x 768, 1 px per unit |
| TrimUI Smart Pro | the 1368 x 768 canvas on its 1280 x 720 panel (turned by its kernel), 0.9375 px per unit; no bars |
| R36S Plus | the 1024 x 1024 canvas on its 720 x 720 panel, 0.703 px per unit; the R36S's image carries it (`config/handhelds`) |
| Grid | 8 units, which is exactly 5 panel pixels; 4 units for fine steps |
| Screen inset | 24 units from every edge for text and marks |

Programs that do not draw in the design space - Diatom's overlay, portkeys -
draw at 0.625 directly, from the same tokens.

**The room a taller canvas adds** (1:1's 256 units under the 4:3 block) goes
where each part of a screen already says it belongs, never to a gap:

- The top bar stays at the top, and the key hints and a page's foot at the
  bottom (`canvas_foot_y`).
- A list or a grid shows more rows, each row and cell the size it is on
  4:3: the game list (12 rows on 1:1), the shelf's grid (a third row), the
  home's grid, Downloads, the Scraper's systems, Storage, a MENU panel.
  Never more empty space under the last row.
- A piece made as one composition - the shelf's covers and name, the home's
  still and row, the tour's stage, the charging and low-battery screens, a
  port's loading screen, the in-game menu's save slots - moves to the
  middle as one (`canvas_row_y`).
- A page keeps its header at the top and its foot at the bottom; its body
  has the room between them, as a 4:3 page with a shorter body does.

`check-i18n-shots` holds it: each English shot on the R36S Plus against the
same shot on the R36S, the plain band at each edge growing by at most half
the added height.

---

## 3. Color

### 3.1 Themes

**Beard** is the light theme and the default for a new device: the white of
Zyper's beard as the ground, charcoal text, lime as a fill with dark text on
it. **Salt & Pepper** is the dark theme: Zyper's coat as the whole UI, the
charcoal of his nose and eyes as the ground (the same 17,19,16 the power-off
screen has always cleared to, so the two grounds of ZyperOS become one), the
dark cap for surfaces, beard white for text.

MENU > Appearance chooses: **Light**, **Dark**, or **Auto**, which is Dark
in Night Mode's Night Hours by the handheld's clock (21:00 to 7:00 as they
ship) and Light the rest of the day (11.42). *(The setting's name is this
document's call; Auto's hours are the Night Hours since 1.1.0.)* A shelf shows its games as a row of covers, a grid of them
(11.47) or a list of names (11.39), each in one style.

### 3.2 Roles

Each role has one value per theme. Code asks for the role, never the value.

<!-- generated:colors -->
*Generated by tools/designdef.py.*

| Role | Beard (light) | Salt & Pepper (dark) |
|---|---|---|
| **ground** | `#e6e4da` | `#111310` |
| **surface** | `#f5f4ee` | `#1d201e` |
| **raised** | `#d9d7cc` | `#303433` |
| **edge** | `#c9c7bc` | `#3a3e3c` |
| **track** | `#cfcdc2` | `#3f4341` |
| **text** | `#1a1c1a` | `#e4e2d8` |
| **text-soft** | `#3d403e` | `#c3c3ba` |
| **text-dim** | `#5a5d5a` | `#969998` |
| **accent** | `#bef23c` | `#bef23c` |
| **on-accent** | `#111310` | `#111310` |
| **accent-ink** | `#476b00` | `#bef23c` |
| **light** | `#9a6200` | `#f2d27a` |
| **favorite** | `#c2557a` | `#de929e` |
| **warning** | `#b23f28` | `#e0705a` |
| **ink** | `#111310` | `#111310` |
| **store-games** | `#2c64c4` | `#6b9ef5` |
| **store-saves** | `#7a4fc4` | `#ae8ef2` |
| **store-art** | `#0e8a86` | `#4fc8c0` |
<!-- /generated:colors -->

- **ground** clears the screen. **surface** is a panel, a card's slab, the
  bar's body. **raised** is a key, a chip, a pressed button. **edge** is the
  3-unit line around a surface. **track** is the unfilled part of a bar or
  rail.
- **text**, **text-soft**, **text-dim** are the three steps of text, as
  before: a list is read at all three at once, so the gaps rank the rows
  (src/ui.h). Unselected live rows are **text-soft**, not dimmed to
  **text-dim**: selection is said by the focus fill, not by dimming the rest.
- **accent** is lime, as a *fill*: the focused row, the selected key, the
  tutorial's check. Text on it is **on-accent**.
- **accent-ink** is lime as a *mark* on the ground: the bar's segments for
  volume, an earned achievement, the progress strip. In Beard it is a darker
  lime, because the fill's lime on a light ground is only 1.3:1.
- **light** is brightness, **favorite** the heart, **warning** low battery,
  errors and the answer that loses what no press brings back (11.3, "A
  question with two answers"): at rest on its **raised** slab, where it is
  large text and owed 3:1 (`LARGE_TEXT_ON`, 4.0:1 in Beard).
- **store-games**, **store-saves** and **store-art** are Storage's bar and
  its legend's dots (11.32), and nothing else.

### 3.3 Accents

| Accent | Is | Never |
|---|---|---|
| lime (**accent**, **accent-ink**) | ZyperOS: focus, the system's chrome, volume, success, earned, MP4 | a system's color, decoration |
| a system's color (systems.cfg) | its shelf's marks and lift and missing-cover fallback | focus, any menu (its heading rule, its frame, its light), source sprite colors, unrelated screens |
| **light** | brightness | anything else |
| **favorite** | the heart | anything else |
| **warning** | low battery, an error a row reports, an answer that cannot be undone (11.3) | emphasis |

*This document's calls, from the audit (2026-11-04):* MP4 is no longer its
own green (0x9CD345 sat a few degrees from Zyper's lime and the two could not
be told apart); it uses lime like the rest of the system. Volume is lime in
both themes (Salt & Pepper is one-accent), and an earned achievement is lime
where it was cyan. Cyan leaves the system.

A system's color on the Beard ground is mixed a quarter of the way toward
**text** before it is used as a mark (a rail), so a yellow
like Game Boy Color's still reads on a light ground. Source console sprites
and game covers are never recolored for a theme. Their dark outlines remain
opaque. Focus uses Highlight's mark (3.5), size and text, not a tint of the art.

### 3.4 Scrims

| Scrim | Dark | Light | Under |
|---|---|---|---|
| **scrim.menu** | ink at 47% | ink at 28% | every menu, keyboard and one-line message over the shelf |
| **scrim.game** | ink at 73% | ink at 73% | the paused game under the in-game menu, save slots, achievements |

Two levels, not four. The game keeps the heavy one in both themes because a
game is content, not part of the theme. *(The audit found 120, 150 and 185
for these; the keyboard's 150 becomes **scrim.menu**, and the in-game menu,
which used the shelf's 120 over a paused game, gets **scrim.game** like the
slots beside it.)* "Could not start" and "Connect to Wi-Fi first." panels, which
drew with no scrim at all, get **scrim.menu**.

### 3.5 Your look

MENU > Display > Theme (11.42) changes six things, and nothing else: the
**accent**, one of ten, the same in both themes; a **background tone** for
each theme; the **folders' color**, each system's own or one of the ten
accents for every folder; **corners**, rounded or square; **Highlight**, how
the item in focus is marked on the home and the shelves; and **Zyper**, on
or off. Each starts as the themes ship: lime, Warm (Beard's ground) and
Black (Salt & Pepper's), System Colors, rounded, Bar, and Zyper on. *(My picks
for the first version, 2026-11-12; the folders' color in 1.0.6 rc.3: per
system, or one custom color for all.)*

<!-- generated:look -->
*Generated by tools/designdef.py.*

| Accent | Fill | Tone | Beard (light) | Salt & Pepper (dark) |
|---|---|---|---|---|
| **Lime** (as it ships) | `#bef23c` | **1** | Warm `#e6e4da` | Black `#111310` |
| **Green** | `#5ee08a` | **2** | Neutral `#e3e3e1` | Deep Blue `#0e1526` |
| **Teal** | `#3fd4c0` | **3** | Cool `#dde2e7` | Dark Grey `#1e2120` |
| **Blue** | `#74b0ff` | | | |
| **Purple** | `#b59bff` | | | |
| **Pink** | `#ff94c8` | | | |
| **Red** | `#ff7a70` | | | |
| **Orange** | `#ffa04d` | | | |
| **Yellow** | `#ffd84d` | | | |
| **Silver** | `#d3d5cf` | | | |
<!-- /generated:look -->

- The accent is the **accent** role, the focus fill, with its text, the
  **on-accent**, ink or the beard's white, whichever has more contrast on it.
  **accent-ink** is the accent walked darker in Beard (or lighter in Salt &
  Pepper) in OKLab until it is 4.5:1 on **ground** and **surface** and 3:1
  on **track**, as lime's own was chosen.
- A tone is the **ground**. The surfaces (**surface**, **raised**, **edge**,
  **track**) keep their lightness steps from the theme's own ground and take
  the tone's tint, **surface** at seven tenths of it; the three text roles
  keep their lightness, lean a third of the way to the tint, and are walked
  until each is 4.5:1 on **ground** and **surface** again; **light**,
  **favorite** and **warning** keep their own colors, walked only if a tone
  would take them under their contrast. src/look.c works the theme out once,
  when a setting changes, and every screen draws from it as from the tokens;
  the first accent and the first tones give back the tokens exactly.
  tools/look-check.c holds every combination, ten accents by three tones in
  each theme, to 3.2's contrasts.
- **Folder Color** is the color a folder is drawn in where a system's color
  was (look_folder_rgb): the shelf's folders of games, their cards and the
  list's small folders (11.39), and the consoles' folders' tiles on the File
  Transfer page. **System Colors** gives each its system's own, as before
  the row; an accent gives every folder that accent's fill, a system with no
  color too. A system's own marks, its lift, its light and a game's card keep
  the system's color whatever the row says. It is no theme of its own
  (`theme_at` is the tokens' while the colors are as they ship), but it is
  a look of its own: `look_id` counts it, so a card drawn in another folder
  color is drawn again.
- **Square** takes every radius under a pill's to 0: panels, the focus fill,
  keys, chips, Highlight's ring. A pill stays a pill (the bar, a button
  glyph, the bar under a tab, Highlight's bar), a circle a circle, and covers
  keep their own corners.
- **Highlight** (src/ds/focus.h; my picks in the focus lab, 2026-11-19: the
  player picks the mark in the theme settings, none, a bar, a border or
  more; and the grid's focus made more polished, down to the details) marks the item in focus on the home (Spotlight,
  Gallery, the Grid) and the shelves (the Covers row, the Grid, the List)
  one of four ways. Menus, option lists, the keyboard and the in-game menu
  keep their fill whatever it says.
  - **Bar**, as it ships: the item grows a little on a soft lift, and a
    pill of **accent-ink**, focus-bar-w x focus-bar-h, sits focus-bar-under
    under it (a system's under its name); on a row, the fill as always. On
    the Covers row it gives way to the video snap's wait bar while that
    fills, in the same place: both mark the cover. *(Until 1.1.0 the Covers
    row's sat 16 lower, under the wait bar's place, and a name long enough
    to reach the screen's middle ran into it.)*
  - **Border**: a ring of **accent-ink** round it, focus-ring wide past a
    gap of focus-gap of ground, its corners the item's own plus the gap and
    the ring, so the curves are parallel; on the home Grid round a
    **surface** card under the system and its name; on a row, inside it.
  - **Lift**: it grows more and rises on a deeper lift; a cover gets one
    light across it as it lands (the **sheen** token, once).
  - **None**: no mark; it grows, and on a row its name stands in a little.
  In every one the items out of focus step back, drawn a fifth of the way
  toward the ground (a system's still at 70%); names and their words keep
  their contrast. Every mark sits on whole panel pixels (src/focusgeo.h):
  the Pixel 2 shows the 1024 x 768 picture through linear filtering at
  0.625, so a mark is laid out in its pixels - the ring and the gap 2 each,
  3 and 3 on the Brick - and each pixel edge is drawn at the unit that lands
  cleanest, and the focused item grows to where its edges and its marks'
  land exact; check-focusgeo holds them to the filter. Every item has a 1-pixel
  hairline inside its edge (ink at 16%, white at 10% on Salt & Pepper), so
  very light art on Beard and very dark art on Salt & Pepper keep an edge.
  The grow, the lift and the name's color move with each item's weight in
  the focus's glide, and the mark glides from where it is, all in
  **ms.quick** on **out**: one motion, nothing drawn twice. It costs no
  frame: each mark is a few rects, the lift is the textures the lifts
  already have, tinted, and a system's soft shadow is made once as its still
  arrives.
- **Zyper off** takes him out of the menus' corner, the song pop-up (11.22),
  the achievement notice (11.7), the Flash Drive pages and the Scraper page (the heading then
  starts where the tiles do). He stays where he is the moment itself:
  the boot, the loading loop, the tutorial, Getting hot, the battery and the
  charging screens.
- The bar over a game and over a port follows the look too: the launcher
  writes its colors into the theme file beside the theme's word (themefile.h).
- Pink, red, orange and yellow sit near **favorite**, **warning** and
  **light**. Those keep their own colors, so the heart, a warning and the
  brightness bar are still themselves.

---

## 4. Type

Lexend, the whole UI, in two weights: **Regular** for everything, and
**SemiBold** for the name under the cursor (the **title** role). Lexend was
drawn for reading speed; at the same size as the Josefin Sans it replaces it
sets the launcher's words about 8% wider (4 to 19% over 54 of its strings,
measured 2026-11-04) and its x-height is a quarter taller, so it reads larger
at the panel's 23 pixels.

The two weights are two files in one folder, `menu.ttf` (Regular) and
`title.ttf` (SemiBold). Regular keeps the name it always had, so plastron
picks it up without a change; SemiBold is found beside it, and Wi-Fi File Transfer's
page loads both. `menu.ttf` serves the UI, the in-game menu, the titles the
launcher draws into the cards it generates (src/ui.c) and tools/gensingles.py;
`title.ttf` serves the title role, Wi-Fi File Transfer's bold and the names on
the home and games screens. A card without `title.ttf` draws the
title in Regular, and the launcher says so once on stderr. Both files are
under the SIL Open Font License (`res/fonts/OFL.txt`).

Lexend has no Chinese or Japanese. In **简体中文** and **日本語** (11.30)
every role is drawn in **Noto Sans SC** or **Noto Sans JP**, Regular for
all but the title and Bold for the title (their static cuts have no
SemiBold), `zh-menu.otf`, `zh-title.otf`, `ja-menu.otf` and `ja-title.otf`
beside `menu.ttf`: tools/cjkfont.py's cuts to the first level of GB 2312 or
of JIS X 0208's kanji, the kana, and every character ZyperOS writes, 700 to
830 KB a weight (`res/fonts/OFL-NotoSansSC.txt`, `OFL-NotoSansJP.txt`). Two
faces, since the two write some of the same characters differently. A set
opens the first time its language or text is drawn and stays open; nothing
else changes. A line with characters its face lacks is drawn in the first of
its role's faces that has them all (the set that is on, then Japanese's for
kana, Chinese's otherwise), placed by the capitals of the face it was asked
in (src/ui.c, `face_for`), so 简体中文 and 日本語 read in an English menu and
a game named in either is not boxes. A face of no role, opened at a size of
its own (home.c's page faces: the bar's song, the cassette's label, the
grid's names; `ui_face_at`), looks the same way among the Chinese and
Japanese cuts of its size and weight, opened the first time a line needs one:
`ui_face_open` keeps each face's size and cut for it. Until 2026-11-23 it
drew such a line in Lexend, and a Japanese song title in the top bar was
all boxes (Discord; `make check-cjkface`). The button letters
and the cards the launcher draws stay Lexend in every language: they are
marks. Measured on an M3 against Lexend (2026-11-07): 1 ms to open the eight
sizes, 0.5 MB more memory, and a new line of Chinese about six times
Lexend's time the first time it is drawn, then cached like any line.

Four characters no face here has are drawn as shapes, wherever they come
from: the arrows **←**, **↑**, **→** and **↓** (U+2190 to U+2193), in the
text's color at a capital's height, as the PlayStation's faces are
(`src/padglyph.h`, ui.c's shape marks). Lexend, the Noto cuts and Caveat
have none, and a core's own words carry them: mGBA names its Game Boy Color
palettes for the d-pad and the button held at the boot, **GBC Gray ←B**,
which Core Settings (11.65) drew as an empty box. *(1.1.1;
`make check-textarrows`, i18n shots `coreopts-page-arrows` and
`coreopts-page-arrows-up`.)* The words stay the core's: no core's labels
are rewritten.

One place is handwritten: MP4's tape labels (11.64), the song and the line
under the window, in **Caveat** SemiBold, `hand.ttf` beside `menu.ttf`
(tools/handfont.py's static cut of Google Fonts' variable Caveat, SIL Open
Font License, `LICENSES/OFL-Caveat.txt`), at 1.3 times the Lexend role it
stands for, where their small letters meet. Caveat writes Latin and
Cyrillic; a line in it draws what Caveat has not run by run, on Caveat's
baseline, in Lexend at the size whose x-height meets it, or where it is
Chinese or Japanese in Noto, one cut for the line's ideographs as above
(src/ui.c, `ui_hand_face`): a song in any language is itself on the
label, never boxes. Everything else on the tape (the times, its place,
the pause's word, the print) stays Lexend.

<!-- generated:type -->
*Generated by tools/designdef.py.*

| Role | Size | Weight | For |
|---|---|---|---|
| **title** | 60 (38 px on the Pixel 2) | SemiBold | the name under the cursor; screen titles |
| **label** | 55 (34 px on the Pixel 2) | Regular | menu headings, the keyboard's title, a notice's body |
| **menu** | 49 (31 px on the Pixel 2) | Regular | menu rows, keys, a game's details |
| **meta** | 37 (23 px on the Pixel 2) | Regular | menu captions and secondary text on detailed screens |
| **chrome** | 24 (15 px on the Pixel 2) | Regular | home and games headers, status and footer legends |
| **support** | 28 (18 px on the Pixel 2) | Regular | home counts, compact game metadata, and the action beside its button glyph (action 27 and support 29 until 1.0.6) |
| **game-title** | 37 (23 px on the Pixel 2) | SemiBold | the full game name below its cover row: meta's size, title's weight; its lines 40 apart (38 and 44 until 1.0.6) |
| **card** | 71 (44 px on the Pixel 2) | Regular | the title drawn into a generated card (512 px wide) |
| **clock** | 120 (75 px on the Pixel 2) | SemiBold | MP4's Classic look: the time played, large; digits only, so Lexend in every language |
| **cell** | 22 (14 px on the Pixel 2) | SemiBold | the battery's charge inside its mark in the top bar (11.12): digits 16 units tall, the most the mark's 30 holds; digits only, so Lexend in every language (18 and 13 tall until 1.1.2-rc.1) |
| **topbar** | 30 (19 px on the Pixel 2) | Regular | the top bar's time left beside the battery (11.12): chrome's 24 and a quarter more (chrome until 1.1.2-rc.1) |
| **topbar-clock** | 35 (22 px on the Pixel 2) | Regular | the top bar's clock (11.12): the action's 28 and a quarter more (action until 1.1.2-rc.1) |
<!-- /generated:type -->

- Text is placed by its capitals, not its em box: centered on them in a row,
  a key or a band (`ui_cap_y`), and a line given the top of its line has them
  two fifths of an em down (`ui_line_y`). A role's line is its size, an em
  (`ui_font_line`), not the face's line skip: Lexend's ascent is a whole em,
  a quarter of it room for accents, and a menu row of 1.5 skips would be 93
  where the mock's is 77.
- **Tiếng Việt** is Lexend's too, every letter and both its marks: its
  capitals with two marks over them (**Ấ**, **Ể**, **Ỗ**, a circumflex or a
  breve with a tone over it) are the only letters that stand over that
  em, 1.05 to 1.08 of it. SDL_ttf draws a line with one lower in its
  surface by the rows they stand over, so `ui_text` lifts the line by them
  (`ui_text_overhang`): it stays on its baseline beside the others, and the
  marks stand over the top of its line, never cut, in a marquee too
  *(2026-12-12; `make check-textmarks`)*.
- Digits that change while on screen are tabular (`ui_text_tabular`).
- **Title Case** for headings, menu rows and named choices ("Audio Output",
  "Light"), a switch's "On" and "Off" among them (Developer Mode, Wi-Fi
  and Bluetooth, Swap Screens, 2026-11-12, first in the Developer Mode
  row). **A capital first** for status words in
  the value column ("Not connected", "Needs Wi-Fi", "Never"), as every value
  there begins (2026-11-17, all of them; a name keeps
  its own case, a number begins as it begins). **Sentence case** for lines and
  messages ("Press A to open the game you are on.").
- No italics, no letter spacing, no all-caps except button names, which are
  written as printed on the handheld: A, B, X, Y, L1, R1, L2, R2, START,
  SELECT, MENU, VOL+, VOL-, POWER.

---

## 5. Space and layout

- Positions and sizes are multiples of 8 units where a value is new; the
  values below that are not (the rail's 23) are kept for the reason in the
  code beside them.
- The menu panel is laid out from two tokens on the grid, **menu-row** 72 and
  **menu-pad** 56 (45 and 35 whole pixels on the Pixel 2; 1.5 menu lines and
  0.75 of that until 1.0.6), and the rest follows them (label-to-value gap a
  row, heading `line(label) + pad`). The keyboard's padding is the same
  token.
- The standard panel is 800 units wide, centered. Content is never wider than
  the screen less two insets and two paddings.
- The rail is the bar's 8 units, 23 from the bottom (or left) edge, inset 90
  at both ends; its marker is at least 18.

<!-- generated:space -->
*Generated by tools/designdef.py.*

| Token | Units | For |
|---|---|---|
| **grid** | 8 | the step for anything new; 5 panel pixels |
| **inset** | 24 | text and marks from every screen edge |
| **panel-w** | 800 | the standard menu panel's width |
| **bar** | 8 | the rail, a progress bar: on the grid (6 until 1.0.6) |
| **rail-inset** | 23 | the rail from the bottom edge |
| **rail-ends** | 90 | the rail's inset at both ends |
| **rail-min** | 18 | the rail marker's least length |
| **level-mark** | 42 | the volume and brightness bar's mark: its middle, in from the pill's left end |
| **boost-gap** | 12 | the bar's gap at the top, its thin mark in the middle, before the boost cells |
| **boost-charge-w** | 36 | the bar's charging cell before the boost opens, wide... |
| **boost-charge-h** | 30 | ...and tall: big, so its fill is easy to see |
<!-- /generated:space -->

### The system (round 3)

One way every screen is spaced, so every screen feels like one launcher, and
one way it is laid out, so a longer language or a second row of keys moves
the layout instead of landing on a word.

- **The grid.** 8 units, exactly 5 pixels on the Pixel 2, for every position
  and every distance between parts; 4 and 12 only inside a component (a
  glyph to its word). On the Brick and the Brick Pro every unit is a whole
  pixel anyway. Strokes (a rule, a frame, a ring) are hairlines and keep
  their widths.
- **The scale.** 8, 16, 24, 32, 40, 48, 64.
- **The roles** a screen keeps everywhere, in `src/ds/layout.h`: **margin**
  64 (content from the sides), **header** 72 (the top bar's band; content
  starts a **section**, 24, under it), **related** 8 (things that go
  together), **foot-inset** 32 (the keys' foot from the screen's: one row's
  middle at 720), **foot-gap** 24 (content over the keys keeps at least
  this), **caption-inset** 40, **list-row** 72, and each type's line as a
  box (**line-title** 72 down to **line-chrome** 32).
- **Corners nest.** A shape inside another keeps their corners concentric:
  inner radius = outer radius - inset, as a row's fill in a panel does.

**The layout engine** (`src/ds/flex.h`). A screen builds a small tree of
boxes each frame - columns and rows with padding, gaps, alignment, grow and
shrink, a row that wraps, a kept aspect (a leaf's: a picture, a cover),
sizes in whole steps (a list's rows) - its leaves measured with the real
font and line breaks of the language that is on, solves it, and draws each
part in its box. Integer units, no allocation. When something needs more
room, the rules give it: a text wraps, the part that grows gives room back,
a single line ellipsizes, and nothing is cut or overlaps (the keys check,
13). `check-flex` holds its rules, a thousand random trees that stay in
their parents the same way every time, and its time (a screen's 14 boxes in
a third of a microsecond on a Mac).

Screens move onto the engine and these roles one at a time, each first with
its pixels unchanged and then with its spacing on a sheet (section 14).
`check-layout-ratchet` (`tools/layout-ratchet.py`) holds the way to one
direction: each source's typed layout numbers (a layout `#define` set to a
number, words at a typed height, a rectangle typed in place) are held to
`tools/layout-ratchet.txt`, which only goes down. A file over its line
fails: its new places come from the engine or a token, or, where a number is
the screen's own with a reason beside it, its line is raised in the same
change, where the review sees it. A file under its line fails until the line
is lowered, so a number taken out cannot come back unseen.

### Layout

Where the launcher's own parts sit: a page's frame (Flash Drive, File
Transfer's page, the Scraper), a panel of tiles or a list, the marks and the
button hints. `tools/designdef.py` writes them into `src/ds/layout.h` as
`DS_PAGE_*`, `DS_TILE_*`, `DS_LIST_*`, `DS_BADGE*`, `DS_MARK_*` and
`DS_HINT*`, beside `src/design.h` (they are the launcher's alone; Diatom and
portkeys carry `design.h`). A screen takes its places from here; a number of
its own says why beside it.

<!-- generated:layout -->
*Generated by tools/designdef.py.*

| Token | Units | For |
|---|---|---|
| **page-zyper-x** | 123 | Zyper's middle beside a page's heading |
| **page-zyper-y** | 168 | his middle's height |
| **page-zyper-h** | 124 | his height there |
| **page-head-x** | 208 | the heading's left beside him (with him off: the inset) |
| **page-head-y** | 168 | a heading on one line: its middle |
| **page-head-step** | 34 | a heading on two lines: each line this far above and under head-y |
| **page-title-y** | 150 | a heading with a smaller line under it: the heading's middle |
| **page-sub-y** | 208 | that smaller line's middle |
| **page-sub-mark** | 32 | a mark before the smaller line |
| **page-body-y** | 256 | where a page's content starts: the heading's band, Zyper in it, is this tall |
| **page-news-drop** | 56 | the first line of words under a page's two tiles: its middle this far under their foot (592) |
| **page-news-step** | 48 | a second line of other words: its middle this far under the first's (File Transfer's Browsers, 640); a sentence on two lines keeps meta's line, 40 |
| **page-line-over** | 40 | the line of marks and words over the keys: its box, a glyph tall, this far over theirs (its middle at 648) |
| **page-line-gap** | 48 | between the line's marks and words |
| **page-line-gap-tight** | 24 | ...where they are wider than the page |
| **foot-y** | 720 | every screen's keys: the last row's middle, 32 from the screen's foot to the glyph's (one foot since 1.0.6; pages had 704, Cover and Video 724) |
| **load-box-w** | 384 | a start's cover: the shelf's focused box it is fitted into |
| **load-box-h** | 328 | ...its height |
| **load-cover-y** | 376 | ...the box's middle, the shelf's, before the zoom's rise |
| **load-rise** | 56 | ...the zoom's rise, as the cover grows to 1.25 |
| **load-name-mid** | 592 | the game's name: its capitals' middle (the lab's line, its top at 560, 64 high) |
| **load-line-w** | 896 | the name's and the line's widest, 64 in from either side |
| **load-bar-w** | 420 | the bar's line under the name, centered |
| **load-bar-y** | 648 | ...its top |
| **load-bar-h** | 8 | ...its height, and twice its ends' radius |
| **load-words-mid** | 690 | the line under the bar: its capitals' middle (its top at 668, 44 high) |
| **load-zyper-w** | 192 | a resume's Zyper, his loading loop's frame: 120 x 116 pixels on the Pixel 2 |
| **load-zyper-h** | 186 | ...its height |
| **load-zyper-y** | 250 | ...its top, centered across |
| **load-resume-mid** | 492 | a resume's line under him: its capitals' middle (its top at 470, 44 high) |
| **video-band-top** | 524 | the Video view's band of covers and keys: its top while it is up |
| **video-step** | 108 | its covers a step apart |
| **video-cover-w** | 90 | a cover's box in the band |
| **video-cover-h** | 120 | ...its height |
| **video-focus-w** | 108 | the focused cover's box |
| **video-focus-h** | 144 | ...its height |
| **video-card-y** | 96 | the name's card at the top left: its top, clear of the header row |
| **video-card-pad-x** | 28 | the card's padding at its sides |
| **video-card-pad-y** | 18 | ...at its top and foot |
| **page-foot-gap** | 40 | between the hints at a page's foot |
| **page-foot-gap-tight** | 20 | ...where they are wider than the page |
| **page-tile-w** | 472 | a page's tile, two side by side from the insets |
| **page-tile-h** | 280 | its height |
| **page-tile-pad** | 32 | its words from its sides |
| **menu-row** | 72 | a menu's row: on the grid, 45 whole pixels on the Pixel 2 (1.5 menu lines, 73, until 1.0.6) |
| **menu-pad** | 56 | a menu panel's padding: 35 whole pixels on the Pixel 2 (3/4 of a row, 54, until 1.0.6) |
| **tab-move-name** | 96 | a tab's turn (L1, R1): the tab names move this far the press's way |
| **tab-move-in** | 64 | ...and the new tab's rows come in from this far, the Controls tab's handheld with them |
| **ctl-side** | 280 | the Controls tab's handheld column: its rows and their focus fill start this far in from the content's left |
| **sc-side** | 192 | Screen Colors' color chart column: its six rows and their focus fill start this far in from the content's left (the design mock, 2026-11-16) |
| **ctl-device-x** | 99 | the handheld's middle from the content's left: half the Pixel 2's drawing at its tab pose, so its left edge is on the heading rule's left end |
| **ctl-device-y** | 458 | the handheld's middle on the screen: one place on every tab and page that has it, as their panel is as tall as the screen allows (the mock's, 2026-11-13) |
| **hud-band** | 152 | On-Screen Stats' band: the screen's strip where the line goes, the line at Far (48) under the level bar (94 + 49) and at the foot; on the grid, 95 whole pixels on the Pixel 2 (150 until 1.0.6) |
| **scale-track** | 16 | the bar's track, its colors the scale's |
| **scale-knob** | 32 | the value's knob, across |
| **scale-mark** | 8 | a mark under the track at an end or a half |
| **scale-zero** | 12 | zero's mark, through the track and this much past it |
| **scale-min-w** | 192 | the least a bar is, so the words beside it stay at most about 313 units |
| **tile-w** | 272 | a tile, three in a row |
| **tile-w-wide** | 408 | a tile, two in a row or the grid's |
| **tile-h** | 232 | a tile's height: the mark, a name on two lines |
| **tile-h-grid** | 164 | a grid's tile: the mark, a name on one line |
| **tile-gap** | 24 | between tiles |
| **tile-pad** | 40 | a tiles panel's sides, and the screen's either side of the widest |
| **tile-sub-top** | 92 | a name's top in a tile with a smaller line under it |
| **tile-mark** | 72 | a tile's mark |
| **tile-mark-sub** | 64 | a tile's mark over a name and a smaller line |
| **list-mark** | 64 | a list row's mark |
| **list-row-gap** | 12 | between a list's rows |
| **list-pad-y** | 14 | a list row's words from its top and foot |
| **confirm-inset** | 26 | an answer's slab from the panel's edge |
| **confirm-gap** | 24 | between the two answers side by side |
| **confirm-word-pad** | 24 | an answer's words from its slab's ends, at the least |
| **confirm-glyph** | 40 | B's glyph in the answer B gives |
| **confirm-glyph-gap** | 14 | between that glyph and the answer's word |
| **confirm-press** | 94 | a pressed answer's slab, percent of its size |
| **badge** | 40 | a disc with a mark on a cover: its source, a video |
| **badge-small** | 30 | the same on a small cover |
| **badge-ring** | 2 | the edge round a badge, and a switch mark's ring |
| **badge-inset** | 12 | a badge from its cover's corner |
| **badge-inset-small** | 9 | the same on a small cover |
| **more-w** | 24 | the more-above or more-below triangle's width |
| **more-h** | 12 | its height |
| **mark-line** | 36 | a mark beside its words over the keys |
| **mark-line-pad** | 14 | that mark to its words |
| **mark-stat** | 44 | a count's mark |
| **hint-glyph** | 32 | a hint's button glyph |
| **hint-glyph-focus** | 40 | a hint's button glyph where the focus is |
| **hint-gap** | 12 | a button glyph to its word |
| **hints-gap** | 32 | one hint to the next |
| **hints-gap-spread** | 16 | the least between hints spread across a foot |
| **hints-row** | 44 | one row of hints to the next |
| **margin** | 64 | content from the screen's sides |
| **header** | 72 | the top bar's band: the clock, a title, the marks; content starts a section under it |
| **section** | 24 | between the parts of a screen |
| **related** | 8 | between things that go together: a bar and its times |
| **foot-inset** | 32 | the keys' foot from the screen's foot: one row's middle at 720 |
| **foot-gap** | 24 | content over the keys keeps at least this |
| **caption-inset** | 40 | a caption at the foot: its last line's box from the screen's foot |
| **list-row** | 72 | a list's row |
| **line-title** | 72 | a title's line, as a box |
| **line-label** | 64 | a label's line |
| **line-menu** | 56 | a menu row's line |
| **line-meta** | 40 | a meta line: times, a caption's line |
| **line-support** | 36 | a support line |
| **line-chrome** | 32 | a chrome line: a key's word, the header |
| **grid-gap** | 24 | between a grid's cells |
| **grid-band-gap** | 24 | a grid's foot to the band under it: the name and its facts |
| **focus-ring** | 3 | Border's ring round the item in focus, as whole panel pixels |
| **focus-gap** | 3 | the ground between that ring and the item, as whole panel pixels |
| **focus-bar-w** | 40 | Bar's bar under the item in focus |
| **focus-bar-h** | 6 | ...its height, a pill |
| **focus-bar-under** | 8 | ...under the item's foot (a cover's, a still's name) |
| **radius-cell** | 14 | a grid cell's corners; its ring's are the cell's, the gap's and the ring's added |
| **preview-col-w** | 336 | the picture column at an option list's left: the screen in small and its note |
| **preview-col-min** | 200 | ...narrower where the list's choices run long, to this |
| **preview-gap** | 32 | the column to the list's rows |
| **preview-note-gap** | 16 | the small screen's foot to its note's first line |
| **look-bar-w** | 16 | a bar: 10 whole pixels on the Pixel 2 |
| **look-bar-gap** | 8 | between two bars: 5 |
| **look-cap** | 4 | a bar's cap: its height, and its gap over the bar |
| **look-classic-w** | 488 | Classic: the clock's panel, 18 bars and their pad wide, and the words under it |
| **look-panel-pad** | 32 | Classic: the clock's panel's words and bars from its edges |
| **look-list-row** | 56 | Classic: a row of the track list |
| **look-list-num** | 48 | Classic: a row's number, tabular, before its name |
| **line-clock** | 128 | Classic: the clock's line, as a box |
| **look-cover** | 192 | Spectrum: the cover beside the names |
| **look-record** | 448 | Vinyl: the platter, a 12-inch record and its rim, 424 and 12 each side |
| **look-tape-h** | 608 | Cassette: the full-screen tape at its highest, 960 x 608 (a C-cassette's 100.4 x 63.8 mm on the 16-unit grid); 544 over two rows of keys |
<!-- /generated:layout -->

---

## 6. Shape

**Soft**: rounded enough to be friendly, not so round that a panel reads as a
pill. A pill is only ever a pill: the bar, button glyphs, chips.

<!-- generated:shape -->
*Generated by tools/designdef.py.*

| Token | Units | For |
|---|---|---|
| **radius-card** | 22 | a cover, a generated card |
| **radius-panel** | 28 | a menu panel, the keyboard, a notice, the tutorial stage |
| **radius-row** | 14 | the focus fill on a row |
| **radius-key** | 12 | a keyboard key, the text field |
| **radius-chip** | 8 | a chip, a hint, a save slot's dot |
| **frame** | 3 | the edge around a surface |
| **rule** | 2 | a heading's rule, the keyboard field's edge |
| **caret** | 3 | the keyboard's caret |
| **ring** | 4 | a button glyph's ring |
| **radius-bar** | 4 | MP4's bars (Player Look); a bar's cap is a pill |
<!-- /generated:shape -->

- A panel's frame is **edge**, 3 units, in both themes. *(The 12-unit cyan
  frame goes: with lime as the focus fill, a lime frame around it doubled the
  accent, and a grey frame lets the focused row be the brightest thing on
  the panel. A system's menu says which system it is in its heading; its
  heading rule is **edge** and its light in Salt & Pepper the neutral one,
  as every menu's. My call for 1.0.6 rc.2: the line under the header no
  longer changes with the system, and the light is the same for every
  system too.)*
- Covers keep their own corners (square for album covers, as now).

---

## 7. Elevation

Salt & Pepper lifts with light: the additive glow under a focused card, in
the system's color, as the launcher has always done (on the home and the
shelves Highlight's lift is a light in the accent and an ink-black shadow
under it, and in Beard a shadow leaning a third of the way to the accent's
ink: `ui_lift_focus`, 3.5); a menu panel's light
is the neutral one on every menu, a system's too (1.0.6 rc.2). Beard lifts with
shadow: light on a light ground is invisible, so the same places get a soft
shadow of ink instead, neutral, never tinted. In Beard the system's color is
the wash along the bottom of the shelf (a normal blend, not additive), the
card's band and the rail.

<!-- generated:elevation -->
*Generated by tools/designdef.py.*

| Token | Salt & Pepper glow (alpha / spread) | Beard shadow (y / blur / opacity) | For |
|---|---|---|---|
| **focus** | 105 / 2.3 | 18 / 48 / 22% | a card on the shelf |
| **focus-small** | 85 / 1.5 | 8 / 20 / 18% | a thumbnail, MP4's cover |
| **panel** | 60 / 1.5 | 24 / 64 / 18% | a menu panel, the keyboard |
| **wash** | 34 / 1.7 | the system's color at 16%, normal blend | the system's light along the bottom of the shelf |
| **bar** | shadow 4 / 8 / 40% | 4 / 8 / 18% | the volume and brightness bar |
<!-- /generated:elevation -->

- *(The audit found four focus glows, 110/2.4, 100/2.3, 90/1.7 and 85/1.35,
  with no reason given for the differences. They become two: **focus** for a
  card on the shelf, **focus.small** for a thumbnail or a cover in MP4.)*
- Reflections under covers stay, at 90/255, fading to nothing; in Beard they
  fade toward the ground. A reflection ends 8 units above the line of text
  under its row, the shelf's count, so the words are never read through it:
  a card whose foot reaches that floor has no reflection.

---

## 8. Motion

**Snappy.** Fast and sharp, like hardware: things arrive on a steep ease-out
and are there before the thumb is off the button. Nothing overshoots in the
interface. Zyper alone moves like a character (8.3).

### 8.1 Curves

| Curve | Formula | For |
|---|---|---|
| **out** | `1 - (1-t)^5` (quintic ease-out) | everything that arrives or moves: a card step, a panel opening, the focus fill, the bar coming in, a check appearing |
| **in** | `t^3` (cubic ease-in) | things leaving: a panel closing, the launch zoom |
| **turn** | `t^2 (3 - 2t)` (smoothstep) | the tutorial details panel |
| **fade** | linear | opacity of something going away; marquees |
| **follow** | `1 - e^(-dt/tau)` | tracking a moving target every frame: the background tint, the scrolling window |

*(The audit found cubic ease-out written four times and a quadratic ease-in
beside a cubic one. One function each, in `src/design.h`.)*

### 8.2 Durations

<!-- generated:motion -->
*Generated by tools/designdef.py.*

| Token | ms | Curve | For |
|---|---|---|---|
| **press** | 80 | out | a button glyph pressing in, a key |
| **quick** | 120 | out | the focus fill between rows, the bar coming in, a check |
| **move** | 160 | out | a card step, a panel opening |
| **exit** | 140 | in | a panel closing |
| **turn** | 300 | turn | the tutorial details panel |
| **spin** | 900 | turn | the 3D handheld turning from its front to its back or back again, where the keys lit are on both |
| **hold-spin** | 1800 | - | the 3D handheld held on its front or its back before it turns to the other |
| **launch** | 190 | in | a card zooming into its game |
| **fade-out** | 200 | fade | the bar, a notice going away |
| **hold-bar** | 1500 | - | the bar after the last press |
| **hold-short** | 1600 | - | a one-line message |
| **hold-long** | 2200 | - | a two-line message |
| **hold-line** | 600 | - | each further line of a message after its second, on top of hold-long |
| **zyper-hop** | 280 | out | Zyper's hop |
| **zyper-tilt** | 160 | out | Zyper's head cocking |
| **zyper-tongue** | 160 | out | Zyper's tongue |
| **zyper-breathe** | 2400 | - | Zyper's idle bob, one loop |
| **zyper-pant** | 1000 | - | Zyper's pant, the tongue in and out three times |
| **zyper-blink** | 134 | turn | Zyper's blink: shut in 3/8 of it, held to half, open by the end |
| **zyper-blink-gap** | 3000 | - | the least time between Zyper's blinks at rest; the most is twice it |
| **hold-zyper-open** | 80 | - | a menu's first frame, before Zyper's opening hop |
| **hold-zyper-fail** | 860 | - | Zyper's cocked head after a failure, before he settles |
| **zyper-pop** | 360 | - | Zyper popping in by scale for the tutorial's hello, with his overshoot |
| **zyper-ears** | 420 | - | Zyper's ears swinging out and back as he says hello |
| **zyper-follow** | 60 | follow | Zyper's head and his lying down as they follow a stick each frame, in the stick calibration's Try It (DESIGN.md 11.74): follow's tau |
| **hold-egg** | 5000 | - | a stick held past the run line of the stick calibration's Try It, down or up, this long without a break, before Zyper falls asleep or puts on his cape |
| **home-rest** | 5000 | - | the home's sprite with no press: after this long it plays to its rest pose and holds there, and draws nothing more until a press wakes it |
| **zyper-doze** | 600 | out | Zyper falling asleep: his head going down onto his paws, his eyes shut at 60% of it; then he curls up |
| **zyper-sleep** | 4000 | - | a sleeping Zyper's breath, one loop (Try It, and the charging screen) |
| **zyper-z** | 3000 | - | each of a sleeping Zyper's three pixel z's on its way up, a third of it apart |
| **zyper-stretch** | 1000 | turn | Zyper waking: a play bow with a yawn, then his hind legs stretched back, then up, each part on the turn curve |
| **hold-cape** | 320 | - | Zyper standing in his cape once it has unfurled (move), before he crouches (press) and flies off |
| **zyper-fly** | 900 | in | Zyper flying up and away in his cape |
| **hold-away** | 600 | - | Zyper away after he flew off, before he may come back |
| **zyper-return** | 1000 | out | Zyper flying back in from the other side; his cape then folds away in exit |
| **tour-reward** | 1100 | - | a tutorial step's reward, before the next |
| **tour-pulse** | 440 | - | the right glyph's two pulses after a press of the wrong button |
| **plug-in** | 600 | out | the first start's adapter step: the USB Wi-Fi adapter coming up to the handheld's port |
| **plug-push** | 180 | in | the adapter going into the port, the last 1.5 mm, ending on its click |
| **hold-unlock** | 2000 | - | MP4's lock: SELECT and START held together this long unlock it |
| **hold-power** | 1000 | - | POWER held this long turns the handheld off with Power Button on Hold, and starts the charging screen's handheld |
| **arm-tap** | 40 | - | the motor's one short pulse as any hold on the settings pill is full (POWER's, SELECT's becoming MENU, Hold to Unlock opening, MENU+START's), at MENU > Sound > Rumble's level; none with no motor or with Rumble off |
| **hold-boost** | 1000 | - | a level key held this long on the top opens the boost past it; the charging cell fills over it, linearly, and drains back the same way when let go early |
| **tap-gap** | 1000 | - | the most time between two presses on the top that count toward the three that open the boost; the charge drains after it |
| **boost-open** | 240 | out | the bar opening to its boost cells while the charging cell settles to a cell's size |
| **boost-flash** | 360 | fade | the bar's rim in the boost color as the boost opens, going back to its edge |
| **hold-lock-lit** | 4000 | - | MP4's lock screen, lit as it locks |
| **hold-controls** | 3000 | - | MP4's video controls after the last press |
| **peak-hold** | 400 | - | MP4's bars (Player Look): a bar's cap held where the bar last reached, before it drops with gravity |
| **bar-fall** | 140 | follow | MP4's bars falling to the sound: follow's tau, where a bar rises at once |
| **spin-up** | 360 | out | MP4's reels (Player Look) coming up to speed as the music plays |
| **spin-down** | 520 | out | ...and coming to a stop as it pauses; the sound stops at once |
| **rewind** | 700 | turn | MP4's cassette winding back to the start for the next song |
| **wind** | 180 | follow | MP4's cassette winding to a seek's place: follow's tau |
| **arm-glide** | 180 | follow | MP4's tonearm gliding to the song's place on the record: follow's tau |
| **hold-snap** | 1000 | - | a game focused on the shelf before its cover turns into its video snap |
| **hold-band** | 2000 | - | the Video view's band of covers and keys, and the List view's details over the media, after the last press on a game whose snap plays, before they go down |
| **slide-hold** | 1400 | - | a name or a line too long for its place, still before it slides (at 70 units a second, its ends faded over 36: src/ui.c's marquee) |
| **slide-end** | 900 | - | ...and still at its far end before it slides back |
| **sheen** | 480 | turn | one light crossing a game's card with no art, once, as the cover row stops on it |
| **sweep** | 1200 | turn | a bar whose end is not known (the card's check at the start with no estimate): a quarter of it in accent-ink crossing the track, then back |
| **sharpen** | 200 | fade | a played game's card with no art turning from its blurred frame of play to the sharp one, as the cover row stops on it |
| **hold-load** | 500 | - | a game's start or resume still loading this long after it was asked for, before its loading picture comes (DESIGN.md 11.73): a start or a resume that is done by then never shows it |
| **load-in** | 200 | fade | ...and the loading picture coming in over what the panel showed |
| **hold-scan** | 1000 | - | how long a card read again after a start was to go on before Zyper's pop-up said the library is updating; unused since DESIGN.md 11.79 shows nothing while a start's read goes on (a read the player asked for shows at once) |
| **rest-read** | 600 | - | both sticks let go and still this long before the stick calibration reads their middle (DESIGN.md 11.74), a ring filling round its circle |
| **hold-steady** | 1000 | - | ...and a stick's outline steady this long, every way reached, before that stick is done by itself |
| **hold-low-battery** | 6000 | - | the low-battery start screen before the handheld powers off |
| **hold-heat** | 4000 | - | "Getting hot", on the home and over a game |
| **hold-save-now** | 6000 | - | "Battery almost empty" over a port or your PICO-8, which keep no save state: half again a notice's four seconds, so it is read in the middle of play |
| **hold-charge-lit** | 10000 | - | the charging screen lit after the last button, before it goes dark |
| **hold-test-end** | 5000 | - | Developer Tools' button test: B held this long ends it, a ring filling round B's glyph; a shorter press of B is tested as any key |
| **hold-test-idle** | 10000 | - | ...and nothing pressed or pushed this long ends it by itself |
| **dev-read** | 500 | - | Developer Tools: a page's cheap values read again while it is open, twice a second |
<!-- /generated:motion -->

- **Every motion is interruptible.** A new press retargets from wherever
  the thing is now; nothing queues.
- **Every motion tells the redraw clock when it ends**, the way
  `plat_osd_until` does, so a screen that redraws only on change still draws
  the last frame.
- **A still screen draws nothing.** The shelf, MENU's panels and USB File
  Transfer draw a frame when what they show changes, when the redraw clock
  comes due, or once a second (src/pace.h); a press, a held button, a panel
  opening or closing, the volume bar and files on their way draw every pass,
  so saving power never costs a frame of motion. Zyper's breath and blinks
  draw every frame they change (2026-11-10: File Transfer left open drew at
  60 Hz and ran the Pixel 2's chip at 51 to 55 C; paced, see the PR's
  tables).
- **USB File Transfer left alone on the cable** goes off after Auto Off's
  time when nothing is moving, and only dims (the backlight's floor, or
  the player's rung if it is under the floor already) while files are on
  their way, so a transfer can still be
  watched. A press, a browser arriving or files starting light it fully;
  a press that lights it does nothing else, POWER's too. *(2026-11-10.)*
- **Menus now open and close.** A panel opens in **move** (out): from 96% to
  full size and from clear to opaque, with its scrim fading in over the same
  time; it closes in **exit** (in), back the same way. The focus fill glides
  between rows in **quick** (out). *(New; menus snapped open before.)*
- **One panel at a time.** Going deeper (MENU > Wi-Fi > a network > the
  keyboard) the parent leaves in **exit** while the child opens in **move**,
  starting together, and the scrim stays as it is; going back is the same
  the other way. Only the first panel fades the scrim in, and only the last
  fades it out. *(This document's call: the launcher's menus are modal
  loops, each drawing the shelf, a scrim and one panel, and a stack of live
  panels would make every level wait on the ones under it.)*
- **One-line messages** ("Saved", "Could not start") hold for **hold.short**;
  two-line ones for **hold.long**. *(The audit found five hold times, 900 to
  2200 ms.)*

### 8.3 Zyper's motion

Zyper is pixel art (10.1) and has six moves, from the boot animation and the
loading loop; their times are the **zyper-** tokens of 8.2. On his cells they
move by whole cells and frames (10.1's rig):

| Move | What | Time |
|---|---|---|
| hop | up 24 units and back, squashing 6% at the bottom | 280 ms |
| tilt | the head cocks 10 degrees, the high brow lifts | 160 ms |
| tongue | out or in | 160 ms |
| pant | the tongue 18% in and out, three times a second | 1 s |
| blink | the eyes shut and open again | 134 ms |
| breathe | at rest, a 2-unit bob | 2.4 s loop |

He may overshoot and settle; the interface around him does not. A move he
is already making is not started over: a hop under way runs on, and a pant
goes on to the end of its beat, so a held key that changes a setting every
90 ms does not drop him mid-air.

---

## 9. Sound

**Soft UI.** Short synthesized sounds, quiet, from the launcher only: never
over a game or a port. Two exceptions. The sound of the press that starts or
resumes a game, A's accept or Continue's back, is let finish, at most about
100 ms over the game's first frames; cut, every launch's tick would be
clipped. And the Screenshot hotkey's **shutter** (11.61), heard over the game
or your PICO-8 as the shot is taken. They play through the system volume, so
the volume keys and the mute switch set them too.

They play on the speaker, the headphone jack and a USB-C DAC, through the
same shared output MP4 and Diatom use, in every screen the launcher draws,
the in-game menu over a paused game included. **On a Bluetooth headset they
play too, and the menu music with them**, on the launcher's own screens. A
headset's A2DP stream is one program's at a time (bluealsa 3.1), so it is
handed between them (`aout_headset_holder`, src/audioout.h): MP4 while it
is heard, a game from its launch until the shelf, its in-game menu
included, and the launcher on its own screens, which opens it once and
mixes the two into it (src/pcm_share.h). Whoever has it lets go before the
next one opens it. Before a game or MP4, the launcher lets the press that
starts it finish (60 ms; A's accept is 55), fades to silence over 10 ms,
writes a buffer of that silence so the fade is heard whole, and closes, all
before Diatom or MP4 is told. Back on the shelf, Diatom's answer that it
closed the headset, and MP4's, come before the launcher opens it. So over a
game, its menu included, and while MP4 plays, they are not heard on a
headset, and on one every tick comes after the headset's own delay. The
volume keys set them there as the rest, through the headset's own volume,
and the Brick's mute switch cuts them there too, the launcher's mix ramping
to silence and back over 10 ms. *(2026-11-30: sounds on Bluetooth too,
since the delay is negligible, after a tester heard games but no menu
music and no menu sounds on a headset, on a Smart Pro and a Brick. Until
then they were off on a headset, this document's call, for its delay and
its one player at a time.)* They follow Audio Channels: mono on one side
plays them on that side only.

There are three **voices** of the same seven sounds, each sound a WAV that
`tools/gensounds.py` synthesizes from the tones below (`make sounds`): Wood,
soft mallets on wooden bars; Glass, pure high ticks; Bubble, drops that pop.
The shutter is the same in all three: a camera's two clicks, each a snap of
band-passed noise over a soft thump, 175 ms.
**MENU > UI Sounds**, under Audio Channels, picks Wood, Glass, Bubble or Off,
and a new device has **Wood**. The row plays each voice as it is chosen.
*(2026-11-04, in the sound lab:
Wood, with the voice a setting rather than one fixed set; the row with the
audio rows.)*

<!-- generated:sound -->
*Generated by tools/designdef.py.*

| Sound | For | Wood (default) | Glass | Bubble |
|---|---|---|---|---|
| **move** | a step on a shelf or a list | sine 1098.83-1046.5 Hz 30 ms 0.055 at 0; sine 4186 Hz 6 ms 0.012 at 0 | sine 1900 Hz 25 ms 0.05 at 0 | sine 700-1150 Hz 28 ms 0.05 at 0 |
| **edge** | a step blocked at the end of a list | sine 823.2-784 Hz 38 ms 0.055 at 0; sine 3136 Hz 6 ms 0.01 at 0 | sine 1200 Hz 30 ms 0.05 at 0 | sine 600-480 Hz 34 ms 0.05 at 0 |
| **accept** | A, a menu opening | sine 1233.43-1174.7 Hz 55 ms 0.08 at 0; sine 2349.4 Hz 24 ms 0.02 at 0; sine 4698.8 Hz 6 ms 0.012 at 0 | triangle 1250 Hz 40 ms 0.09 at 0 | sine 800-1600 Hz 45 ms 0.08 at 0 |
| **back** | B, a menu closing | sine 924-880 Hz 60 ms 0.075 at 0; sine 1760 Hz 24 ms 0.018 at 0 | triangle 820 Hz 50 ms 0.08 at 0 | sine 1300-650 Hz 50 ms 0.07 at 0 |
| **deny** | a press nothing can act on | triangle 466.2 Hz 50 ms 0.08 at 0; triangle 440 Hz 60 ms 0.08 at 85 | square 330 Hz 40 ms 0.04 at 0; square 330 Hz 40 ms 0.04 at 70 | triangle 520-400 Hz 45 ms 0.07 at 0; triangle 520-400 Hz 45 ms 0.07 at 80 |
| **reward** | something good | sine 1098.83-1046.5 Hz 220 ms 0.08 at 0; sine 4186 Hz 8 ms 0.015 at 0; sine 1646.4-1568 Hz 380 ms 0.07 at 100; sine 6272 Hz 8 ms 0.012 at 100 | triangle 1318.5 Hz 160 ms 0.08 at 0; triangle 1975.5 Hz 260 ms 0.07 at 90 | sine 900-1318.5 Hz 160 ms 0.075 at 0; sine 1300-1975.5 Hz 280 ms 0.065 at 90 |
| **shutter** | the Screenshot hotkey's shot, over a game or your PICO-8 | noise 5200 Hz 12 ms 0.32 at 0; noise 2600-1800 Hz 40 ms 0.16 at 0; sine 220-160 Hz 45 ms 0.08 at 2; noise 4400 Hz 12 ms 0.22 at 115; noise 2200-1500 Hz 60 ms 0.12 at 115; sine 190-140 Hz 55 ms 0.06 at 117 | noise 5200 Hz 12 ms 0.32 at 0; noise 2600-1800 Hz 40 ms 0.16 at 0; sine 220-160 Hz 45 ms 0.08 at 2; noise 4400 Hz 12 ms 0.22 at 115; noise 2200-1500 Hz 60 ms 0.12 at 115; sine 190-140 Hz 55 ms 0.06 at 117 | noise 5200 Hz 12 ms 0.32 at 0; noise 2600-1800 Hz 40 ms 0.16 at 0; sine 220-160 Hz 45 ms 0.08 at 2; noise 4400 Hz 12 ms 0.22 at 115; noise 2200-1500 Hz 60 ms 0.12 at 115; sine 190-140 Hz 55 ms 0.06 at 117 |
| **tape-key** | MP4's tape, A pressed: its mechanism's click (the Cassette look) | noise 2600 Hz 40 ms 0.16 at 0; sine 140 Hz 60 ms 0.06 at 30 | noise 2600 Hz 40 ms 0.16 at 0; sine 140 Hz 60 ms 0.06 at 30 | noise 2600 Hz 40 ms 0.16 at 0; sine 140 Hz 60 ms 0.06 at 30 |
| **tape-wind** | MP4's tape, a new song: the click as it winds (the Cassette look) | noise 1600 Hz 40 ms 0.16 at 0; sine 210 Hz 60 ms 0.06 at 30 | noise 1600 Hz 40 ms 0.16 at 0; sine 210 Hz 60 ms 0.06 at 30 | noise 1600 Hz 40 ms 0.16 at 0; sine 210 Hz 60 ms 0.06 at 30 |
| **snore** | Zyper asleep in the stick calibration's Try It, once a breath | square 64-56 Hz 900 ms 0.012 at 0, swelling 360 ms; noise 700-320 Hz 900 ms 0.03 at 0, swelling 360 ms | square 64-56 Hz 900 ms 0.012 at 0, swelling 360 ms; noise 700-320 Hz 900 ms 0.03 at 0, swelling 360 ms | square 64-56 Hz 900 ms 0.012 at 0, swelling 360 ms; noise 700-320 Hz 900 ms 0.03 at 0, swelling 360 ms |
| **whoosh** | Zyper flying off in his cape in Try It (and softer as he comes back) | noise 700-2600 Hz 420 ms 0.06 at 0, swelling 170 ms | noise 700-2600 Hz 420 ms 0.06 at 0, swelling 170 ms | noise 700-2600 Hz 420 ms 0.06 at 0, swelling 170 ms |
<!-- /generated:sound -->

- A step that moves plays **move**. A step that cannot, at the end of a list,
  plays **edge**, once a press: held against the end, the repeats are
  silent.
- A menu list does not wrap (11.3), so a step down from the last row or up
  from the first plays **edge**. A shelf or the home that wraps from the last
  item to the first plays **move**. A held wrap uses the normal held level. A
  blocked edge still plays **edge**.
- A held direction repeats every 90 ms after 300 ms (on a list, sooner the
  longer it is held: 11.3). Its first step plays at
  full level and every repeat at half (**held**, 6 dB down), so the shelf is
  heard running and a long hold does not fill the room. The edge a hold comes
  to is news, and plays at full level. *(2026-11-04, in the sound lab,
  the held level.)*
- Left and right on a menu row step its value. A value that steps round
  (Appearance, Sort By, the in-game menu's Display) plays **move** on the
  press, before the change is made; one that stops at its ends (Auto Off)
  plays **move** when it changed and **edge** when it did not.
- A plays **accept**, and so does a menu opening (MENU, X's game page, the
  in-game menu); A on a row that does nothing with it (Auto Off, Sort By, a
  system's Display) plays **deny**. B plays **back**, and so does MENU
  closing a menu.
  A menu the launcher opens itself, or a game it starts with nobody
  pressing (a resume at boot), plays nothing.
- A press on a dead row, or of a button the screen has nothing for where it
  usually acts (X or Y on MP4's albums), plays **deny**, and the row says
  why.
- **reward** is for something good: a tutorial step, a favorite added.
  Taking a favorite away plays **back**.
- On the keyboard A types and plays **accept**, B deletes and plays
  **back**; the grid wraps at every edge, and its wrap plays **move**.
- The Screenshot hotkey plays **shutter** as the shot is taken, in a game and
  over your PICO-8 (11.61), and nothing under UI Sounds Off. It is the one
  sound that plays while a game runs.
- **snore** and **whoosh** are Zyper's in Try It (11.74), the same in every
  voice, as the shutter is, and nothing under UI Sounds Off: a snore once a
  breath as he sleeps, under **move**'s level, and a whoosh as he flies off
  in his cape, at 60% as he comes back. What is breathed or blown swells
  rather than strikes: each of their tones has a sixth number, the ms over
  which it rises on half a cosine to its peak, and over the rest it falls to
  silence on the other half (`tools/gensounds.py`), so neither starts or
  ends with a click.

---

## 10. Zyper

**Companion.** Zyper is at the moments that matter, and in the corner of the
menus:

- **Boot**: the boot animation (tools/genboot.py).
- **Loading** a port: the bounce loop (tools/genloading.py).
- **The tutorial** (11.10): he says the welcome and the finish in his own
  bubble, comes up from the bottom edge for each step's reward and for a
  press of the wrong button, and in the power step plays the power-off on
  the stage, the corner left empty until its reward.
- **Power off**: the shutdown animation.
- **The File Transfer page's PIN** (11.15): over the heading, with the
  menus' breath and blink and his eyes shut while a PIN is typed; at a wrong
  PIN he looks the other way (-8 degrees) with his tongue in, and at the
  right one he hops.
- **The menus**: a small Zyper at the right of the ZyperOS menu's heading,
  64 units tall: the top panel MENU opens on the shelf, not the panels
  under it or a system's menu. He stands at the right end of the heading
  band, as high as he can and still hop inside the panel: his top 26 units
  (a hop at the top of a breath) under the frame, a few units under the
  middle of the heading's capitals. He hops as the menu opens; at rest he
  breathes and blinks every 3 to 6 s; when something in the menu succeeds
  (a setting changed, a sign-in, box art done) he hops and pants; when
  something fails (a sign-in refused, no network, a box art run that ends
  on a problem) he cocks his head to 18 degrees with his tongue in, holds it
  860 ms and settles. A move does nothing to him, and any press drops a
  return he had booked and starts him back from where he is. He never
  covers a row. *(My pick in the Zyper lab, 2026-11-04.)*
- **The menu music's new song** (11.22): on the home and the games shelf,
  in a slab under the header with the song's name; he hops and pants as it
  comes, and breathes and blinks while it stays. *(2026-11-06.)* The
  same slab says MP4's track when L2/R2 move MP4 from the shelf.
- **Getting hot** (11.23): on the home and the shelves when the chip passes
  85 C, up from under the bottom edge at the left with his own bubble, as in
  the tutorial; he hops and pants as he comes.
- **A battery too low to start** (11.24): the first screen, large, his head
  cocked with his tongue in; the power-off from where he stands, or a hop
  and a pant when a charger goes in.
- **Charging while off** (11.25): asleep, his eyes and mouth shut, breathing
  slowly, his pixel z's going up.

- **An achievement won** (11.7): over a game, at the right end of the unlock's
  notice, a still picture of him as he rests in the menus. *(2026-11-07.)*

Apart from that pop-up he is never on the shelf; he is over a game only in
that notice, never more than one at a time, and his lime is the system's
lime: he does not get a color of his own.

In Beard his beard is the ground's own white; there he casts the
**focus-small** shadow (8 down, 20 blur, ink at 18%), the way everything in
Beard is lifted, under the cell round him below. In Salt & Pepper he needs
nothing more.

### 10.1 Pixel art

Zyper is pixel art everywhere he is: the launcher, Try It, the loading loop,
the boot, the File Transfer page, the installer, the site, the README and
the icons. His head is the R36S video's: `tools/zyperdef.py`'s shapes put on
a grid of square cells, the same frame for the same pose at the same size
wherever it is made (`tools/zyperdef.py`'s `cells()` for the tools,
`src/zyperhead.c` in the launcher, held cell for cell by `check-zyperhead`).
`src/zyper.h` is the one module: his head in any pose and size, and his
whole body from the side, Try It's hero (`src/zyperbody.c`); `src/zyperdraw.c`
draws the cells. *(My picks in the pixel Zyper lab, 2026-12-05.)*

- **The grid**: a cell is 2, 3 or 4 of the Pixel 2's pixels by his size, up
  to 80 units, up to 160, past that; on another panel as many of its own
  pixels as are nearest. Every cell is whole pixels.
- **The line**: a cell of the outline (#2B2D2C) round him, on every ground,
  and Beard's soft **focus-small** shadow under it.
- **The rig** on the cells: the tilt in 2-degree steps, the tongue in
  eighths (the mouth shuts as the tongue goes in), a pant is the tongue a
  cell lower, a blink is one shut frame, a landing one frame squashed 6%,
  and a hop or a breath moves him by whole cells.
- **Try It's hero**: the side view on cells of 3.2 units with the cell round
  him; lying down, his back legs go back, behind his tail. Crawling, each
  leg reaches on past where lying puts it and back, so he stays on his
  belly. His secret's poses (11.74) are new shapes on the same cells, never
  a picture turned or stretched: asleep, his head on his paws with his eyes
  a dash (three cells of ink stamped on the row through the eye, as the
  head's shut eye is), then curled up in a round loaf with his tail tucked
  and his haunch drawn in the cap's grey; the play bow, his fore legs bent
  at the elbow (a leg's lower part turns about its knee), standing on his
  lowest paw, with a yawn (his jaw dropped open over the beard, the tongue
  in it); his hind legs stretched back; his cape, a cloth from his
  shoulders over his back, its near face and a cell of lining along the
  hem, tied at his neck, swaying as he stands and streaming back with a
  ripple six times a second as he flies; and flying, fore legs ahead and
  hind legs back.
- **His z's**, asleep: z, z and Z, 4, 5 and 6 cells high, the beard's white
  with the cell round them, on his own cells (`zy_zee`): Try It's sleeper's
  and the charging screen's (11.25), the same art at any size. Each is in a
  lane of its own, 7 cells along and 5 up from the last's, so none covers
  another; each drifts up 3 cells and fades in and out over **zyper-z**, a
  third of it after the last, and they come in over their first 900 ms.
  A z is never turned: facing left, he sends them up to the left, the
  letters as they are.
- **The loading loop and the boot**: the same story as before with the
  pixel head, each handheld's head on whole pixels a cell.
- **The lockup**: the pixel head beside the word, which stays the stroked
  lettering; the favicon and the app icons are the head on lime.

---

## 11. Components

Each component lists its tokens. Sizes are units.

### 11.1 Home and game shelves

The home uses pixel console sprites on **ground**, without slabs,
perspective cards, reflections, decorative frames, or overlays. The sprites
are ZyperOS's own system art (`res/system-art/original`, 2026-11-12): every
console and handheld drawn for ZyperOS, 256 units square, with a motion of
its own. *(2026-11-13: no trace of the old art left behind.)*

MENU > Home Screen offers **Spotlight** (default), **Gallery** and **Grid**
(below); Right steps on, Left back, and A opens the three as a list (11.3's option rows). Old `cards` and `cards_dir` settings have no effect. Fancy Pants,
the old system posters and their generators are removed, not hidden.
**START** on the home steps it on too, Spotlight to Gallery to Grid and round,
with no menu, as START steps a shelf's View: the same setting, saved the same
way, the home on the same system, with the move sound; not with MENU or
SELECT held (MENU + START is the way out). Every layout's foot names where it
goes, START's hint 32 right of MENU's (**START Gallery** on Spotlight,
**START Grid** on Gallery, **START Spotlight** on Grid), in the Home Screen
row's words. *(2026-11-17: START on the home with the
systems too.)* The place stays in the middle of the foot; where a long word
would come nearer than 32 to it (Italian's "In evidenza" by the Grid's
"12 / 21"), it stands 32 right of START's word instead.

**Spotlight:** system name and count on the left, the console art on the
right, five nearby sprites in an unframed dock below. The selected sprite
has Highlight's mark (3.5): Bar's bar where the underline always was, 16
under it, Border's ring round its 128-unit place, holding still as the dock
slides under it, Lift's rise on its own shadow, or None's others a step
back. Names use concise display labels such as
GBA and N64 and remain on one line. These labels never change file identity.

**Gallery:** large focused sprite with smaller neighbors, the full system
name and count below. The full name stays on one line at a readable size.
The focused sprite is one and a half times its 256-unit cell (384, at y 120 to 504);
its mark (Highlight's, 3.5; Bar's bar where its underline was) sits a grid
step under the whole cell, never on the art, and
the name a little lower again, so tall art such as the Game Boy keeps its
lower body clear.
**Grid** *(2026-11-15, the dense layout, with the shelves' Grid, 11.47)*: the
systems in a grid, more of them at once, each its still with its concise name
under it, **text-soft**; the focus as Highlight marks it (3.5): the focused
still grows (6% with Bar, 12% with Lift, 8% with None, 3% with Border) on its
own soft shadow - its shape blurred, made once as it arrives, leaning to the
accent's ink in Beard and a light in the accent in Salt & Pepper - its name
following the still's foot and turning to **text**; Bar's bar 8 under the
name's box, Border's **surface** card 8 round the cell, grown 3%, on a soft
lift, with the ring round it; the others a step back. The marks glide from
cell to cell in **ms.quick**, the window of rows in **ms.move**.
*(2026-11-15: a name and its underline alone were hard to find at arm's
length among 21 systems; 2026-11-19, the focus lab: the step back of the
others and the still's own rise answer that now, with a mark of the player's
choosing.)* The focus is drawn in one place (src/home.c, `hg_focus`). Only the
focused system's sprite moves, as on the others.

**The grid sizes itself** to how many systems the home shows *(2026-11-19:
Man in Boots on the Discord, "a little too much white space" on a card of few
systems, asked for a grid size to set; I wanted no setting, the grid fitting
the systems instead, and picked from the home grid lab)*: the still in four
steps, the biggest whose rows hold every system, so fewer systems get bigger
tiles and a full card keeps the 1.0.6 grid. The name grows with its still. A
step's cell is its still and 12 either side (129 for 104), the cells
DS_GRID_GAP apart, as many across as fit between the 64 margins, the columns
as few as the rows allow so the rows are even (5 is 3 + 2, 7 is 4 + 3), the
grid in the middle of its room (from the top bar's band and a section, 96, to
568). The rule is `gh_layout` (src/gridrule.h); `check-gridrule` holds this
table. On the 1024 x 768 canvas:

| Systems | Still | Across, rows | Name | On the Pixel 2 | On the Brick |
|---|---|---|---|---|---|
| 1 to 3 | 256 | up to 3, one row | **meta** (37, line 40) | 160 px | 256 px |
| 4 to 8 | 176 | up to 4, two rows (4 is one) | **support** (28, line 36) | 110 px | 176 px |
| 9, 10 | 128 | 5, two rows | **chrome** (24, line 28) | 80 px | 128 px |
| 11, 12 | 104 | 6, two rows | **chrome** | 65 px | 104 px |
| 13 and more | 104 | 6, three rows in sight, the rail | **chrome** | 65 px | 104 px |

Thirteen and more is the 1.0.6 grid: cells of at least 128 filling the width
(129 x 140 from 65, 98), three rows in sight, scrolling, the rail at the right.
A wider canvas (a screen of another shape in the 768-high design space) has
more across by the same rule. A short last row stands in the middle under
the full ones. The stills are the 128-pixel ones drawn larger, nearest, as
Gallery's are; nothing more is decoded. The band: the system's whole name in
**game-title** (Favorites in the language that is on), A's **Open games** at
its right, its count under it in **support**; the foot at 720: MENU and
START, the place, SELECT (below). **Up** and **Down** move a row, to the system
nearest the place where the column started, so Down then Up comes back to the
same system (Down from the last column over a short row lands on its last
system), stopping at the top and the foot with the edge sound, and held
sooner the longer they are held, as a list's rows (11.3); **Left** and
**Right** step, a press going round the ends and a held one stopping at the
first or the last system with the edge sound once, as a list's does;
**L1** and **R1** jump a screenful, or to the last (first) system where less is left, and from the last a press goes round to the first and a held one stops (a list's page, 11.3).
A system hidden or emptied leaves the grid as it leaves the row; Favorites is
a tile like any other. When the systems change (one turned off or on in
Home Systems, 11.48; Favorites or Recents made or emptied; a system's last
game deleted; System Order turned), the grid **glides** from the tiles it drew
last to its new shape: each system slides and grows to its new place on the
**turn** curve in **ms.turn** (300), one that left fades out as its own still
where it was in **ms.fade-out**, one that came fades in at its place. While a
menu is over the home the glide waits at its start, drawing no more frames
than the home would; it runs from the frame the menu starts to leave, so it
is seen; a press during it moves the focus with its system. It runs only from a grid drawn last: never on the first frame, nor
from Spotlight or Gallery. A frame of the glide is the same stills drawn at
places between: nothing is decoded for it. On Spotlight and Gallery the row
makes room in the same way when a start's read of the card brings systems
(11.79).

MENU remains at the left footer with START after it, the position in the
middle, and A at the right. SELECT still opens the player without another footer caption.
On Spotlight and Grid the foot's **SELECT MP4** stands at the right only
while MP4 has something to play, as on the empty home (11.19): with nothing
in Music/, Audiobooks/ or Videos/ SELECT plays **deny** and opens nothing,
and a foot names no key that does nothing. *(2026-11-28: a Pixel 2 card
with its Music folder misplaced showed "SELECT MP4" on the 1.1.1-rc.3
home while SELECT did nothing; check-home-mp4hint.)*
**L1**/**R1** jump three systems, coming round past either end as a step
does, the row moving all three in the press's direction in **move** and
**out**; on a games shelf they jump a screenful. **Up**/**Down** on the home
jump the same way, by what MENU > System Order (11.29) says: with release
date, three systems, as L1/R1 do; with A to Z, **Down** goes to the first
system of the next letter and **Up** to the first of the cursor's own letter,
or of the one before when it is already there. They come round past the ends
as L1/R1 do, in the same motion and sounds, and held they keep the one pace:
a jump along a row, not a list's step (11.3). Favorites, which the order puts
first, and Ports, which it puts last, are a group each, so a letter never
swallows them and they keep the places the order gives them. The letter is the
first letter or digit of the system's name, worked out from the names in
memory when the press comes: nothing is read, and nothing runs per frame.
*(2026-11-07: I wanted Up and Down to do on the home what they do on a shelf.)*
**L2**/**R2** are the menu
music's song before and the next on both, with the song pop-up (11.22);
while MP4 plays behind the shelf, MP4's track before and the next instead
(11.14). *(2026-11-06.)*

Only the focused sprite animates, in the motion drawn for it: a handheld its
startup, a console its cartridge going in or its lid or tray, a symbol its two
poses of 400 ms each (Favorites' heart beats, MP4's note moves beside its
video). Each frame keeps its timing, colors and transparency. The asset
compiler (tools/systemart.py) writes, for each design, its first pose whole
and the moving region of every pose packed under it, and a still 128 units
square; the renderer keeps the focused design's first pose as a texture and
writes the region of the pose due into it, and only the focus's atlas and its
two neighbors' are decoded, at most 2.1 MiB each. The row and every other
place draw the stills. Movement uses **ms.move** and **out**, including
interrupted reversals.

**The sprite rests** *(2026-12-12)*. With no press, held button or pushed
stick for **home-rest** (5 s), the focused sprite plays on to the next time
its loop is at its first pose, which every loop holds between its gestures,
holds there, and asks for no more frames: a still home draws nothing but the
heartbeat's one frame a second (src/pace.h). A sprite whose loop never shows
its first pose rests on its first frame. Any press wakes it at once and with no
jump: the loop goes on from the end of its rest, the pose shown the first step
the loop takes out of it, and it rests again after **home-rest**. It is never
cut mid-gesture, so settling can end up to one loop after the 5 s
(src/homerest.h; tools/home-check.c holds the times).

Nothing a step on the home does waits on a file *(2026-11-19: on the Pixel 2
the home's frames stalled to 50 ms and more as the cursor crossed systems)*:
the stills and atlases are decoded on the art workers, and an atlas arrives
in the texture's format and is kept as it comes, never copied on the frame;
the focus draws its still until its atlas is in. The focused system's shelf
- its covers' paths and files, MP4's album covers - is asked for ahead of A
only once the cursor has rested on it 400 ms, not on every step: a shelf
opened sooner asks for its own as it draws.

**Games:** the selected **Cover row** design has a straight horizontal row of
real box art: the focused cover large and flat in its 384 x 328 box, and two
covers either side of it, five in sight, turned as MP4's album row turned
its side cards (its coverflow, until MP4's shelf became a games shelf's in
11.67): 0.82 radians, the near edge outward, seen through the same weak
perspective, the far edge shorter. The near pair is at 72% and 290 out, at
side alpha 150, the far pair at 56% and 458 out, 48%, standing partly past
the screen's edge for the widest boxes;
a cover sliding in comes from 560 out, unseen, its picture decoded before it
shows (src/games.c's seats). A turned cover is narrower, which is what lets
five fit with the focused one at its size, and the near pair stays clear of
the focused cover for every shape of box. *(2026-11-18: more covers than
three, the furthest ones a bit inclined as in the MP4 player; three flat
covers before, the two beside at 72%,
42% and 390 out.)* A turned cover is drawn as MP4's are, in upright strips
through the GPU's geometry (8 a cover), every texture coordinate inside 0 to
1, as the handhelds' SDL 2.32.10 draws nothing for one outside. Every cover
keeps its aspect ratio. There is no reflection or added card frame. The full
scraped title appears below, followed by play time and the achievement
count. Missing metadata is omitted rather than invented.
A is **Resume** only when the existing resume path is available, otherwise
**Play**. B returns to systems, START steps the shelf's View on, Covers to Grid
to List to Video and round (11.39, 11.47, 11.57), Y starts the game from the start, and X opens game details, whose
facts end with the game's File, brackets and all (11.69), and whose last row is Delete Game (11.31). The foot spreads their hints from B at the
left to X at the right (11.4).
Long titles wrap or fit within their region, clear of the action and footer.
**A game with no art** gets a card of its own (src/cardart.h, drawn by
src/ui.c's game_art_card on the art workers), the same in both themes, as a
box is:

- **Its ground** says the system without anyone's trade dress: a gradient
  in the system's color, the texture of its era (Bayer dither for the 8-bit
  systems, scanlines for 16-bit and arcade, low-poly shards for the 3D
  systems, LCD dots for handhelds), a shape (a band, a disc - a sunset on
  the scanline era - or two stripes) and a second color picked by a hash of
  the name, and the system's own art (res/system-icons, ours) faint in a
  corner. A grey system's hash mixes a hue in. The same name, the same card,
  always; a shelf of games with no art is varied.
- **Once played** the ground is the game's own frame of play, blurred,
  dimmed and turned a little toward the system's color: Diatom keeps one
  frame a minute into a game's first play, <rom>.card.bmp, and never writes
  it again; until then, the Auto slot's picture.
- **The name** is one treatment on every card, every system, played or not,
  so a shelf, the Grid and the list are read the same way: the title face
  (Lexend SemiBold), as the shelf writes the name; hard left at 44 of 512;
  its first line's capitals at 38% of the card; at 60 on every card, smaller
  (50, then 42) only for a word wider than the card or a name past four
  lines; what follows " - " under it at 36 in up to two; balanced lines,
  never a word of three letters or fewer alone at the end; near-white on a
  dark band across the card, feathered; the system's rule under it. The era
  is in the ground, never in the letters. At least 5:1 on the band over the
  brightest ground any system can make (tools/cardart-check.c).

- **As the cover row stops on it** (src/focusfx.h): one light crosses the
  card, once, over **sheen** on the turn curve - a soft band leaning across
  it, kept inside its round corners - and a played game's blurred frame
  turns sharp over **sharpen**, the sharp card asked of the art workers for
  the focused card alone. Nothing loops: a still shelf draws nothing, and a
  press stops both at once. Not on the Grid or the list. ZyperOS has no
  Reduce Motion setting yet; the sheen is the one to honor it when it comes.

An album with no cover keeps the theme's generated text card.

**Art badge** (src/artbadge.h): a small mark on a card's art that says one
thing about it, at the art's top left - the corner opposite the video snap's
mark (11.19), and clear of the middle, where a cover's subject and title are.
A glyph on a **surface** disc AB_D 40 across, inset AB_INSET 12 from both
edges, over a soft shadow of **ink** (down 2, softened over 6, 28% in Beard
and 47% in Salt & Pepper), so the glyph has the theme's ground under it on
any art; drawn by signed distance on the status marks' 24-unit grid, 3:1 or
better on its disc in both themes. Disc and inset scale with the card as the
row scales it (a near side cover's is 29), at the turned corner of a turned
cover and as large as the cover is there, the card's fade fades it, and under
20 there is none. It is the same component everywhere it is used:
- The favorite's heart is no badge (below): it leads the game's name.
- On MP4's **All** (11.14), what each card is, in **accent-ink**: an
  **album**, the top bar's two beamed notes; a **book**, an open book; a
  **video**, a screen with a play mark cut out of it. On one kind alone the
  shelf says it, and no card carries one.

*(2026-11-09: a small heart badge on a favorite game, and on All a small
badge saying what it is, in the heart's badge component and style. On the
card, not beside the title on the page: a
title's heart says it of the focused game only, while the card's goes with
every cover in sight as the row moves, and it is where the tutorial's Keep a
Favorite step already pops it.)*

**The favorite's heart** leads the focused game's name on the games page, in
**favorite** (draw_heart), centered on the name's capitals, and the name moves
over for it. Not on Favorites, where every game is one, and on no card.
*(2026-11-09: the heart was very hard to see, so it moved to the left of
the title, and the Favorites page shows none.)*

The original game and music identities, saves, launch paths and controls do
not change with either home layout or with scraped display names.


**Under a game's name** on a games shelf, in **chrome** and **text-dim**: on
**Favorites** the game's own system ("SNES", the full name as the Gallery
shows it) right under the name, at cap y 628 in the second line's place when
the name takes one line, ending by x 760, clear of A's hint; under a name of
two lines, or one too long for that place, it leads the line below. That line,
at cap y 664, has "Played ..." and the achievements, 32 apart. On a console's
own shelf, whose heading names it, there is no system. A part that would pass
x 960 (the right margin, as the left) is left out with the ones after it.
*(2026-11-07: on Favorites, the system under the game's name; then, seen
at y 664 with a big margin, right under the name.)* On **Recents** the line is the system and when the game was last played,
"SNES · yesterday 21:40" (11.48), as on Screenshots it is when the shot was
taken (11.68).
### 11.2 Rail
**bar** high, **track**, the marker a window onto every item's color.

### 11.3 Menu panel
**surface**, **radius.panel**, a 3-unit **edge** frame, **elevation.panel**,
over **scrim.menu**. Centered, 24 from the screen's edges, but never above
y 96, clear of the header row (11.12), which stands over
every screen a panel opens on; a list too tall for that scrolls in its
window. Heading in **label**, **text-soft**, over a 2-unit rule
in **edge**, a system's menu and the in-game menu's too. Rows in **menu**:
live rows **text-soft**, values **text-dim**, dead rows **text-dim** at both.
The focused row is an **accent** fill, **radius.row**, its label and value in
**on-accent**. More rows above or below: a small triangle in **text-dim**,
24 by 12 (`ds_more`), as on every list. An option's list (below) that
ends in a footer (a rule and only notes under it) and does not fit keeps the
footer still under its rows (`menu_style.pin_foot`): the rows above the rule
scroll in what room is left, as a card's body scrolls over its pinned
footer. The footer is the first rule of the rows' tail that holds only rules
and notes, so a rule between two groups of rows above it stays the list's
(the Hotkeys list's, 11.61); and the more mark under the window has its own
room over the footer's rule, never on it. Elsewhere a long list's footer goes round with its rows.
Opens and closes as 8.2 says.

**Option rows, one rule (1.0.6).** A row whose value is one of several
choices answers the same way on every page - MENU, a system's menu, the
MP4 shelf, the in-game menu's Game and Display tabs, Theme, Night Mode's page,
Video Snaps, Menu Music:

- **More than two choices: A opens their list**, a panel of its own under
  the row's name, the choice that is on ticked and the cursor on it; A
  chooses one, B leaves it as it was. Its words begin with a capital, as a
  list's rows do, where the row's value may be "never" or "stereo". Where a
  choice needs saying what it does, the list says it, for the choice under
  the cursor: two lines under a rule, always two, so the panel holds its
  size as the cursor moves - the row itself says only its value.
- **A choice with a picture** (Display's modes, 1.0.6; `src/ds/preview.h`,
  section 15): the list has a column at its left, as the Controls tab's
  handheld has, **preview-gap** (32) from its rows, and in it the
  handheld's screen in small (4:3, **ink** where the picture is not, framed
  in **edge**'s `DS_FRAME` line, its corners the focus fill's,
  `DS_RADIUS_ROW`) with what the choice under the cursor does to the game,
  and its sentence under that in **type.meta**, **text-soft**, left, lines
  40 apart, up to six (four in the widest column), in a room as tall as the
  set's tallest, so nothing moves as the cursor does. The column is at the
  list's left, where the Controls tab's handheld is, so the two pictures
  beside a list sit in one place (the sheet approved for 1.0.6); the rows
  keep their right edge and their values. In a game, the paused frame at the size and shape Diatom
  said, placed as Diatom would (src/dmodefit.h, held to Diatom's own
  arithmetic by make check-dmodefit); on a shelf, the game under the
  cursor's last frame, or a drawn scene for one never played. The column
  is **preview-col-w** (336) units, narrower where the choices run long, to
  **preview-col-min** (200), so every choice keeps its words; the list is as wide as the column and its
  longest choice need (`menu_pick_hover`, src/menu_pick.h).
- **What the cursor shows** (`src/ds/hover.h`, section 15). A list whose
  choice can be seen or heard shows the one under the cursor from the frame
  the cursor reaches it, before A takes it; B, MENU or POWER put back what
  is kept, and nothing is saved until A.
  The tick stays on the kept choice, and the list's width with it. Four
  kinds, by what the choice changes:
  - *On the whole screen*: Appearance (the theme Light, Dark or Auto gives
    now), Accent, Light and Dark Background, Folder Color
    and Highlight (Theme; a ground of the theme that is not on shows that
    theme while its list is open), MENU's Shader and Strength, Home Screen and Battery Icon (the shelf behind the list, the
    corner's battery), Night Mode and Night Warmth (the warmth that choice
    gives now), Screen Colors' Look, Language (every word, as the first
    start's language step), Time Zone (the corner's clock), and a system's
    Sort By and View and MP4's Show, Sort By and View (the shelf behind the list,
    on the same game).
  - *In the speaker*: UI Sounds and Audio Channels (the cursor's own click
    in that voice, through those channels), Menu Music's Volume, and its
    Track once the cursor rests half a second on one (B goes back to the
    track that played, from its start).
  - *Felt*: Rumble, each level buzzed as the cursor reaches it, the kept
    one too (the hover's `at`).
  - *On the lights*: LED Lights' Color, Effect and Brightness, the look at
    rest on the handheld's RGB lights as the choice would make it, said to
    the gauge again each second while the list is open (the hover's `at`,
    11.27).
  - *A picture beside the list* (the column above): a system's Shader,
    Strength and Display, Border and Handheld Color, Timing, Super Game
    Boy, Recents' Card Picture, MP4's Player Look, the Equalizer's presets,
    Folder Color and Highlight (beside their whole screen), a DS game's Screens (the paused game in that layout), Quick
    Slot (the slot's saved picture, its time under it, Empty for none), and
    a Controls button's jobs (the handheld beside the list lights the
    button and the one its job would swap with).
  - *The page's band over the list*: On-Screen Stats' Corner, Edge
    Distance, Opacity and Text Color keep the strip of the paused game,
    the stats where and as the choice puts them.

  No preview, and why: FN Switch (what a flip of the switch does, which the
  switch shows when flipped), Screensaver and Auto Off (a wait), Charge Limit (how
  far the battery charges), Night From and Until (a time of day; Night
  Mode's own rows show the warmth), Core and a DS game's Game Language
  (only in a game), Disc (it swaps the disc: an action, never on a hover),
  Video Snaps' Sound (no snap plays there). A show is made once a move,
  never each frame; Sort By and Track wait for the cursor to rest. While a
  list shows a choice that is not kept, nothing that keeps the screen's
  state writes it down (the boot screen's words, the night's hours, a zone
  Auto found: `ds_hover_showing`). `check-hover-sweep` shows every choice of
  every list on five cards and fails on a database row or a file written,
  or a page that reads otherwise after.
- **A row with a scale** (Screen Colors, 1.0.6; `src/ds/scale.h`, section
  15): a value from -range to +range, zero in the middle, is a graded bar
  where its value would be, its row's words at the left as any row's. The
  track, 16 high in an **edge** ring, says in its colors what the scale
  does: cool blue to warm orange, green to magenta, one grey parting to
  black and white, a color's grey to the color at its fullest, darker to
  lighter mid-tones. Marks under it at the ends and halves and zero's
  through it, the tallest; the value a knob 32 across, a ring in **text**
  round the panel's **raised**; the number after it, signed, its digits
  tabular ("−3" with a minus sign, "0", "+5"). The bars of a page start
  together, past the widest of their rows' words, and are never under 192
  units, so a row's words stay at most about 313 units in every language.
  On the focus fill its marks, ring and number are **on-accent**. A row
  carries it as its value (`ds_scale_value`); the panel draws it.
- **A color chart** (Screen Colors; `src/ds/colorref.h`): what a color
  setting is judged on, the 24-patch chart photographers use (skin, sky,
  foliage, the primaries and their mixes, six greys), a sixteen-step grey
  ramp and the hues in a band; four across in a column beside the rows,
  six across in a list's picture. The setting changes the whole screen, so
  the chart shows it as the panel makes it.
- **What the cursor shows** (1.0.6 rc.2; `src/ds/hover.h`, section 15):
  a list whose choice changes how the whole screen looks shows the one
  under the cursor from the frame the cursor reaches it, once a move and
  never each frame; the tick stays on the kept choice, and B, MENU or
  POWER put back what is kept before anything else runs - nothing is saved
  until A. While a list shows a choice that is not kept, nothing that keeps
  the screen's state writes it down (the boot screen's words, the theme
  file: `ds_hover_showing`). Theme's four lists (11.42); Folder Color's has
  a picture beside it too, since no folder is on the list. `check-hover-sweep`
  shows every choice of them and fails on a database row or a file written,
  or a page that reads otherwise after.
- **Two: A turns it over**, unless the two need a picture to tell apart:
  **Timing** (Smooth or Exact, a GB, GBC, GBA, DS or Genesis shelf's)
  opens its list on A all the same (`menu_choice.list`), Left and Right
  still turning it over. Its picture is the two ways slowed down, in the
  dark theme's colors as a game's screen: a ball crossing a small screen a
  step a game frame, a refresh every 160 ms, and where it was at the five
  refreshes before behind it. Smooth's steps are even; with Exact a refresh
  now and then shows the frame before again, the ball stopping for one,
  its two places ringed in the accent - one refresh in four here, one in
  about 170 on the Pixel 2, so it can be seen at all. Under it, what each
  does in a sentence. *(1.0.6 rc.2: the timing screen explains and shows
  it.)* **Super Game Boy**'s two open their list
  the same way, a picture of each (11.58).
- **Left and Right step every row**, as before, and show the change at
  once, so a look before choosing is one press away. A scale (minutes,
  percent, volume) stops at its ends; a set of names goes round. **A never
  steps a row of more than two choices**: it opens their list.
- **A row that opens a page and says one of its choices** steps that
  choice on Left and Right in place, and A opens the page: MENU's Theme
  (the accent), Night Mode (the mode) and Screen Colors (the look), and the
  in-game menu's Screen Colors *(2026-12-13: "a row with several options
  opens its list on A, and Left/Right changes the value"; Screen Colors only
  opened, and Hotkeys' MENU Button and Hold to Unlock changed on A)*.
- Not option rows: a row that opens a page and says no choice (LED Lights,
  Player 2, Wi-Fi, Storage: a state, named in `check-menu-rows`' status
  rows), Date & Time's year, month, day, hour and minute (digits of one
  value), a row with a scale (Screen Colors' Temperature, Tint, Contrast,
  Saturation and Gamma: one value on a graded bar, Left and Right moving
  its knob to its ends, A doing nothing), a Hotkeys action (its key chord,
  or None until one is set: A takes a new chord, Left and Right leave it),
  and rows with a list of their own (Language, which Left and Right
  leave alone, as a language put on restarts the game's resident; Time
  Zone; a Controls button; Screen Colors' Look, whose list the page opens
  with the whole screen in the look under the cursor, Left and Right
  stepping it as on MENU's row).

It is one runner, not code on each row: a page's build gives each option
row a table of its choices (`menu_choice`, src/menu.h) beside its rows, as it
gives their sound classes, in the order its Left and Right go; the runner
opens the list (src/menu_pick.c) and applies the choice by sending the row's
own Left or Right as many times as it is away (`menu_choose`), so a screen
needs no code to apply one. `check-menu-rows` fails on a row that steps with
no table, unless it is a switch or a pair, on a table that says
something other than its row, on a table whose row Left and Right do not
step, and on a row that says a value Left and Right do not change unless it
is a status row; it reads MENU, a system's menu, Theme, Night Mode, Screen
Colors, Hotkeys (MENU's and a game's), the in-game menu, Video Snaps, Menu
Music, On-Screen Stats and LED Lights.

**Lists go round.** Down on the last row that can be selected goes to the
first, and Up on the first to the last, in every menu list - MENU, a
system's menu, the in-game menu, a screen's rows, MP4's list, the
achievement list, Storage, the two answers of a question. A **held** direction stops
at the end and stays there, playing **edge** once (9); the next press goes
round, heard as any step. It is one rule in one place, `menu_step_round`
for a press and `menu_step_sel` for a hold (src/menu.c), and
`menu_step_index` for the loops that keep a plain index. *(2026-11-12: I
want lists to go round, and a held direction to stop at the end. From 1.0.1
to then they stopped at both.)*

**A held list goes faster.** Up or Down held on a list repeats every 90 ms
for its first second, every 50 ms to 2 s, and every 30 ms after: 10, 20 and
30 rows a second at 60 frames. It still stops at the end with **edge** once,
and a new hold starts slow again. The focus fill and the list's give glide
in **quick** made as much shorter, so they are on the row before the next
repeat. One clock, `repeat_list_rate` and `repeat_glide` (src/keyrepeat.h),
under `in_repeat`; `check-listhold` holds it. Every list, the game lists
too: a shelf's List and the rows of its Grid (11.39, 11.47), the rows of
the home's Grid (11.1) and Storage's list (11.32), a row at a time, their
window, focus and covers' weights gliding as much quicker
(`repeat_paced`, the same rule for a glide timed from its start);
`check-listhold-games` holds them in the launcher. What is not a list keeps
the one pace (`in_repeat_even`): a jump along a row that goes round (Up and
Down on the home's Spotlight and Gallery and on the cover row, a group or a
letter at a time), and the keyboard's grid. *(2026-12-12; the game lists
2026-12-13: any list held goes faster the same way, so Storage's held
letter and five-row steps are gone.)*

**A list's page goes by the same rule.** Where L1 and R1 page a list - the
shelf's list (11.39) and grid (11.47), the home's Grid (11.1), the
achievement list - they go a screenful on, or to the end where less is
left (the same column on a grid), so a list that fits on one screen gets its
two ends; from the end itself a press goes round to the other end and a
**held** one stops there, playing **edge** once, as a held direction does.
One rule in one place, `gg_page` (src/gridrule.c), with the press or the
hold. Tabs (MENU's, the in-game menu's) and a row (the home's Spotlight and
Gallery, the cover row, the Video view's band) are not lists: their L1 and
R1 go round held or not, as their Left and Right do. *(2026-11-23, with the
List View lab: before, the shelf's list went round on a hold, the grids went
to the end and round, and the achievement list never went round.)*

A list that fits its panel sends the focus fill back to the other end in
**quick**, as any step. A list longer than its panel **goes on**: after its
last row comes a seam, a row's height with the heading's rule across it,
and then its first row again, without end either way, so going round is
one step and the window scrolls through the seam as it scrolls through rows
(`menu_loop_*`: slots, where slot s is row s mod (n + 1) and the seam is the
slot that comes to n). Both triangles show on such a list, since there is
always more.

**A question with two answers** *(my picks in the confirm panels lab,
2026-11-22: the UI has to be flawless and consistent)*. Every question the
launcher asks with two answers is one panel, 42 of them in one table (`src/confirmq.h`): Delete
Game, Wi-Fi's and Bluetooth's Forget, Storage's, Downloads', Reset, the USB
offer, Update Channel's Switch to Test. A
question with three answers or more stays as it is (11.18, 11.36).

- **The heading is the action** ("Delete Game", "Forget Network", "Reset
  Hotkeys"), in Title Case and never a question; **the item's name is in
  the question** ("Delete Castlevania - Symphony of the Night? Its saves and
  states, cover and video go too. This cannot be undone."), however long:
  it is never moved to the heading. A heading too wide for the panel is
  broken onto two lines, never slid.
- **The question wraps** to the answers' row: the panel's width
  (`menu_std_width`, at most `menu_most_w`'s 864, the 4:3 room on the Smart
  Pro's wide canvas too) and its pads, less confirm-inset (26) on each side,
  so its lines stand as wide as the two slabs under them (my pick on
  1.1.1-rc.8, 2026-12-01: wrapped to the content's width and balanced, Switch
  to Test read as a narrow column over a full-width row). Filled, each line
  as full as it goes and the last one shorter, not balanced, and centered in
  **menu** **text-dim**, lines 67 apart. When its
  lines do not fit over the answers it is set in **meta** (lines 55 apart),
  never under it; only past that does it scroll itself in its room, as a
  card's body does, which no question in the launcher needs
  (`check-confirm`). Nothing is cut and nothing slides: until 1.1.0 ask_panel
  dropped the lines past four, and 14 questions slid in one row. A rule in
  **edge** divides it from the answers where there is room.
- **The answers side by side**, each a raised slab (**raised**,
  **radius.row**), confirm-inset (26) from the panel's edges and
  confirm-gap (24) apart: 408 units each on English's panel. **The safe
  answer on the left** (Cancel), the cursor on it as the panel opens; on a
  question whose answers both go on, the one the cursor started on before
  (Turn On Wi-Fi, Without Cheats, Keep Asking). The focused one is the
  **accent** fill, its words **on-accent**, as every focus; the fill glides
  between them in **quick**. An answer's words are in **menu** while both fit
  their halves (confirm-word-pad, 24, either end), in **meta** together when
  one does not, and the two stack the panel's width only when one does not
  fit its half even in **meta**, Up and Down moving them then.
- **The answer that loses what no press brings back** (files, a password,
  play since a save, your own buttons, a pairing, unpacked games: 34 of
  the 40) has its words in
  **warning** at rest, the lime fill when focused. A question whose answers
  both go on marks neither.
- **B's glyph** (11.9, each handheld's own, confirm-glyph 40) is before the
  word of the answer B gives, confirm-glyph-gap (14) from it, in
  **on-accent** on the fill: B gives the safe answer, never one that stays.
  Where the left answer itself does something that stays (the USB offer's
  Keep Asking, kept for good; PICO-8's Later, which closes the menu) or the
  answers both go on, B leaves with nothing done and no answer has its
  glyph. There is no foot of hints.
- **Keys.** Left and Right move between the answers and go round; a held
  one stops at the end and plays **edge** once; Up and Down only play
  **edge**. A takes the answer under the cursor; B its own answer; MENU
  leaves with nothing done, as from any screen, and POWER turns the
  handheld off with nothing done (over a game, it stops the game). A
  question that comes by itself keeps its guard (11.36).
- **Motion.** It opens in **move** from 96%, as every panel. The answer
  taken, by A or by B, presses (**press**, its slab and its fill to
  confirm-press, 94%), then the panel closes in **exit**; a press during it
  ends it at once.

It is one drawer and one run: `src/ds/confirm.h` lays it out and draws it,
`confirm_ask` (src/main.c) runs it, a screen names its question and gives
its words (`cq_text`). `check-confirm` holds the table, the keys and every
question in every language on the Pixel 2 and the Brick; `--ask NAME` shoots
any of them (check-i18n-shots' `ask-*`).


**MENU's tabs.** MENU is in six tabs, **Games**, **Display**, **Sound**,
**Connections**, **System** and **About**, and **L1** and **R1** go round
them (src/sys_menu.h, `sys_menu_tab_of`). The heading band is the tab row:
the tab that is on in **label** **text**, centered where the heading was,
and the home's underline, an **accent-ink** bar 6 high, on the heading's rule
under its name. The row has the whole band: the L1 glyph (11.9's pill at 40,
as the keyboard's action keys) at the content's left inset and R1 at its
right end, which is a grid step and a half before Zyper, or the content's
edge with Zyper off (3.5). Between them, the tabs either side in **meta**
**text-dim**, two each way, going on round from the tab that is on as far
as they reach; whatever reaches an end fades into it over 64 units, so a
long name shows as much of itself as fits and is never cut hard
(`ui_text_faded`). *(2026-11-12, from my test of 1.0.5: the full width up to
Zyper's icon (if present), fading away at the ends before the shoulder
buttons. Until then a neighbour that did not fit whole
was left out.)* A press slides the rows out the way it went and the next
tab's in from the other side, 64 units and faded up, and the tab row the
same, 96, in **move** on **out**, the glyphs holding still; the bar takes
the new name's width. The
panel is as tall as the screen allows on every tab and as wide as the widest
tab's rows, so it holds still as the tabs go round. MENU opens on Games after
a start, and after that on the tab and row it was closed on, until the
handheld powers off; on Connections' USB Device while a plug waits for its
answer (11.36). A system's menu is one list.

**The in-game menu has tabs too**, four of them, **Game**, **Display**,
**Controls** and **Achievements** (11.46), in the same tab row from the same code: the tab set (names,
count, the tab on, the move) is passed in `menu_style.tabs` to the tab row's
part, `src/ds/tabs.c` (`ds_tabs_draw`, `ds_tabs_bar`, `ds_tabs_turn`), so MENU's six and the in-game menu's
three are one component, and the neighbours shown either side are at most
(count - 1) / 2, one each way for three tabs (11.28). *(2026-11-13: I wanted
the in-game menu to look like MENU, and the Controls tab needed the room.)*
*(My picks in the menu tabs mockups, 2026-11-12: the tab row as drawn, the
groups, "Connections" and "Display" for the tabs' names, and MENU opening
where it was.)*

| Tab | Rows |
|---|---|
| **Games** | Search Games, Play Time, Random Game, Downloads (11.53) |
| **Display** | Appearance, Theme, Home Screen, System Order, Home Systems, Game Names (11.71), Battery Icon, Screensaver, Shader and Strength (ZyperOS's own screens', 11.50; not on the Smart Pro), Screen Colors, Night Mode (its page: Night Mode, Night Warmth, Night From, Until) |
| **Sound** | Audio Output, Audio Channels, Equalizer (11.60), UI Sounds, Menu Music, Rumble (a handheld with a motor ZyperOS runs, 11.54) |
| **Connections** | USB Device (while a plug waits), Wi-Fi, Bluetooth, File Transfer, USB Accessories, Developer Mode, ScreenScraper, RetroAchievements (the accounts, 11.53) |
| **System** | Date & Time, Clock, Language, Hotkeys, Sticks (11.74), FN Switch (a handheld with the switch, 11.82), Power Button, Auto Off, Charge Limit, LED Lights, Storage, System Update, Update Channel (11.17) |
| **About** | About ZyperOS, Controls, Show Tutorial |

**Wi-Fi and Bluetooth forget after asking.** X on a saved network (Wi-Fi)
or a paired headset (Bluetooth) asks first, a question with two answers
(above): **Forget Network**, "Forget Casa 5G?" (and "You are connected to
it and will lose the network." on the one the handheld is on), or **Forget
Headset**, "Forget WH-1000XM4? Pair it again to use it.", Cancel and
**Forget**, the cursor on Cancel, Forget in **warning**. *(Bluetooth's forgot
at once until 1.1.0; my call, 2026-11-23, after the confirm panels lab
listed it: it asks as Wi-Fi's does.)*

**A headset's sound follows the Bluetooth screen.** A headset connected
there takes the sound at once, MP4's and a game's, whether Bluetooth was on
at the start or turned on there: the loop that keeps a remembered headset
connected and says where the sound goes (`bt_reconnect`, sd/zyperos/bt-alsa.sh)
runs from either, one of it. A headset **disconnected** there stays so: it
is not dialed again until it is connected there again, forgotten, or the
handheld restarts (`/tmp/zyperos_bthold`, src/bt.h). "It did not connect"
waits up to five seconds for BlueZ to say the headset is connected.
*(2026-11-27, a Brick on 1.1.1-rc.1: the sound stayed on the speakers until
a restart, a headset disconnected came back by itself, and the failure
showed over a headset that connected.)*

A row added to MENU goes into `pm_row` where its tab's rows are and into
`sys_menu_tab_of`, whose switch the compiler holds to every row.

**A panel of pages** (Left/Right turns them: About ZyperOS, MENU > Controls,
a game's Controls) says which page it shows at the heading's right, in
**meta** **text-dim**, "2 / 5", with the same room kept free on the
heading's left so the centered title never meets it; and has no footer
saying so ("Left/Right: more" is gone). 2026-11-06, for every panel of
pages (the Controls pages lab). Without the footer six rows
fit under the heading; a heading too wide beside the count gives way to a
shorter name ("Controls: GBA"). A page with no cursor that does not fit
scrolls itself, so every Controls page is measured with the font
(`--controls-fit`, in check-controls-shots).

A key or a token is shown as four bullets and its last four characters,
"••••1a2b", and nowhere in full: a value in a row (MENU > Downloads > Settings), a
link on the File Transfer page. Notes under a rule fit the panel on one line
each, about 30 characters at **menu**; a longer one is said in two.

### 11.4 Key legend
**Button hints** are the form now (2026-11-10, src/keyhints.h): what each
button does as a row of the button's glyph (11.9, 32 units) and its word in
**chrome** **text-soft**, 12 between them, 32 between hints (at least 16
in a spread foot), as the
shelves' feet have always drawn them. One component lays them out: a list
of {button, word} in order, as many in a row as fit, rows 44 apart, never
a hint cut or split, centered under a panel's tiles or spread across a
screen's foot (Now Playing's grows upward from its line). The d-pad's
Left/Right ("< >", `KEYHINT_LEFT_RIGHT`) is the d-pad itself, the tutorial's
cross a quarter larger than a face's glyph, its left and right arms a step
darker with their arrows (since 1.0.6; a pill with the signs before). Words are res/strings' keyhint.*
or a screen's own. **Every hint's word starts with a capital**, everywhere:
"Close", "Stop", "Turn On", "Skip", Title Case in English and a capital
first in every language that has capitals (2026-11-28, after a lowercase
"close" on the Link Cable page; `legend_form` in tools/legend.h holds the
checks to it). This is the one statement of the rule. Under every
question in tiles (11.18, 11.23, 11.36) and Now Playing's foot. *(One
component across the UI.)*

The game shelves' feet are one too since 2026-11-13, on every screen's foot
(720, `DS_FOOT_Y`, every screen's), spread from x 64 to
960: B, START (List or Covers), Y when the game resumes, X. They were at
fixed places (B 64, Y 432, X 832), with no room kept for a fourth.

Since 2026-11-11 every legend is one: a panel's foot (Wi-Fi, Bluetooth,
Play Time, Date & Time, Developer Mode, Album Art, File Transfer, every "B
Close" and "B Stop"), the hotspot's page and the tutorial's "(START) Skip".
A screen hands a panel its list packed as a row's label
(`keyhints_legend`), and the panel draws it centered on that row; the
checks read it back as text (tools/legend.h, `legend_text`). The words are
keyhint.*, each language's as it wrote the old legend's. The older text
form, "A: go   Y: by game", is gone.

### 11.5 Keyboard
The whole keyboard of src/keyboard.c, every decision in it kept because each
saves presses on a D-pad: four rows of ten keys with the digits on every
layer, three layers (letters, capitals, symbols), the grid wrapping at every
edge; the face buttons are verbs - A types, B deletes, X shifts, Y goes to
the symbols - L1/R1 move the cursor, START is done, MENU cancels; the text is
never hidden. A sign-in's two fields are one keyboard (`kb_prompt_fields`):
Done on the user name goes on to the password under its own title, the
panel staying up, and MENU cancels both. *(2026-12-09, the accounts lab: one
credentials page; it was two keyboards, one closing and the next opening.)*

Under the grid, an **action row** of keys that do the same as the buttons:
shift, symbols, space, delete, done. Each shows its button's glyph beside its
label (X shift, Y #+=, B delete, START done; space is drawn as the space
mark), and X's and Y's labels follow the layer ("unshift", "abc"). One line
under the row, in **meta** **text-dim**, names the two with no key: L1/R1
cursor, MENU cancel. A has no caption: it is OK everywhere. *(
2026-11-04, in the keyboard lab: the action row, with one quiet line instead
of the two rows of seven captions it had.)*

The panel is a menu's around the keys: a menu's padding at each side (about
940 wide in all), its heading band and **edge** rule, its top at a tall menu's,
and the field as wide as the keys, so their edges line up. *(2026-11-11: it
had a tighter band, no rule and a wider field than the keys, and sat higher
than a menu.)* A button and its label fit in each action key at
**meta** size. In Lexend the longest, "unshift", has 3 to 4 units to spare at
each side of its key; a face that sets it wider gives up half the gap between
button and label and then the end of the label, never the key's edge. Keys are
**raised**, **radius.key**; the selected key is the **accent** fill with
**on-accent** text, its glyph outlined in **on-accent**; the field is
**ground** inside an **edge** line, with a 3-unit **accent-ink** caret (lime
ink, since the fill's lime is 1.3:1 on Beard's ground). A press pops the key
in **press** and plays **accept**; a delete plays **back**.

**The number pad.** *(2026-12-11: the Link Cable's Join opened the whole
keyboard for a code of four digits, and a code is typed on a phone's keys,
not on a QWERTY. My call: a number pad of its own, the keyboard's sibling,
for every field that takes digits alone.)* A field of digits alone gets a
phone's keys instead of the keyboard (`kb_prompt_digits`, called as
`kb_prompt` is; its layout and moves in src/kbnav.c): **1 2 3**, **4 5 6**,
**7 8 9**, and under them **delete**, **0** and **done**, the two keys of the
action row a number has, each with its button's glyph beside its word as
there (B delete, START done). It is the keyboard's panel to the unit: its
title, rule, field and quiet line where they are over the letters, the
three keys of a row across the keys' width (274 each, the keyboard's gaps
between them) and the four rows in the room of the keyboard's five (76
high), so it opens where the keyboard would and the title has the same
room. The same keys (**raised**, **radius.key**, digits in **menu**
**text-soft**), the same **accent** focus with **on-accent** ink, the same
press pop and sounds: A types and plays **accept**, B deletes and plays
**back** (held, it repeats, and so does A held on delete when the press
began there), START is done, MENU cancels, and the quiet line says only
**MENU Cancel**. A key with no room plays **edge**, as the keyboard's full
field does.

- **It opens on 1**, the first key of every code. Up, Down, Left and Right
  go round at every edge, as a list does: Right from 3 is 1, Up from 2 is
  0, Down from done is 3. A step plays **move**.
- **The focus glides** from key to key in **quick** on the **out** curve,
  from wherever it is when the next press comes, round an edge too, as a
  menu's fill goes back up its list (8.2, 11.3): the lime moves, and each
  key's ink is **on-accent** where the lime is over it. No new token. (The
  keyboard's focus still steps from key to key, section 14.)
- **A field of so many digits** (`places`; the Link Cable's code, four)
  shows each place: a digit typed stands centered in its own, so none moves
  once typed (4's tabular digits), and each place still empty is a short
  bar in **text-dim** on the line the digits stand on. A place is the
  widest digit's width and a grid step at each side, the places three steps
  apart, centered in the field; the keyboard's caret stands in the gap
  before the next place. A digit past the last place is not taken (**edge**),
  and START or done with a place still empty is refused with **deny**, the
  empty places saying why; with all filled it is taken. A field of any
  number of digits is the keyboard's field, its text from the left.
- **No layers and no cursor.** X, Y, L1 and R1 have nothing to do here
  and play **deny**: a code of a few digits is typed again faster than a
  cursor walks it. X is not the page's Quit while the pad is up, as it is
  not while the keyboard is.
- Fields that take digits alone, and so the pad: the Link Cable's code
  (11.72). Every other field takes letters (a Wi-Fi password, a name, a
  search, an account, an API key) and keeps the keyboard.

### 11.6 Volume and brightness bar
A pill (src/osdbar.c) 452 x 64 at the top center, 22 below the top edge:
**surface** at 93%, **edge**, **elevation.bar**. The mark - a speaker whose
three waves grow arc by arc, each over its third of the scale, with a cross
at silence, or a sun whose disc and rays grow - in a 52-unit box 42 units in
from the pill's left end, 13 units clear of the first segment at its
largest; it follows the level in **quick** (out), up and down. It is in
**accent-ink** for volume and **light** for brightness, and one segment per
step in the same color over **track**. In **quick** (out) sliding down 14,
held **hold.bar** after the last press, out in **fade.out**. The same pixels
on the shelf, over a Diatom game and over a port. Over a port portkeys puts
it, with whatever else is up over the port ("Getting hot", over your PICO-8
the disc and On-Screen Stats), in one frame on the panel's cursor window on
the Pixel 2, the R36S and the G350, and on the Brick, the Brick Pro and the
Smart Pro on a layer of the display engine's own above the port's picture
(channel 2, as TrimUI's own system puts its notices there): the same pixels
from the same code, turned on the Smart Pro as its kernel turns the port's
picture, the layer off as the last thing up goes, nothing of the port's
taken or waited for (tools/pklayer.h). Diatom reads the theme
from `/tmp/zyperos-theme`, which the launcher writes; portkeys, over a port
the launcher has exited for, reads Appearance from the launcher's database
and resolves Auto by the launcher's rule in the zone Date & Time saved, and
reads the file only when the database cannot be read, so a hand edit of the
file changes the bar over a port only then.

On the Pixel 2 brightness has twelve rungs, equal ratios from 9 to 255
(src/device/pixel2_levels.h). The backlight itself goes no lower than 17, so
the two bottom rungs keep it there and the display's gamma table takes the
light to 13/17 and 9/17 of it (src/panelgamma.h): the launcher, Diatom and
portkeys each set the table from the value in sysfs, which is the rung's
name. Moving between those two rungs blinks one frame at the floor: the
PX30 loads its table with the table off. A rung kept before 1.0.6 moved once
to the new rung nearest its light. The player's Screen Colors (11.42) go in
the same table, on every rung. *(Discord, 1.0.6: "one or two dimmer
steps"; 2026-11-15, after a 20 kHz backlight went black under 17.)*

On the R36S (src/device/r36s_levels.h) the twenty volume steps are the
Pixel 2's 1.8 dB a press, but under a lower top: its speaker plays on the
codec's headphone output through an amplifier of its own, louder for the
same value than the Pixel 2's. Step 20 is attenuation 24 (-9 dB), the step
15 of the Pixel 2's window where distortion began on my R36S, and step
1 is 34 dB under it. Its volume boost has four cells, not six, so the top
and every cell reach exactly the old window's first cell past 20 (+3 dB)
and no further. On the jack the steps are the Pixel 2's EarPods window with
its top at -6.75 dB, the stock firmware's own ceiling on that register,
which no R36S step passes. Its brightness is the Pixel 2's rungs. *(My
R36S V21, 2026-11-30: distortion began at step 15, so the volume tops out
there and the boost goes up to the old step 21; the brightness looked
good. moroboshi69 on his V21 put the safe top lower, at step 10.)*

**The boost past the top** (src/boost.h, src/levels.c). Some films and
games are quiet even at volume 20, and the top rung of brightness is already
the backlight's own maximum. At the top, the up key held **hold-boost** (1 s)
more, or pressed three more times with no more than **tap-gap** (1 s)
between two presses, opens cells past it. While it charges, the pill's end
pushes out by one big charging cell (36 x 30 units, in the first 30% of the
charge, on out) and the cell fills in the theme's **warning**: linearly with
a hold, a third with each press; let go early, or the presses stop for
longer than tap-gap, and it drains back at the speed and on the curve it
filled. Full, it settles to a cell's size in **boost-open** (240 ms, out)
while the pill grows both ways, staying centered, and the other cells come
out of its end; a thin mark in **text-dim** at 70% stands at the top between
the steps and the cells; the rim flashes in **warning** and fades back to
**edge** over **boost-flash** (360 ms, fade); and a 40 ms rumble at the
player's Rumble level is felt, with no sound - a volume press never makes a
UI sound, the media's own is the feedback. Over a port the rumble is
portkeys's, on the joypad's motor at MENU > Sound > Rumble's level, as the
launcher's own (tools/pkkeys.h's pk_buzz_pct; `check-pkkeys`). The opening fills the first cell
and a key still held stops there: each further cell is a press. Each cell is
a little taller than the one before, 16 to 28 units, so the boost reads by
its shape too, with any accent (a Red, Orange or Pink accent's ink is near
**warning**) and to a color-blind player. A cell fills from its left in
**quick** and empties in **exit**; a press on a full boost pushes the end 6
units out and back (**press**, then **exit**). The boost's parts of the mark
are in **warning** too, so the mark keeps its color: a fourth wave, and
eight short rays between the sun's, growing with the cells filled.

Going down empties the cells one by one; at the top they wait, empty; the
next press goes under the top and folds them back into the end in **exit**.
An empty boost closes with the bar; a filled one stays, kept on the card
beside the level (`volume_boost`, `brightness_boost`), so it is there at the
next start. A plug going in or out closes the volume boost: the new output
starts at the top without it.

- **Volume:** six cells of 3 dB, up to +18 dB (2 dB and +12 dB until 2026-11-20, when each step got a little more boost; four cells, +12 dB, on the R36S, its profile's `boost_vol_cells`), a bit more than a step under
  the top (1.8 dB on the Pixel 2's and the R36S's speaker, 2.3 on the Brick). The gain is software,
  in src/eqdsp.h after the equalizer's bands, moving over 20 ms, with a
  limiter that keeps every peak under -1 dB of full scale (down at once, back
  over 100 ms, both channels together): a quiet film gets louder, a loud one
  only flatter, and the speaker never gets more than a loud game gives it at
  20 (on the R36S, under the old window's step 15, where its distortion
  began; `check-r36s-levels`). That is cells 1 to 3, to the sample. Cells 4 to 6 compress harder: a
  compressor (stereo-linked, a soft knee, a 5 ms attack and a 300 ms
  release) and a soft clip into the same ceiling come between the gain and
  the limiter, each harder a cell (src/eqdsp.h's EQ_COMP_TAB), so a loud game
  or cart, whose peaks were at the ceiling already, gets louder too by
  giving up some cleanness. On PICO-8-like chip voices a three-voice tune is
  about 6, 7.3 and 8.8 dB louder at cells 4, 5 and 6 (4.6 at cell 3), every
  voice at full about 3.5, 4.5 and 5.7 (1.6), a loud film about 8.5, 11 and
  14.5 (6.4); a sine at -12 dB of full scale comes out with about 3%, 11%
  and 32% THD+N, nothing at cells 1 to 3; a held note moves the compressor
  under 0.2 dB (`check-eqdsp`). *(2026-11-20, on 1.1.0-rc.8, of a loud
  PICO-8 cart the limiter left only flatter: compress harder, but only in
  the top cells; my pick: cells 1 to 3 sound as clean as before, and cells
  4 to 6 trade some cleanness for loudness.)*
  It opens in MP4 (MP4, told with a GAIN line), in a game (Diatom) and
  over a port (the zyperos-eq plugin, now in every port's chain, the gain in
  the shared file that portkeys writes during the port). Over your PICO-8
  with MP4's music behind it (PICO-8 quiet, 11.55), MP4's follower passes
  that file's gain on to MP4 ten times a second, so the song follows each
  cell as it does over a Diatom game (`check-pico8-mp4`). *(2026-11-20, on
  1.1.0-rc.8: the boost did not work over PICO-8, and no buzz came on
  entering it.)* MP4's lock screen
  fills and empties an open one but never opens one: a held key in a pocket
  must not. While MP4 is heard behind the home, a shelf or a menu (playing,
  the menu music quiet for it, as for L2 and R2 in 11.14), the boost there is
  MP4's as on its own screens: the bar shows the cells, the hold or three
  presses open them, a press down empties one before the level moves, and
  each cell reaches the sound that plays. Over a paused game (the in-game
  menu and what it opens, Reset Game's question, a port's menu) it is the
  game's the same way, heard or not, and Continue hands the cells back with
  the level (SETLEVEL): the menu's first VOL- empties one cell, as in the
  game, and never throws the game's boost away. While a game runs with MP4's
  music behind it (the game quiet for it), each cell the game opens, fills
  or empties reaches MP4 at once, as Diatom's LEVEL line says it, not when
  the game pauses or ends; a line from Diatom's first frames before it has
  taken the launcher's cells is not passed on, so the music never ducks as
  a game starts (src/levels.c, src/resident.c; `check-levels`,
  `check-resident`). *(2026-11-20, on 1.1.0-rc.3: something playing with the
  software boost keeps that boost in reach from the home. The paused game and the running one are this
  document's call, from it.)* With neither, the menus show the bar as it
  was, the menu music is never boosted, and a press under the top there
  folds a kept boost.
- **Brightness:** three cells, each a lift of the mid-tones on the display's
  gamma table after the player's Screen Colors, like Gamma +3: x^0.88,
  x^0.76, x^0.64 (mid grey 128 to 139, 151 and 164), black and white kept.
  No more light, no frame and no battery: a bright scene looks flatter. It
  opens anywhere. On the Pixel 2 each step blinks one frame as any table
  load; the Brick loads it at vblank. Screenshots never show it.

My picks in the volume boost lab, 2026-11-19: the hold of 1 s and three
presses each within 1 s, the big charging cell, marks that grow with the
level, rising warning cells, the pill growing both ways, six cells, the end
pushing out, a held key stopping at the first cell, a short rumble, the
boost kept like the level, games, MP4 and ports, headphones the same (a plug
closes it), a mid-tone lift for brightness. A host shot: `--osd volume 20
+4`.

**Muted.** With the Brick's side switch down every output is silent, so the
volume's bar does not move steps that play nothing: a press shows the pill
with the speaker crossed in **text-soft**, no waves, no steps and no boost,
and the word "Muted" after it in **menu** **text** (`levels.muted`, cut to
the steps' room if a language runs longer). The pill is only as wide as
what it holds, centered, as tall and as high as the bar: the mark's 84 (the
room the steps start after), the word, and the bar's own 30 at the end
(src/osdbar.c's osdbar_pill_w). Over a Diatom game, which has no font for
the word, the same rule leaves the crossed speaker in an 84-wide pill that
hugs it, from the launcher's SETMUTE. *(2026-11-26, on the first shots:
the muted pill was too wide.)* The switch flipped while the bar is up
replaces it whole on the next frame, the word measured before the pill is
painted: its width is what it holds, not a level, so it does not slide as
the level's mark does. The level still moves under it, as it did.
Brightness has no mute. It is the FN switch's job Mute (11.82), the Brick's
on a new card: on another job the switch mutes nothing and the bar never
says Muted. Host shots: `ZYPEROS_FN_SWITCH=on` with `--device brick` and
`--osd volume N`; `--status muted` for the corner's mark (11.12). *(#482,
2026-11-26.)*

**A hold fills the pill in the player's accent** *(2026-12-12, my pick after
trying the holds on my Pixel 2)*: every hold below fills its segments in
**accent-ink** over **track**, the accent as a mark, the one the player
chose in Your look (3.5), lime until then, as the volume's segments are;
never the brightness's **light**. The mark on the left is in **accent-ink**
too, in every hold: SELECT's MENU, the unlock's padlock (shut while it fills,
open as it opens) and POWER's, as it always was; the check of MENU's hold is
the same accent *(2026-12-12, my pick: the icon in the accent as the fill)*.

**Every hold pill taps when full** *(2026-12-12, my pick: as the volume and
the brightness do at the boost, so POWER held taps too)*: the moment any
hold below is full the motor taps once, **arm-tap** (40 ms) at MENU > Sound >
Rumble's level, none with no motor or with Rumble off, none for a hold let go
early, and none for a level at its top. One rule (src/osdbar.h's
osdbar_hold_tap) asked wherever the bar is shown: the launcher's
plat_osd_show, portkeys' bar_show, and Diatom for the holds it judges
(SELECT's, Home's), so a new hold taps with no code of its own. POWER's tap
comes from the one that judges the hold, before the power-off starts: the
launcher on its screens and over a game (Diatom draws that pill and taps
none, so it is felt once), portkeys over a port before it asks launch.sh to
end it; the save and the goodbye take far longer than the tap, so it is
felt whole and nothing waits for it. `check-osdbar`, `check-menubutton`,
`check-portkeys-flow`.

**POWER held** (MENU > Power Button on **Hold**, 11.47) is the same pill with
the power mark - a ring open at the top and the line down into it, as every
power button has it - and 20 segments in **accent-ink** over **track**, one
lit for each twentieth of **hold-power** while POWER is held. Full, the
motor taps (**arm-tap**, above), the handheld turns off as a press does, and
the pill holds and fades as after a level step; let go early, it goes in
**fade.out** at once and nothing else happens. On the shelf and every screen, over a Diatom game (the launcher
tells Diatom, SETPOWERHOLD, and Diatom fills it on its own clock) and over a
port (portkeys reads POWER there). A host shot: `--osd power LEVEL`.

**SELECT held as MENU** (MENU Button on **Hold SELECT**, 11.61) is the same
pill too *(2026-12-12, my pick: holding SELECT gave no sign until it was let
go)*: from the moment SELECT goes down alone, 20 segments in **accent-ink**
over **track**, one lit for each twentieth of the hold's second
(src/menubutton.h's MB_HOLD_MS), and on the left, in place of the speaker,
MENU's three lines in **accent-ink**, the same on every handheld: 26 units
across and 9 apart, in the marks' line with round ends, each drawn in from
its left over a third of the hold, so the pill says what the hold opens
and not a key a handheld may not print *(2026-12-13, my pick: the R36S
showed FN there, which read as a key to press)*. Full, SELECT is MENU
as it always was: held, its chords are MENU's, and it opens MENU as it is
let go unless one took it; the pill stays full as long as SELECT is held.
As it becomes MENU the motor taps once, **arm-tap** (40 ms, the boost's
buzz) at MENU > Sound > Rumble's level, nothing on a handheld with no motor,
and a check in **accent-ink** comes at the pill's right end, the boost's gap
past the last segment in a box an **inset** across, the pill growing both
ways to hold it, in **quick** (out), the pill's own way in; it goes as the
pill goes *(2026-12-12, my pick: say when MENU is armed)*.
Let go early, a button pressed under SELECT first (its chord: a hotkey,
SELECT and START to unlock), a chord of MENU's under the full hold (the
screenshot, the lock, the backlight), or SELECT let go as MENU: it goes in
**fade.out** at once, as POWER's does let go early; MENU opening is what
follows. A game's SELECT (a button already held as it comes) shows none.
The same pill on every screen of the launcher, over a Diatom game (Diatom
judges the hold at the core's polls and fills it on its own clock, MENU's
key from RUN `menumark=`) and over a port (portkeys, MENU's key from the
second line of the file the launcher leaves beside its socket); Home's
chord (tools/zyhome.c) judges the same hold but draws nothing, as it never
has a screen, so whichever of the three owns it draws the pill. Not under
the lock, where MENU opens nothing and the unlock has its own (below). A
SELECT tap shows the pill for as long as it is down, as a POWER press does.
Host shot: `--osd menu LEVEL`.

**MENU+START held, the way Home** (tools/zyhome.c, 11.61's Home) is the same
pill *(2026-12-12, my pick: the hold showed nothing, and a tester took it for
broken)*: from the moment MENU and START are both held, in either order, MENU
the MENU Button (its own key, a stick's press, SELECT past its hold), 20
segments in **accent-ink** over **track**, one lit for each twentieth of
Home's second (src/homehold.h's HOME_HOLD_MS, which zyhome and the three that
draw the pill all read), and on the left a door in the marks' line in
**accent-ink**: a frame 24 units across and 36 tall, its leaf hinged on the
left with a round knob, swinging open in perspective as the hold fills (its
free edge comes in and grows, to 63 degrees); full, it is open and the
doorway goes solid in **quick** (out), the leaf in the pill's **surface**
against it, with the motor's **arm-tap**, as zyhome ends what runs and the
home comes back *(2026-12-13, with the name Force Quit, my pick of the door
options: a house said Home, where the hold makes whatever runs quit)*. Let go early, it goes in **fade.out** at once
and nothing happens: both held end MENU's hold as a chord of its does, so
MENU's own pill gives way as START goes down and MENU opens nothing after.
zyhome has no screen, so the one that owns it draws the pill and judges the
hold on its own clock: the launcher on its screens, Diatom over a game,
portkeys over a port. Not under the lock, where SELECT and START are the
unlock's and its pill stays; and none for the Brick Pro's HOME key, which
goes as it is pressed. Host shot: `--osd home LEVEL`.

**Hold to Unlock** (11.61's one lock, SELECT and START held) is the same
pill *(2026-12-12, my pick: the lock's pop-up had a bar of its own)*: the
lock screen's padlock on the left (a body 0.72 of the mark across under a
shackle 0.46 across) in the marks' line, shut, both legs in the body, in
**accent-ink**, and 20 segments in **accent-ink** lit over Hold to Unlock's time,
while the pair is held. Let go early, it goes in **fade.out** at once. Done,
the lock opens: the padlock opens in **quick** (out), its shackle lifting 4
and its right leg coming up out of the body, still in **accent-ink**, with
the motor's **arm-tap** as MENU's hold has it *(2026-12-12, my pick: shut
while it fills, open as it opens)*; the pill is full and holds and fades over the screen that comes
back, as after a level step. The pop-up
under it has no bar now. Host shots: `--menu-lock K` and `--locked` put it
over the lock, K of the hold (`--osd unlock LEVEL` alone; at 20 it is done,
open, as `--osd menu 20` has its check).

### 11.7 Notice (over a game)
A slab of **surface** at 85%, **radius.panel**, at the bottom center; heading
in **meta** **text-dim**, body in **label** **text**.

An achievement's notice carries its badge when the card has it: the badge as
tall as the two lines, corners **radius.row**, at the left, and the lines
left-aligned beside it. A progress notice is the achievement's name in
**meta** **text-dim**, a strip **bar** high in **accent-ink** on **track**,
and the count ("74 / 100") in **meta** **text** under it. Notices take turns:
each has its time and a 300 ms gap before the next; unlocks go ahead of
progress. A count a set keeps at levels (Rayman 2's lums at 10, 30, 60...:
achievements measuring the same value with only the target different, or
named alike but for a trailing "I", "II" or "2") has one progress notice, the
nearest level not earned, where it had one for every level *(2026-11-26, from
metior: "Supressing redundant RetroAchievements")*; unlocks are as they were.
The achievements list (a game's Achievements row) has the badge at the start
of every row, greyed and faded until earned, and the count where the points
are while it moves. *(My picks in the achievements lab,
2026-11-05: badge at the left, strip, on
every row.)*

**The plain badge.** Where the card has no badge for an achievement, none yet
or never (a handheld with no network has none until a computer puts them
there, `tools/ra-sets.py`), the place is not left empty: a trophy on a tile,
the badge's size and corners, in the theme's own colors (src/noticeart.h).
Earned, the trophy is **accent-ink** on **raised**; locked, as every row of
the list not yet won and a progress notice, **text-dim** on **track**, faded
as a badge is. So a list and a notice are the one shape whether the art is on
the card or not, and nothing moves when a fetch lands it. Badges are fetched
on the shelf, never in a game, on a thread of their own in one curl for what
is missing (src/rabadge.h); no frame waits on the network.

**The achievement's card.** A on a row of the list (or of the Achievements
tab, 11.46) opens the achievement's card: its title as the heading, then its
badge under the heading's rule, the list's own picture of it (greyed and faded
until earned, the plain badge while the card has no art), 96 on the grid
(RetroAchievements' 64-pixel art at about its own size on the Pixel 2),
centered over the description as the description is centered, with the
rule's gap under it (the panel's header picture). The description is wrapped
whole, never cut; where it is taller than the panel leaves it, it scrolls
itself, as a card with no cursor does, and only it: the rule, **Points** and
**Status** under it stay. *(From my test of 1.1.0, 2026-11-19: the
card shows the achievement's picture, and a long description scrolls.)* Host shots: `--cheevo-card 0` to `3`, with
`--cheevos-badge SET NAME` for art and `--phase MS` for the scroll.

**Zyper on an unlock.** The notice an unlock makes, and the one for mastering
a set, has Zyper at its right end, as tall as the badge, cocked and panting as
he rests in the menus (10), in his own colors; on Beard with the
**focus-small** shadow under him, since his beard is the slab's own white
there, on Salt & Pepper with none. A count moving, the set's arrival and
fast forward's word do not have him: he is for the achievement won. He is
filled into the notice's pixels from the cells the menus draw him from
(src/zyperhead.c, src/noticeart.c), so he is the same dog; the slab may run
a little wider with him (7/8 of the screen, not 5/6) so a long name keeps its
room.

### 11.8 One-line message
A menu panel over **scrim.menu**. One row holds for **hold.short**;
two rows hold for **hold.long**. The hold starts after the panel opens.
The panel fades in and out with the menu motion. B dismisses it early.
Progress before a synchronous operation is one presented frame, without a hold.
A result wider than the panel goes onto balanced lines at the menus' shared
width, up to five, and is never cut: three cut Rename's refusal of a name in
English, at the very characters it names (1.0.6).

### 11.9 Button glyphs
For the tutorial and anywhere a button is drawn rather than named
(`ui_button`, `ui_dpad`, `ui_rocker`, `ui_power` in src/ui.c). Face buttons
are circles, 96 units, **raised**, a 4-unit **edge** ring, the letter in
**title**. A key printed with a word (POWER; the Brick's MENU) is a pill 64
high, the word Regular at half the title, 30 units at each end. The Pixel
2's SELECT and START are faces: round keys nearly as big as A B X Y with
SE and ST engraved on them (tools/build-pixel2-model.py), their two letters
at 5/8 of a face's letter, as the model engraves them (1.75 mm to 2.8); they
were pills with the words until 1.0.6 (2026-11-16: the Pixel 2's SELECT
key is a circle). MENU is a face, as the key is on the Pixel 2: a
round key with three dimples down the device's height
(tools/build-pixel2-model.py), so its glyph is the face circle with three
**text** dots in a vertical line, each 0.15 of the face letter's cap height
across in radius and half of it apart, in place of a letter *(
2026-11-05: the circle with the three dots, not the word)*.
Wherever running text says MENU (a hint, a Controls row, a message, "MENU >
Controls"), `ui_text` draws the same key inline: a ring 1.3 capitals across
in the text's own color, the three dots inside, centered on the capitals,
and `ui_text_width` measures it so fitting and breaking agree. "Menu" in
lower case stays a word. The D-pad is a cross 120 across: arms of the ring
40 wide with a corner of 10, the face inset 4 with a corner of 7, an **edge**
dot in the middle and an arrow per arm in **text**. VOL+ and VOL- are one
rocker pill 64 high with a half each, VOL- on the left, 24 units at each end
of each half's word, and a 2-unit **edge** line between them. POWER is a
96-unit circle with the power mark in **text**: a ring of 20 open at the top,
a stroke of 6 with round ends, and a stroke down into it.

**By device** (1.0.6, `src/ds/button.h`). A screen names a button by its
id's name (A, SELECT, L1, F1, the d-pad's "< >" and "^ v"), never by what one
handheld prints, and the glyph is the one this handheld prints, from its
profile's table (`dev_button`, src/device/profile.h). A round key with one
or two letters is a face with them (A; the Pixel 2's SE and ST). A round key with a mark is a face with the mark: the Pixel
2's MENU, its three dots; the Brick's SELECT, a square, and START, a play
triangle, as its model draws them (the square 0.72 of a capital across, as a
solid square carries more ink than a letter's strokes; the triangle about a
capital tall and a little right of its box's middle, so it looks centred),
in the letter's color. A round key with a word (the Brick's
MENU, whose TrimUI mark is no glyph, and its POWER) and every other cap (a
pill, a shoulder, the rocker) is a pill with its word. A stick's cap (L3,
R3) is a face with its top's ring inside, 0.7 across, under its word.
Running text that names a key whose cap carries a mark and no word draws
the key inline, as MENU's three dots always were: on the Brick, "Press
SELECT" shows its square key and "START" its play key (TrimUI's manual calls
them SELECT and START; the caps show only the marks), so the words and the
glyph tell the same story. A key printed with letters (the Pixel 2's SE and
ST, the Brick's MENU word) stays a word in running text. The host's desktop
has the Brick's keys drawn as the Pixel 2's; a name no table has is a pill
with that name. A chord is named by what it does (`dev_role_keys`:
brightness, home, battery), so a page says each handheld's own: MENU+VOL on
the Pixel 2, F1/F2 on the Brick.

**A chord as glyphs** (1.0.6). A hint that names two buttons or more ("L1/R1"
in Now Playing's and the keyboard's, "SELECT+START") draws each button's own
glyph with the sign between them, "/" for either and "+" for together, in
**meta** **text-dim**, 4 units either side at the hints' sizes and 8 at the
tutorial's 64, so the chord reads as one hint. It was one pill with the
whole name in it. A sign with nothing on one side is part of a name (VOL+).
**The Controls pages in glyphs** *(2026-11-18: my review of the Controls
ideas: the Controls page drawn with the component that draws the buttons)*. The
button column of MENU > Controls and of a game's Controls pages (11.28) is
drawn as this handheld's glyphs, not words: the Pixel 2's SE and ST faces
and MENU's dots, the Brick's square and play keys and its MENU word, "+" for
held together, "," for one press after the other and "/" for either, at 44
(the keyboard's line), where the label goes, the value at the right as
ever. The d-pad's words are the d-pad's glyph ("Left/Right" its left and
right arms lit, "Up/Down" its up and down, "D-pad" the whole cross with all
four, "SELECT+D-pad" SELECT with it) and the volume keys' the rocker. The
rows stay words in src/controls.c, which `make check-controls` reads; the
screens turn each row whose label is buttons into a key label as they draw
it (`ctl_glyph_rows`, `MENU_KEYS_MARK` in src/menu.h), and words that are no
button (a port README's own) stay words. A glyph row is a row's height, so
six rows a page stays, and `--controls-fit` measures every page with the
glyphs. The comma sits close to the press before it, twice the chord's air
after it.

**In a menu row**, a glyph says a button does the row's job from anywhere on
the page: the row's value is `MENU_KEY_X` (src/menu.h), and the glyph is
drawn at 40, the keyboard's action keys' size, where the value's right edge
is, plain off the fill and UI_BUTTON_ON_ACCENT on it. The in-game menu's Quit
(11.28) and the Quit of MP4's MENU (11.14) are the two. "MENU, X" names the
press on a Controls page: MENU's glyph, a comma and X's, for one press after
the other, as a plus is for held together.
Home's row, where the way home is MENU+START held a second
(tools/zyhome.c), reads "Hold: force quit", since a quick press does nothing,
as POWER's reads "Hold: save and turn off" in Hold mode *(asked for on the
Discord, 2026-12-12)*; the Brick Pro's HOME key acts at its press and reads
"Force Quit". Its name in MENU > System > Hotkeys is Force Quit too
*(2026-12-13: it was Home Screen)*.

A pressed glyph is 92% size, its ring **accent**, with a soft **accent** halo
(16 units of blur at three quarters), in **press**. A pressed arm of the
D-pad or half of the rocker fills with **accent** and its arrow or word turns
**on-accent**, so the direction shows. A glyph may also be drawn larger about
its middle (the tutorial's pulse after a wrong press) and faded (with the
line it belongs to). At rest it is drawn by the same rule as before, pixel for
pixel.

**One input model** *(2026-11-28: button detection
modular for every device and scalable, its code tight and bulletproof)*. Three handhelds had drifted the same way: the Brick's MENU
skipped the chord rule (#496), the Pixel 2's capture screen lost MENU's glyph
(#464), and the R36S's L2, a plain key there, skipped it too, so FN+L2 lit
both glyphs in the lock lesson while Zyper said "That's L2. Hold FN too.",
and Hotkeys never caught FN+L2 or FN+R2; its right stick was never read at
all. Each device file had its own key map and its own share of the rules.
Now:

- **The logical buttons** are one table, src/inmodel.h: every button's name
  as screens write it (ds/button.h's "A", "SELECT", "F1"), desk mode's word
  for it, its kind and the handheld's key it lights. The right stick's four
  pushes are buttons of their own (IN_RS_*), as the left stick's are the
  d-pad's.
- **What a device reports** is one table a device, src/device/<id>_input.h
  (devinput.h): each key code and the button it is, and each stick by its
  two axes, the button its first direction is (the d-pad's LEFT, or the
  right stick's own) and its dead middle. Its profile carries it
  (`.input`), and Diatom's port of it reads the same table
  (diatom/port/padmap.h), so a key is the same button over a game as on the
  shelf.
- **One engine**, src/inengine.h, turns what any device reports into
  presses, from those tables and the profile's chords: what the hand holds
  (in_state's `held`), MENU held and pressed as it is let go, a button under
  it MENU's chord when the launcher takes it, the volume keys under it
  brightness where the profile says so, the Pixel 2's L2 and R2 as taps let
  go (both together the battery's lights), and each stick's four at
  stickpad's lines past its dead middle. Device files read their nodes and
  give the engine every event; a keyboard, desk mode and the Simulator give
  it buttons. No device file decides anything about a button.
- **No consumer reads a code.** The tutorial's answers read in_state's
  presses and its glyphs what the hand holds, the same engine's; the hotkeys'
  capture screens, MENU's chords, the Controls pages and desk mode read the
  logical buttons. Every switch over the buttons names each one and has no
  default, and the tables' sizes are static asserts, so a button left out
  does not build.
- **A new handheld adds itself** with one table, src/device/<id>_input.h,
  and its profile's line `.input = <ID>_INPUT`; `make check-inmodel` then
  walks every one of its codes, both sticks, MENU's chords and both capture
  screens through the engine, and every tutorial lesson with every code,
  stick direction and chord: exactly the right ones pass, every wrong one is
  answered with the button's own name (FN on the R36S, "Left on the right
  stick" as the left stick's is "Left"),
  and the glyph lit for a press is the button the answer saw.

The R36S's right stick (ABS_RX, ABS_RY) is read now: a wrong press in every
lesson, Move Around's too, as no screen moves with it (L1 and R1 page, and a
thumb resting on it under A B X Y would move the cursor). Both its sticks
take the stock dArkOSen tree's dead middle, 384 of 1800, where ours gives the
driver 64.

### 11.10 Tutorial
It runs once, the first time the launcher starts on a handheld whose device
database has `tour.done` at 0 (seeded so), before the shelf is first drawn,
and again from **MENU > Show Tutorial** (between Controls and About), which
closes the menu so it ends on the shelf. A handheld that ran a ZyperOS from
before the tutorial shows it once after the upgrade too *(My call,
2026-11-04)*; `tour_wanted` is the one rule. Finishing or skipping it sets
`tour.done`, and so does the power step's press, so the second POWER in that
reward, which turns the handheld off, leaves it seen; a handheld turned off
earlier runs it again at the next start. It does not run when the launcher
starts straight back into a game, and runs at the next start that comes to
the shelf. src/tour.c is its steps, its key table and Zyper's moves,
src/tourdraw.c its screens; `make check-tour` holds the steps and
`check-tour-shots` the drawn screens and the first start, and `--tour STEP
[MS [DONE]]` draws any frame of it for a shot. *(My picks in the
tutorial lab, 2026-11-04: the welcome and finish said by Zyper, Zyper only
for the reward, and a wrong press tilted, nudged and answered.)*

| Step | Glyph | The demonstration | Done when |
|---|---|---|---|
| Language (11.30) | A on the focused row | Zyper says hello in the language under the cursor, which starts on the language that was on and moves only with UP and DOWN | A on a language; START keeps the one under the cursor |
| Welcome | A | Zyper pops in and says "Hi! I'm Zyper." in his bubble | A |
| Move Around | D-pad, and L1/R1 lit on the handheld (and the left stick, where there is one) | the little shelf steps one card right and back; "L1/R1 jump 3 systems." under the line | two moves, LEFT or RIGHT, the d-pad's or the left stick's; the little shelf follows them as far as it has cards. L1/R1 jump it 3 cards as on the home, as far as it has cards (edge at its end), and are neither a wrong press nor a move. The player's first move or jump ends the step-right-and-back, which stops where it is, and the shelf goes on from there (tour_move_shelf_pos). UP, DOWN, the right stick and every other button are wrong presses: "That's Up. Try LEFT or RIGHT.", "That's Left on the right stick. Try LEFT or RIGHT." (pt-BR "Moveu o analógico direito à esquerda.", as a stick is moved) |
| Open a Game | A | the focused card grows into a playing game | A |
| Go Back | B | the game shrinks back to its card | B |
| See the Details | X | the card turns into the details, the info screen in small: the game's name over a rule, Synopsis in focus, Year, and Favorite Off with Y's glyph | X |
| Keep a Favorite | Y | in those details Favorite turns from Off to On, the row's own Y pressing with the glyph; the line says Y does it in the details | Y |
| Settings | MENU | a menu panel opens over the shelf; "MENU+L1 takes a screenshot." under the line | MENU, which opens nothing here; or the screenshot's chord, MENU+L1, whose shot is taken as on any screen |
| Leave a Game | MENU, a comma and X (11.9's "one after the other"), MENU and X lit on the handheld | the stand-in game plays, MENU opens the in-game menu over it (its last row Quit, X's glyph at its right), X closes it as the game goes back into its card; "It picks up there next time." under the line | MENU, then X: MENU opens the menu on the stage (accept), puts the reward's check in small on the MENU glyph's top-left corner, and holds the menu for X, which lands the lesson and puts the same check on the X glyph's top-left corner, both glyphs checked through the reward; MENU or B closes it again (back), and so does 3 s with no X, the lesson starting over at MENU; X first is "That's X. Press MENU first." |
| Lock the Screen | MENU, a plus and L2 (the lock's button as Hotkeys has it), both lit on the handheld | the shelf goes dark at the chord and the lock's panel shows in small (the padlock and its lines), then the shelf comes back; "On every screen, in a game too." under the line | the chord, which the tutorial takes in place of the lock: the stage goes dark with the lock's panel and stays so for the next lesson; the handheld is never locked. MENU alone is "Hold MENU, then press L2.", L2 alone "That's L2. Hold MENU too." |
| Unlock the Screen | SELECT, a plus and START, both lit on the handheld | on the stage the lock left, SELECT and START held fill a stand-in of the unlock's pill at the stage's top (11.6, at 0.8, as Volume's stand-in bar), its padlock opening as it is full, and the shelf comes back; the line is "Hold SELECT and START 2 s to unlock." (Hold to Unlock's seconds, "0.5" or "0,5" as the language writes) | SELECT and START held together for Hold to Unlock's time, the pill filling as they are held and gone when one is let go; START skips nothing in this step, and "START: Skip" is not drawn |
| Music | SELECT, and L2/R2 lit on the handheld | MP4's Now Playing fades in; "L2/R2 play the previous or next song." under the line | SELECT, which opens nothing here |
| Volume | the VOL rocker | a stand-in bar slides onto the stage and steps up | VOL+ or VOL-, which change the real volume and show the real bar |
| Brightness | MENU+VOL: the MENU pill, a plus and the rocker (F1 and F2 on the Brick) | the stand-in bar's sun steps up | the chord, which changes the real brightness |
| Power | POWER | the shelf fades to the ground and the power-off's own frames play small, "Saved. See you soon." | POWER, which in this step only does not turn the handheld off; the line under it says so, and after the press it says to hold POWER for 10 s only if the screen stops answering |
| Calibrate the Sticks (11.74), only where the sticks can be calibrated | the stick measured as the handheld prints its click, L3 then R3, lit on the handheld | the calibration's own measure on the stage: "Let go of both sticks." while a ring fills, then "Spin the left stick all the way round." with the circle and the outline growing, then the right stick; "Saved. Every push now reaches the end." | the measure ends by itself, both sticks done and kept; every button press is a wrong one but Y from a stick's spin on, which skips that stick (the other is measured, or with both skipped the step ends with nothing kept); START skips it, leaving the sticks as they were |
| Get Online (below), only where the handheld has a way to a network and no network saved | none: the stage is the networks, or the adapter going into the port | the join: "Join Wi-Fi", the networks the radio hears on the stage; the adapter step (a handheld whose Wi-Fi is a USB adapter, none in): "Add Wi-Fi", the adapter going into the port, a loop | a network joined (its reward), or B, Later (the next step, no reward); START skips; no press is a wrong one |
| Theme | none: the choices side by side | the home screen in Light and in Dark | A, on the one focused |
| Home Screen | none | the home screen in Spotlight, in Gallery and in Grid | A |
| Sounds | none | four tiles, Wood, Glass, Bubble and Off, heard as they are focused | A |
| Menu Music | none, and no step on a card without tracks | On and Off, the music playing while On is focused | A |
| Finish | A | Zyper hops among falling confetti, "You're all set!" in his bubble, "Every button is in MENU > Controls." | A |

*(2026-11-26, the Pixel 2 test of 1.1.1-test.2: MENU's two other jobs got a
lesson each, after Settings and before Music, so MENU is taught where it is
used: leaving a game with MENU then X, and the lock, MENU+L2 on every screen,
opened with SELECT and START held. Settings' note keeps the screenshot. The
Smart Pro and the R36S have the same keys and the same lessons, the R36S's
MENU said FN.)*

*(2026-11-26, the Pixel 2 test of 1.1.1-test.3: the lock lesson took the
launcher's own lock, which really locked the tutorial and taught no unlock of
its own. Now the tutorial takes the lock's chord itself while it runs
(`mk_tour`), locks a stand-in on the stage, and Unlock the Screen is a lesson
of its own. Leave a Game's MENU shows a check once it counts, and the menu
closes after 3 s with no X. And a lesson takes its own button and no other:
Music, whose line asks for SELECT, had taken L2 and R2 too (from the Smart
Pro kit's notes), and a shoulder there read as a right answer;
`check-tour` presses every key in every lesson.)*

*(2026-11-28, the Brick test of 1.1.1-rc.3: MENU+L1 in Settings took the
screenshot and the tutorial stayed on Settings. A chord leaves no MENU press
of its own, on every handheld, so the step that asks for MENU never heard it.
Now the screenshot, taken while the tutorial runs, is counted for it
(`mk_tour_shots`) and is Settings' press as MENU alone is; in any other step
it is nothing, never a wrong press. `check-tour-chords` presses both chords
through the tutorial on every handheld in desk mode.)*

*(2026-11-28, the R36S test of 1.1.1-test.3: Move Around took UP, DOWN, L1
and R1 as moves, where its little shelf goes left and right; LEFT and RIGHT
alone count now, the d-pad's or the left stick's, and its line says so.
Leave a Game's X got no check of its own as it landed, FN's alone showing
one; both glyphs carry theirs now. `check-inmodel` walks both on every
handheld. L1/R1 keep Move Around's note and their light: they jump its
little shelf with no wrong press and count as no move (my call). A step's
note yields to Zyper's answer where the answer's bubble would cover it, in
every language.)*

*(2026-11-13: Keep a Favorite comes after See the Details, and its line says
"In the details, press Y to add a favorite." Since 2026-11-08 Y on the
shelf starts a game without its resume point and Favorite is a row of the
details page X opens, and the step still taught Y on the shelf as a
favorite.)*

*(2026-11-13, after I tried 1.0.5: the step still drew a heart popping onto
the little shelf's card, where a favorite has had no heart since 2026-11-09,
and the details X opened were a panel the info screen stopped being long
ago, a cover beside the name, system, year and play time. Both are the info
screen now, in its own words, and Y does there what it does on the
handheld.)*

The demonstrations are drawn from shapes and tokens on the stage - a little
shelf of five system-colored cards (Game Boy, NES, SNES, Game Boy Color, Neo
Geo Pocket Color, by systems.cfg's accents), a stand-in game in shades of the
SNES's color, a menu and MP4 whose words are bars, the details in the info
screen's own words - never the player's
library, so the tutorial is the same on a card with no games. Each plays as a
loop half a second after its step comes on, pressing its own glyph; a press
of the player's own goes on from wherever the loop was.

- **Zyper's moves** are the menu's rig (src/zyperrig.c, 8.3, section 10), one
  copy: his breath, his blinks on the rig's own times, his hop and pant for
  something good, and for a wrong press the rig's failure - the tongue in and
  the head cocked to 18 degrees, held **hold-zyper-fail**, then settled. The
  tutorial adds only what the menu has not: popping in by scale on his
  overshoot in **zyper-pop**, and his ears swinging out and back in
  **zyper-ears**.
- **The welcome and the finish**: Zyper 300 high at (268, 372), popping in a
  **quick** after the screen - at the finish an **exit** after it, once the
  last reward's corner Zyper has gone down, so one hands over to the other -
  his tongue out in **zyper-tongue** once he is in, his ears swinging; his
  words in a bubble at x 452, 120
  high, **text** at **radius.panel** with a tail toward him, in **title**
  **ground**; two **meta** **text-soft** lines on y 392 and 440; A at (500, 536)
  and "Let's go" or "Start playing" in **menu** **text-soft**. The finish has
  the progress strip full, Zyper hopping and panting every **tour-reward**, and about
  40 bits of confetti falling and turning, in **accent** and **accent-ink**
  only: lime is success (3.3). Its A is heard from 600 ms, so the A that ends
  the last reward does not skip it.
- **Progress**: a 40 x 6 segment for each lesson, the sticks step, Get Online and each choice (17, or 16 without menu music, one more for each of the two steps where they come), at the top center, y 32: done
  **accent-ink**, current **text**, to come **track**. In the volume and
  brightness steps the real bar covers it while it shows.
- **Stage**: 680 x 340 at (172, 84), **ground** mixed a third toward
  **surface**, **radius.panel**, a 3-unit **edge** drawn over what plays in it.
- The button glyph sits on the stage's bottom edge, centered at (512, 424).
- Title in **title** **text** on y 516, line in **meta** **text-soft** on y 578,
  an optional second line in **meta** **text-dim** on y 624. A step's stage,
  glyph and lines fade in over **move**.
- **The handheld** (a device whose profile has a drawing of its own, the
  GKD Pixel 2 and the TrimUI Brick; src/device/profile.h,
  `dev_tutorial_model`; the host's desktop borrows the Pixel 2's and shows
  it only with the Pixel 2's chords): each lesson shows
  the handheld the tutorial is running on, in a column at the left, with the lesson's
  key lit, so a player who has never seen MENU, the volume keys or POWER -
  all on its sides - finds them. *(My pick in the tutorial-buttons lab,
  2026-11-05: "Turns to the key", over a figure that faces front with the
  side keys as tabs on its edges.)*
  For it the lesson block - progress, stage, check, glyph, title and lines -
  moves right 104 units, so every x above is 104 more; Zyper's corner, his
  bubble and "START: Skip" stay. A title, line or note wider than that
  leaves keeps the **inset** from the right edge instead, ending where
  "START: Skip" ends (Music's line, wider than the stage, sits a little
  left of the stage's middle). On a device with no drawing (the host's
  own, beside F1 and F2) nothing moves and there is no handheld.
  src/tourdevice.c draws it in code, no image files,
  from the device's model (src/device/td_model.h: where each key is and on
  which face, the views it turns to and its kept textures' boxes; the Pixel
  2's in src/device/pixel2_model.c, the Brick's in src/device/
  brick_model.c). A lesson's view follows from the faces
  of the keys it lights: a key on a back ledge turns it round to its back,
  and with keys off the ledge too (the Brick's d-pad with L1 and R1, SELECT
  with L2 and R2) it shows their view first and then turns round to the
  back and back again, held **hold-spin** on each and turned in **spin** on
  the turn curve, both sets lit all the while (td_swing), as no one view
  shows both. A press of the player's own on a lit key the view hides
  turns it to that key's side in **turn**, holds it there while the key is
  held and **hold-spin** after, and lets it go back to the swing in
  **spin**, from wherever the swing is, so the press always shows (the R36S
  test of 1.1.1-r36s-test.5: L1/R1 pressed on the front view showed
  nothing); a key on the top edge tilts it back, keys on both
  sides face it front with their tabs out of the edges, one side's turn it
  to that side, and the rest face front. It draws into a texture of its
  model's size (the Pixel 2's 304 x 382, the Brick's 256 x 355)
  kept while it does not change (it changes only as it
  turns, a key lights or presses, and in the first lesson's fade-in): drawn
  every frame it cost the Pixel 2 a third of the lesson's frame rate, kept
  it costs nothing measurable. `check-tour-shots` holds each lesson's lit key on its side of the
  handheld, the shoulders lit in Move Around and Music and no others and
  MENU's three dots, each read where the drawing puts that key in that
  frame (`--tour-ids` draws each key's face in a color of its own, so no
  place is measured by hand off one camera), the
  figure inside its texture in every frame of every turn
  (`--handheld-box tour`), its words clear of the inset, and the block
  moved and otherwise the Brick's, in both themes.
  - **Shared with the Controls tab** (11.28, 11.45): the tutorial's handheld
    and the in-game menu's Controls tab draw the same device's model
    through `td_draw`, from a pose (the model, centre, scale, turn, tilt,
    each key's light and press) and the theme's colors, into the one kept
    texture, sized for its caller (the model's box for each). The tutorial's look is the Controls tab's: a change to the model
    changes both. Both tilt it back the same 25 degrees for the shoulders
    (the Controls tab's shoulder rows, the tutorial's Move Around and
    Music), the top face showing with the shoulders standing on it; every
    other pose is level, and a level pose draws as it did before the tilt,
    pixel for pixel.
  - **Drawn** in code from `tools/build-pixel2-model.py`'s millimetres, the
    landing page's model, in the theme's roles and nothing else: the body
    **surface** with a 3-unit **edge**, its turned side **raised** (Beard)
    or **surface** 60% toward **raised** (Salt & Pepper); the glass **ink**
    and the screen in it **ground** (Beard) or **ink** half toward
    **surface**; the keys **raised** ringed in **edge**, on Beard a step
    darker so the face reads on its light body (**raised** 45% and **edge**
    30% toward **text-dim**); SELECT and START in their pocket (**surface**
    55% toward **raised**, or 45% toward **ink**), the shoulders over the top
    edge. On the left side the volume rocker on its recess and the card slot,
    on the right MENU (round, three dots in a column: **on-accent** when
    lit, in both themes, and at rest **text-soft** on Beard and **text-dim**
    on Salt & Pepper, 4:1 or more on the key; drawn 0.5 mm and 1.45 mm
    apart where the model's are 0.3 and 1.05, so they are three dots and
    not a line on the panel - the dots show in the dark
    theme too), POWER (the diagonal
    capsule) and the four light lenses as **edge** marks (20% toward
    **text-dim** on Beard). Pressed, a key is 92% of its size. No words
    on it (principle 5): the glyph under the stage names the key. But the
    volume keys carry a + and a -, 2.4 mm long and 0.65 thick, in the
    colors MENU's dots have, so which one turns it up shows in both
    lessons that light them *(after my try of 1.0.5, 2026-11-13: the
    brightness step's keys had no + and -; the model's chevrons are not
    drawn)*. The
    handheld's own green is not drawn: lime is the lit key's alone (3.3).
  - **Turned to the key**: turned about its upright axis, its middle at
    (138, 262), and seen in perspective by the one camera below, so a
    turned handheld's near side is larger than its far side; the units a
    millimetre are at its middle. A side shows only once the eye is past
    its plane. The D-pad, A, B, Y, X and SELECT: 10 degrees to
    show its right side, 3.55 units a millimetre. MENU and POWER: 52 degrees
    to the right, VOL 52 degrees to the left, both at 3.95, a little nearer.
    Brightness needs MENU and VOL, on opposite sides, so it faces front at
    3.45 and those keys stand out of its edges as tabs, 2.8 mm when lit,
    the volume keys 4.6 so their + and - fit on them pressed too. Lock the
    Screen needs MENU and L2, a side and the top: it faces front the same
    way, MENU a lit tab and L2 standing up out of the top edge as a lit
    shoulder does facing front (tilted back to the shoulders, MENU on its
    side went out of sight). Leave a Game, MENU and X, turns to MENU's side
    as Settings does, X on the face beside it. Unlock the Screen, SELECT
    and START, faces front with both lit. Move
    Around (L1, R1) and Music (L2, R2) light shoulders on both sides, so
    they keep the front pose's 10 degrees and tilt it back 25, as seen from a
    little above, so the top shows with the lit shoulders standing up on it
    *(chosen 2026-11-14: the same Pixel 3D model on the
    tutorial page)*. A step turns it, and tilts it, from the last lesson's
    pose in **turn**, as the step comes on; the first lesson fades it in
    with the stage.
  - **One camera** for every 3D handheld *(my pick, 2026-12-10, B of
    three: the orthographic view of before, a mild perspective and a strong
    one; the orthographic view drew a turning handheld's far side as large
    as its near side, which reads as the far side growing as it turns
    away)*: the tutorial's and the Controls tab's (src/tourdevice.c,
    EYE_LONG), zyperos.com's and ZyperOS Installer's copy of it
    (site/pixel2.js), the site's posters, thumbnails and music pictures
    (tools/build-<id>-model.py) and the videos' handhelds
    (video/device/render-device.py) are seen by an eye 3.7 times the
    handheld's longest side from its middle: about 20 degrees across a frame
    a third larger than the handheld, a mild perspective. Each frames the
    handheld at its middle as it did before. Which faces show follows from
    where the eye is, not from the turn alone, and the kept textures' boxes
    hold what the nearer side reaches in every frame of every turn
    (`--handheld-box`).
  - **The lit key**: **accent**, ringed in **accent-ink** (Beard) or
    **accent**, a soft **accent** halo under it (0.35, 0.75 while pressed),
    and a 3-unit ring 9 units out in the same ink so a 5 mm key is found
    at a glance; VOL's ring goes round the whole rocker. It presses with the
    glyph - the loop's and the player's own, `tour_part_press` - to 92% in
    **press**, a tab back toward the edge. The new step's key lights in
    **quick** and the last one's goes out in **quick**.
  - **The shoulders** have no step of their own: each pair is a note on
    the lesson it belongs with and is lit beside that lesson's key, L1/R1
    with the D-pad in Move Around and L2/R2 with SELECT in Music *(the
    follow-up to #90, which gave them the jump and the songs)*. Facing
    front, the shoulders show only their tops over the top edge, so a lit
    one stands up out of it 2.8 mm, as MENU and VOL stand out of theirs as
    tabs for Brightness, its top corners rounded as a tab's; its halo is
    drawn before the body, so it glows from behind the edge, and its ring
    goes round what stands up. The player's own press shows on it (the
    shoulders have no glyph), back toward the edge in **press**.
  - **The TrimUI Brick** (src/device/brick_model.c): original art
    from its published outline, 73.2 x 109.9 mm, in the same roles and lit
    look. Two blocks: the thin part, 11.8 deep and the whole height (front
    corners 0.5 at the top, 4.1 at the bottom), and the thick part behind
    it from the back ledge (y 42.9 from the top) down, 19.9 deep, each
    drawn from whichever way it is turned, the farther first, its top a
    tone between its sides and its ends. The front: the glass and the
    screen in it, the d-pad with a plain middle, the F1 and F2 pills, A B X
    Y, MENU (plain: no maker's mark), SELECT (a small square) and START (a
    play triangle) in MENU's dots' colors, and two speaker grilles of dots;
    the left side the volume keys with their + and -; the right the FN
    slider (drawn, never lit: no key of the launcher's) and POWER; the top
    edge a light bar at the back, a mark as the Pixel 2's lenses are, and
    six screws in the back so it reads as one. Its shoulders, L1 L2 R2 R1
    with the USB-C housing between L2 and R2, are blocks on the ledge, which
    the thin part hides from any front view, so a lesson lighting them
    (Move Around, Music) turns it round 160 degrees, the right side's way,
    and tilts it back 20, where they stand up 1.6 mm off the ledge, L1 and
    L2 at the right; the d-pad Move Around also lights is not seen there,
    and A, B, X and Y show it in the lessons after. F1 and F2 lit together
    take one ring, as VOL's does. As tall as the Pixel 2: 2.6 units a
    millimetre facing front, 2.9 turned to a side, 2.45 at the back.
- **Get Online** *(my picks in the first start lab, 2026-12-16: one setup
  step, Get Online, after the buttons and before the choices; B is Later on
  it; the password on the handheld's keyboard; the adapter shown as a
  close-up of the port; what the start leaves out told as a tip at the
  moment it can first be used)*: after the power step (and the sticks step)
  and before the choices, the one step that is not about a button. A network
  unlocks the most at once: the clock and the time zone (Date & Time's
  Auto), covers, achievements, System Update, File Transfer over Wi-Fi,
  Player 2, the Link Cable, Sync and PortMaster. Which way it goes is the
  handheld's (src/tour_screen.c, net_way): **the join** on a handheld with
  Wi-Fi of its own (`DEV_WIFI_BUILTIN`) or with an adapter in; **the adapter
  step** on one whose Wi-Fi is a USB adapter (`DEV_WIFI_ADAPTER`: the Pixel 2,
  the R36S family) with none in; **no step** on one with no way to a network
  (`DEV_WIFI_NONE`, the G350) or with a network saved already (a
  `network={` in the card's wifi/wpa_supplicant.conf: nothing to ask). No
  handheld column (the step teaches no button, as the choices); the stage at
  (172, 84), the title, line and note on 11.10's lines, no glyph. The legend
  is B's "Later" left of START's "Skip" while the step waits for the player.
  No press is a wrong one in it.
  - **The join**: "Join Wi-Fi", "For covers, achievements, updates and
    Player 2.", "Change it later in MENU > Wi-Fi." On the stage, the
    networks the radio hears, four at a time in 72-unit rows inset 26, the
    one under the cursor filled in **accent** at **radius.row**, its words in
    **on-accent**; a name in **menu** **text-soft** at the left, its signal
    ("Strong", "Good - open") in **text-dim** at the right, the Wi-Fi
    screen's own words. UP and DOWN move and go round, A joins (the
    handheld's keyboard, 11.5, over the step and its scrim, for a password
    not saved), Y scans again, B is Later. The radio, the scan and the join
    are the Wi-Fi screen's (MENU > Wi-Fi): a radio that is off is turned on
    for the step without waiting for it ("Turning Wi-Fi on...", then
    "Scanning..." with **sweep**'s bar), and turned off again if the step is
    left with no network; a joined network is saved and the radio's setting
    with it, as MENU > Wi-Fi does. "Connecting..." while it joins; "Connected
    to Home" for 1.2 s, the line "Covers, achievements, updates and Player 2
    now work.", then the reward ("Got it!"); "Could not connect to Home" in
    **warning** for **hold-short**, then the list again, the network still
    under the cursor.
  - **The adapter step**: "Add Wi-Fi", "Plug a USB Wi-Fi adapter into the
    USB-C port." (the R36S family's "...into the OTG port.", as printed
    there), "No adapter? A phone's USB tethering works too." On the stage, a
    close-up of the handheld's bottom from its flat drawing (src/device/
    td_model.h: the body, the glass, the well, the keys, and the bottom
    edge's openings, `ports`: the Pixel 2's USB-C 2.0 mm right of the middle
    and its jack from tools/build-pixel2-model.py; the R36S's and the
    RGB20S's DC, jack and OTG from their model builders, whose places are a
    guess there), 124 mm across the stage, the adapter's port in the middle
    and the bottom edge 35 mm down, in the theme's roles as the tutorial's
    handheld; the adapter in its own materials (3.1): a USB-C to USB-A
    adapter in aluminium, 13.6 by 17 mm, its plug's tongue 8.25 by 6.65, a
    nano Wi-Fi dongle in it, black, 15 by 7.1, its light blue when lit. Its
    run (tour_plug_now): it comes up from 40 mm under the port to 1.5 mm in
    **plug-in** (600, out), waits 150 ms, goes in the last 1.5 mm in
    **plug-push** (180, in) and clicks; the handheld nudges 0.6 mm up in
    **press** and back in **quick**; the light blinks every 250 ms and three
    Wi-Fi arcs come in **quick**, 120 apart, in **accent-ink**; the port's
    ring in **accent** pulses until the adapter is at it and goes in
    **fade-out**. No overshoot. While no adapter is in, the run is a loop of
    3.7 s, faded out over its last **fade-out**. Once one is in (the profile's
    plat_has_wifi, looked at every 500 ms), the run plays once from that
    moment with **accept** at its click, the line says "Adapter found.
    Turning Wi-Fi on...", the note goes, and when the run is over the join
    comes, from its start. A model with no ports known (the R36H's) shows the
    adapter alone.
- **The choices**: after the power step's reward and before the finish,
  four steps make the handheld the player's - **Theme** (Appearance, Light
  or Dark), **Home Screen** (Spotlight, Gallery or Grid), **Sounds** (UI Sounds:
  Wood, Glass, Bubble or Off) and **Menu Music** (On or Off), the last only
  on a card with menu music to play. *(Added on
  2026-11-06, so the first start asks for the theme, the display mode and
  the sounds, and picked in the onboarding lab: after the lessons, side by
  side, the Home Screen as the display mode, Menu Music a step of its own,
  and the menu music playing in that step while it is on.)*
  - **Choosing**: a step starts on the setting as it is (at the first start
    the defaults: Light, Spotlight, Wood, On). LEFT and RIGHT move the focus
    round its choices, **move**, or **edge** on the wrap, and the focused
    choice is applied at once, to be seen and heard: the whole screen turns
    to the theme, the sounds play in the voice landed on (Off is silent),
    and the menu music plays while On is focused and fades out on Off. A
    keeps it, saved to the key MENU's row writes (`appearance`, `home`,
    `uisounds`, `bgm`), with the lessons' reward ("Saved!" in Zyper's
    bubble) and the next step after **tour-reward**. Any other button is a
    wrong press, "That's B. Try LEFT, RIGHT or A." START skips: a choice
    looked at and not kept goes back to what was saved, and a step not
    reached keeps its setting.
  - **Side by side**, no stage and no glyph: the choices themselves, each
    with its name under it, the title, the line "Press LEFT or RIGHT to look,
    A to keep it." and the note "Change it later in MENU > Appearance." (the
    row's own name) on 11.10's lines. Two choices are 380 x 285 previews at
    y 96, 56 apart (x 104 and 540); three (Home Screen) 272 x 204, 32 apart,
    on the two's middle line; the four sounds are 180 x 180 tiles at y
    130, 32 apart. A name is **meta** 48 under its choice's bottom edge,
    **text-dim**, the focused one on an **accent** pill in **on-accent**.
    The focus is a 6-unit **accent** ring 10 out from the choice, sliding to
    the next in **move** on **out**, the name's pill going with it. The
    reward's check sits on the kept choice's top right corner.
  - **The previews**: Theme shows the home screen in Spotlight in Light and
    in Dark, both, with the screen around them in the focused one; Home
    Screen shows Spotlight, Gallery and Grid in the theme that is on. They
    are the launcher's own frames of a card holding the little shelf's five
    systems (Grid's twelve, so it reads as a grid) - stand-ins, as on the
    stage, never the player's library -
    shipped as `res/tour/home-LAYOUT-THEME.png` (380 x 285) and made by
    `make tour-previews`; a 3-unit **edge** frame at **radius.row**. Sounds
    is a speaker and Menu Music a note, each drawn in **text-soft** on a
    **surface** tile with a 3-unit **edge** (Off crossed through), the
    speaker's waves pinging as its voice plays.
  - **Progress**: the strip has a segment for each choice after the
    lessons' thirteen, 17 (16 without tracks), filled as theirs are. On the
    Pixel 2 the choices are centered, as on the Brick: the handheld is for
    buttons, and these steps teach none.
  - Each step is a few texture copies and the words, at the panel's 60 fps:
    the sounds' and the music's tiles are drawn once a theme into textures
    (drawn every frame, the four speakers held the Pixel 2 to 41.5 fps).
- **Reward**: a 76-unit **accent** disc with an **on-accent** check at the
  stage's top right, (852, 84), appearing in **quick** (out); Zyper, 120 high,
  comes up from under the bottom edge in **move** to (96, 684), hops and pants
  once he is up, and a bubble beside him at x 168 says a cheer ("Nice!", "Got
  it!", "Woof!", "Perfect!", "Good one!") in **meta**, **ground** on
  **text**; the **reward** sound. The next step comes on by itself after
  **tour-reward** (1100 ms), and Zyper goes down in **exit** as it does.
  Between rewards the corner is empty. Up or down, he goes from wherever he is,
  so a reward that follows a wrong press does not snap him.
- **One Zyper at a time** (section 10): in the power step the stage's is the
  one until the press, and from the press the stage plays on without him and
  the corner's comes up.
- **A press of the wrong button**: **deny**, Zyper up from the bottom edge with
  the rig's failure, the right glyph pulsing twice (6%, in **tour-pulse**),
  and his bubble saying "That's X. Try Y." for **hold-short**, after which he
  goes down. In the power step the bubble says it alone, his place taken by
  the stage's Zyper. A bubble too wide to keep 16 units clear of "START: Skip"
  takes its second sentence to a second line above. Where the bubble would
  meet the step's note (a long answer, or one of two lines), the note
  yields: it fades out as the bubble comes in **quick** and back as the
  bubble goes in **fade-out**, so nothing is drawn over it; a note clear of
  the bubble stays. `check-i18n-shots` draws every step's wrong press in
  every language on every handheld. In the brightness step a
  volume key alone says "That's volume. Hold MENU too." ("Try F1 or F2." on
  the Brick), and MENU alone "Hold MENU, then press VOL+." START, POWER, HOME
  (the Brick Pro's, which goes Home through zyhome, outside the launcher) and
  the volume and brightness keys are not wrong presses, and a press in the
  first 250 ms of a step, of any key, is the last step's thumb and is not
  heard. L1/R1 are wrong presses in every lesson but Move Around, whose note
  names them: there they jump its little shelf and count as no move, as its
  line asks for LEFT or RIGHT, and UP and DOWN are wrong *(the R36S test of
  1.1.1-test.3)*. In Leave a Game and Lock the Screen Zyper says how the pair goes
  (the table above); the lock's chord, in any other step, is nothing, and
  never locks the handheld while the tutorial runs. In Unlock the Screen
  SELECT and START are its hold, any other button a wrong press ("That's A.
  Try SELECT+START."). L2 and R2 are wrong presses in every lesson, Music's too, whose note
  names them: no step waits for them, so Zyper answers "That's L2. Try
  SELECT." like any other misclick. The Pixel 2's device layer reads L2+R2
  together itself, outside a game, to flash the battery level on its side
  lights, in the tutorial as anywhere; that chord sends neither button, so it
  is no misclick.
- **The volume and brightness keys** work in every step, as on every screen,
  and answer their own.
- **POWER** is the tutorial's in its own step until it is pressed; anywhere
  else, and a second press during that reward, it turns the handheld off.
- **START** skips at any point but Unlock the Screen, whose hold it is half
  of (pressed a moment before SELECT it would end the tutorial), "START:
  Skip" in **meta** **text-dim** at the bottom right, its right edge at
  1000, not drawn in that step. After a skip at the first start, a
  one-line message (11.8), "Show Tutorial is in MENU.", holds **hold-short**
  over the shelf; any press puts it away.
- The sounds: **accept** for the welcome's and the finish's A, **move** (or
  **edge**) for the first move, **reward**, **deny**, **back** for START.
- MENU is pressed as it is let go on every handheld, so the Settings step
  answers there; its glyph lights while it is held (in_state's `held`, 11.9
  "One input model"). The Pixel 2's brightness chord is MENU+VOL in the tutorial and in
  MENU > Controls alike, the names its glyphs carry. Go Back's loop shrinks a game back to its card, as this
  table always said, though in a game B is the game's and MENU leaves it; a
  truer loop would be the games shelf stepping back to the systems row, which
  is a new pick.

### 11.11 Loading screen
While a port starts. The game's cover (a game with no art, its generated
card) at equal area 368x512, centered at 272, 376, with the **focus** lift.
Beside it a column at x 536, 456 wide, its block centered on y 312: a 48x6
band in the system's mark color, the system's name in **meta** **text-dim**,
the game's name in **title** in up to three balanced lines 64 apart, and
"Starting. This can take a minute." in **meta** **text-soft**, broken after
"Starting." when it does not fit. Behind it all, the cover blurred to fill
the screen under the theme's **ground**, 70% at the top to 90% at the foot,
raised as far as the cover needs for every word on it to keep 4.5:1. The
band does not raise it: where the band is under a mark's 3:1 against what is
behind it, its color moves toward **text**, in twentieths and no further than
it must, which also gives a pale system color (Nintendo DS's silver on
Beard) its 3:1. Zyper's bounce loop stands under the column, his left edge
on its left edge (`loading.txt` x 315 y 330). No word and no part of the
cover is in his frame: only the backdrop, and the soft edge of the cover's
lift, which reaches it by a few levels at the most (7 measured). So the
splash must copy the still back under his frame before it draws each one,
not fill it with the ground.

**The port's output** (1.0.6, after a player's first start installed for five
hours behind this screen with no sign that anything ran): the latest line the
port's script and PortMaster print, at the foot, as it comes, once the screen
has been on the panel 5 s in a row, and from then on whenever it is. A quick
start shows nothing new: PortMaster's own start prints "chmod: /dev/tty0: No
such file or directory", harmless, which read as an error for the three
seconds before its window; and the screen back for a moment between its
splash and its window counts from zero again. One line in
**support** **text-dim**, from the cover's left edge to the column's right
(992), its capitals centered on the foot's 720 (`DS_FOOT_Y`), or just under
Zyper's frame when they would reach it (724 in Lexend). Its box, the font's
whole height, is held to 4.5:1 for **text-dim** as the words are, the scrim
raised for it where a cover needs it. The line is what a terminal would show:
what follows the last carriage return, escapes and other control characters
dropped, a run of spaces one space, a letter the face lacks left out; a line
too wide ends at the last whole letter that leaves room for an ellipsis. The
lines of ZyperOS's own programs (`portkeys:`, `zyhome:`, `ssh:` and `mdns:`,
which portkeys runs over a port, also where one lands in the middle of a
progress line the port has not ended yet; `port:` and `kernel:` at a line's
start) and all the log gets while the in-game menu is over the screen are
passed over. The launcher writes the letters at the panel's size (18 px), the box and
the ink (src/portload.c, `port_out_write`), the letters drawn once and kept on
the card, so a start does not wait for them; plastron's splash draws them into
its own buffer only, a few times a second while that buffer is on the panel
and not at all while anything else is (splash/src/portout.h), so a port's or
PortMaster's own window is never drawn over. A splash older than 1.0.6 shows
the screen without it.

A name too wide for its box breaks balanced, not greedy: one line when it
fits, else the fewest lines that fit and, of those, the break whose widest
line is narrowest (src/linebreak.c). A sentence set left in a list's place
(the in-game menu's Achievements tab, 11.46) is filled instead, each line as
far as it goes, so it reaches the panel's right margin. Either way, the ">"
of a way through the menus ("MENU > Downloads") stays with the word before
it: no line starts with one.

### 11.12 Header and status corner

A quiet header sits on **ground**, without a container or divider. The clock
stands at its left end, from x64, in **topbar-clock** **text** with tabular
digits (35, the action's 28 and a quarter more), where a ZyperOS wordmark was
until the time took its place (2026-11-05). The home and games pages carry no
wordmark.

The top bar is a quarter larger than it was until 1.1.2-rc.1 *(my call,
2026-12-12, after the first release candidate)*: every mark, every gap, the battery's
charge and the time left, and the clock. The status row is 30 units high (24
until 1.1.2-rc.1), centered on y64, so it stands from y49 to y79, and
right-aligned to x960. Each measure below is the older one times 1.25, with
the strokes kept to half units. The bar has its own text roles, **topbar**
(30, chrome's 24 grown) and **topbar-clock** (35), and its own **cell** (22),
so **chrome** and **action** stay as they are on every other screen.
Battery, Wi-Fi, a connected Bluetooth headset and headphones in the jack
retain the marks below. It
is one component in one layout, the top bar (src/topbar.c), and the same
header, clock at the left and marks at the right, is on every screen over a
paused game (PR #40) and every MP4 screen (2026-11-09): its shelf, an album's
tracks, Now Playing, a video with its controls and the lock screen over them,
each in its own theme. The second layout, the clock beside the marks at the
right, which Now Playing, a video's controls and MP4's shelf drew, is gone. MP4's shelf puts nothing in the
row between the clock and the marks since it is a games shelf's (11.67), and
a video with its controls puts its title there in **action**
**text**, centered, or sliding when it is longer, as a long name slides
everywhere (2026-11-18: it was cut). A background track
occupies only the space between the logo and the measured status corner. Its
music mark, two eighth notes on one beam (heads of radius 4.5, stems and
beam 3-unit strokes) in a 30-unit cell, uses **accent-ink**; paused
playback uses a pause's two bars, 5.5 wide. Both are drawn as the status
marks are, by signed distance (src/status.c), at the row's height and in
each theme (2026-11-09: the note of rectangles and discs before it looked
bad). The track uses
**topbar**, **text-soft**. A name wider than its room (at most 320) slides
back and forth inside it, the launcher's one marquee (ui_text_marquee: the
same hold, pace and faded ends as a long game title), starting over with each
new song and drawn only while it moves, the holds slept through
(ui_pingpong_wait); a name that fits stands still, centered. It never
scrolls over the clock or changes the status marks' positions. No track means
no music mark or empty capsule. Cached player state drives updates, not an
extra socket query during rendering. A track change, pause, resume or stop
requests a frame even when the rest of the home is still.

Panels stay clear of this header. Their minimum top edge is y96 when drawn
over the home or game shelf. The level bar may temporarily cover the header;
it has priority for direct volume or brightness feedback.

- **Clock.** "10:08", 12-hour with no AM or PM (the words would carry the
  corner into the systems card), or "22:08" and "09:05" when MENU > Clock is
  24-hour. None while the clock reads before 2026: a Pixel 2 never set keeps
  2018.
- **Wi-Fi**, 45 wide: a wedge of radius 10 and arcs at 17.5 and 27.5, 45
  degrees each side of straight up, 5-unit strokes as the bar's speaker waves. The
  lit parts **text-soft** and the rest **track**: all three at -60 dBm or
  better, two to -70, one under, from `wpa_cli signal_poll` every 2 s
  (My call: a second fork beside the state's, never in the same frame,
  since neither kernel fills `/proc/net/wireless`); all three when the
  driver cannot say. On but not connected (no network, or one joined with no
  address yet), the whole fan in **text-dim**, crossed by a 5-unit slash cut
  4 units out of it. Off, or no radio (a Pixel 2 with no adapter): no mark.
- **Online through a phone**, 38 wide, right of the fan, on the Pixel 2
  while the route out to the internet with the lowest metric is a phone's
  USB tethering (11.36; `net_via_phone`, phonelink_way_out's own reading of
  /proc/net/route, no fork): two links of a chain, each half a circle of
  radius 5.6 with arms 5 long toward the other, and a bar 12.5 long through
  both, a 4-unit stroke as the rune's, in **text-soft**. None while the
  phone has given no address yet: the phone message says what to do until
  then. It comes as the route does: the shelf asks for a frame when it
  changes. Host shot: `--status tether=on`. *(My pick in the phone
  tethering lab, 2026-11-30, for #481: an icon next to the battery.)*
- **Bluetooth**, 20 wide: the rune, a 4-unit stroke in **text-soft**, on the
  Brick while a headset is connected.
- **Headphones**, 30 wide, between the rune and the fan, while a cable is in
  the jack (the codec's SW_HEADPHONE_INSERT): a headband of radius 11.25, a
  4-unit stroke as the rune's, its ends inside two cups 7.5 by 12.5, in
  **text-soft** (2026-11-09). Audio Channels' Auto plays stereo there.
- **Muted**, 33 wide, between the fan and the battery, while the FN switch
  is on (the Brick's side switch down, gpio243 reads 1) with Mute its job
  (11.82) and every output is silent, headphones too: the volume bar's
  speaker, a body and a cone, and a cross where its waves would be, a
  4-unit stroke as the headphones', in **text-soft**. Only on a handheld
  with the switch (the profile's `fn_switch`) and only on Mute. The
  launcher's log says "brick: mute switch on" or "off" at the start and at
  each flip.
  *(#482, 2026-11-26: "no sound" on a Brick whose bar still moved; my
  answer there: "I'll make the mute show on screen so this doesn't confuse
  anyone".)*
- **File Transfer**, 30 wide, left of the others while it runs behind the
  shelf (11.23): an arrow up and one down, 3-unit strokes, in **text-dim**
  with nothing moving and **text-soft** while files move; then a 2.5-unit ring
  of radius 13.75 round them in **track**, filled clockwise from the top in
  **accent-ink** as far as the upload on its way. Not while its own screen is
  up. *(My pick in the File Transfer 2 lab, 2026-11-06: "A mark in the
  corner".)*
- **A download**, 30 wide, right of the USB plug, while System Update
  downloads or installs behind the screen (11.17), or a Scraper or
  Achievements run goes on behind it (11.19): an arrow down into a tray in
  **text-soft**, in File Transfer's ring, swept as far as the download, or
  as far as the runs have got together. Not on the page that shows it.
- **The second card**, 25 wide, between the mute switch and the battery,
  on a handheld with a second card slot while cardslot reads or checks the
  card in it or its games are listed (11.77): a microSD card, filled, its top
  right corner cut and a notch in its right side, in **text-soft**. It
  pulses as the calculating dots fill, a step every 400 ms (full, two
  thirds, a third, two thirds), and asks for those frames for its first
  minute only, then stands at full: a check of a big card can take minutes.
  Host shot: `card2-corner` (`--card2 busy`; `--status card2=STEP` for a step of its pulse).
- **USB plug**, 30 wide, leftmost, on the Pixel 2 while something on the
  USB port waits for an answer to What did you plug in? (11.36): a plug
  pointing up, its metal end with two slots over a body of radius 3.1 and a
  3-unit cable under it, in **accent-ink**: something waits for you.
  MENU > USB Device asks again. *(2026-11-10.)*
- **Battery**, 55 wide: a 50 x 30 body in a **frame** outline, 4 units thick,
  with **radius-chip** corners, a 4 x 10 tip, and a fill up to 35 x 20, at
  least 5 wide while there is any charge. **text-soft**; **warning**, outline and
  fill, at 10% and under off the charger, the fill blinking a second on and a
  second off at 5%, the same as Diatom's disc over a game; charging, the fill
  in **accent-ink** and a bolt over the body, cut out of it by its own
  half-stroke; on the cable and held at the charge limit (11.26), a plug in
  **text** in the bolt's place, cut out the same way: two prongs, its body
  and its cord. It replaces the low-battery dot.
- **The charge in the battery** (Battery Icon's **Percentage** and **Both**,
  below; what I chose on 2026-12-11, from each way drawn on the five
  handhelds at their real size): the number alone, "82" with no percent
  sign, inside the body, in Lexend SemiBold at **cell** (22), the largest
  the body's height allows: a 0 is 16 units tall, its ink on the row's
  middle (10 panel pixels on the Pixel 2, 0.76 mm on its 48.8 mm of glass;
  1.02 mm on the Brick, 1.10 on the R36S and the G350, 1.12 on the R36S Plus,
  1.28 on the Smart Pro; 13 units, 0.62 to 1.04 mm, until 1.1.2-rc.1), the digits centered on their advance
  (proportional: centered in the body, they move nothing beside it). The
  fill is the level, 1 unit inside the outline, up to 40 x 20 with 5-unit
  corners, at least 5 wide while there is any charge, and the digits are cut
  out of it, so the ground shows through them where they cross it; past the
  fill's end they are in the outline's ink. The number and the level are
  read at once, over the filled part and the empty part alike. The body
  grows for "100": it is as wide as the digits and 12 more
  (`STATUS_NUM_AIR`: the outline, the fill's unit, air), never under 50, so
  only 100% makes it wider, by 2, and the marks before it glide left by
  that (below). Charging: the fill in **accent-ink**, the digits cut out of it as
  always, nothing over the body, and the bolt beside it: 0.8 of the mark's
  bolt (16.5 x 23) in **accent-ink**, on the row's middle, at the right end
  of 21 units of room right of the tip (`STATUS_BESIDE`), so the marks glide
  left by 21 on the cable; held at the Charge Limit, the plug there, as
  tall, in **text**. Low, 10% and under off the cable, all of it in
  **warning**: the outline, the tip, the fill and the digits; at 5% the fill
  blinks as the mark's does, and the digits stay. The digits are drawn into
  the marks' texture with the rest (`src/topbar.c`'s cell_digits renders
  them once a value, `src/status.c` cuts them out of the fill), so the
  corner paints again only when the percent changes. The other marks keep
  their 15 to whatever is beside them. It replaces the percentage written
  left of the mark, "82%" in the clock's font, from 2026-11-05: no
  percentage is written beside the battery any more. The low-battery start
  screen (11.24) and the charging screen (11.25) keep the mark without it.
- **Battery Icon** (MENU, under Home Screen): **Bars** is the mark alone;
  **Percentage**, the default on a new card since 2026-12-11, is the charge
  in the battery (above); **Time Left** writes the time 10 units left of the
  mark in **topbar** and tabular digits, in **text-soft** (**text**
  over a paused game, where a white frame under **scrim.game** leaves
  text-soft short of its contrast) or **warning** when the battery is low
  *(2026-11-07)*; **Both** is the charge in the battery and
  the time left beside it, at once *(2026-12-11; asked for on the Discord on
  2026-12-06, "Battery percentage + Time left?")*. Nothing takes turns. The
  marks before the time stand 15 units left of it. When what stands left of
  the battery's right end changes width - the time comes, goes or changes
  width, the battery grows for 100, the bolt's room comes or goes with the
  cable - it glides to its new place in **move** (160 ms) on the **out**
  curve, from wherever it is, a new change taking over from there (the
  menus' `src/tween.h`): the marks, the time and the battery itself, by
  whole units, and the song's room between them and the clock with them.
  The bolt slides in with its room from the right end, fading in as far as
  the room has opened, and out the same way. The time's words show only as
  far as their room has opened, so they never pass under the marks still on
  their way *(2026-12-11: a glide, not a jump)*. The marks' texture is
  painted where they rest and blitted in two parts, the marks and the
  battery, so a glide paints nothing; the frames come only while it moves.
  Left and Right go round the four, A forward. Saved as
  `battery_icon` ("bars", "percentage", "time" or "both") in the device's
  database; a card that has one keeps it (the default was Bars until
  2026-12-11, and seeding writes only what is absent).
  The time is short: "2h 15m", "45m" under an hour, "3h" on the hour
  *(2026-12-11)*, each language's own short form (`corner.left_*`).
  Off the cable the time is `src/battery_eta.h`'s: the battery's average use
  since it was last charged *(2026-12-12, my pick: an R36S Plus at 85% said
  23h after a start, from one idle current sample, where a 10-minute average
  of the falls before it was lost at every start)*. The gauge reads whole
  percent, so the average is the percents fallen from the first fall after
  the cable came out to the latest over the time between, with the part of a
  percent already used since the last fall counted (it counts down with the
  clock) and a fall that is late lowering the average as it waits. A
  power-off keeps it in the device's database (`battery_since_charge`) and
  the next start goes on from it, the time off not counted, unless that start
  is on the cable or reads more than was kept (a charge while off).
  It is the time to BATT_EMPTY_PCT, where the launcher saves and powers off,
  not to 0%, and it is shown to the minute under 10, to 5 minutes under 10
  hours and to the hour after, a number changing when it means something. It
  starts after two falls (the first only marks where a percent began): a few
  minutes after a start, longer at a light load, so the first number is the
  gauge's own *(2026-11-08, from a first try on the Pixel 2: the time left
  showed only after a while)*: `charge_now` over `current_avg`, less the
  charge under BATT_EMPTY_PCT, read through `plat_charge_read` every 2 s
  from the first read, the current averaged by time since the cable came out
  (`batt_cur`: the RK817's `current_avg` is one sample every 8 s). The
  average since the charge is blended in by a weight that rises in a line
  over 20 minutes from its first rate (and goes on from where it was after a
  power-off), so the shown time does not jump and the better long-run number
  takes over; a gauge with no current file (the Brick, a simulator) gives
  the average alone. The cable, a gauge that rises with no cable and more
  than a day clear it. On the
  cable the gauge's straight line (the charge to the Charge Limit, or to
  full, over the current going in; 50 mA or more) is blended over 30 s into
  the charging screen's time to full (`src/charging.h`, CC then CV, after its
  30 s settle). `batt_corner_kind` says what the corner writes: the time, the
  time to full on the cable; "On hold" held at the Charge Limit, and
  "Charged" when full, in the time's place beside the plug or the bolt
  *(2026-11-08)*; and nothing while there is no time yet, or where none can
  come (a charger whose gauge cannot say its current): the battery says the
  rest *(2026-12-11; three dots and the percentage stood there before)*. Up
  to `STATUS_PCT_MAX` (200) units are kept for the text; the corner asks for
  a frame each minute while it shows a time, as the clock does.

The games title lives below the cover row (11.1), separate from the header.
Status marks are cached in a small texture when their values change; the
clock requests a frame at the next minute. Cable changes use the shared
200 ms charger cache while capacity remains on a five-second interval.

The whole header stands in the same place on every MP4 screen and on every
screen over a paused game - its menu, the save slots, the achievements (
2026-11-04), where the dot was: on MP4's screens in the theme, over a paused
game in Salt & Pepper, as scrim.game is dark in both.

MENU > Clock, under Date & Time: **12-hour** (the default) or **24-hour**, for
the corner and for Date & Time's own row and Hour.

---

### 11.13 About ZyperOS
Six read-only pages, Left/Right to change them, round from the last to the
first. The first keeps Version, Address, Battery and Awake for, and Last
Restart for 30 days after ZyperOS restarted a start (11.70). The second
shows Storage used, Storage free, Storage total, Battery health, Full charge
and Design charge. The third, headed **The name**, is the README's story of
it: Zyper, my dog, who passed away, and zippy and hyper, signed Tarik;
laid out as a synopsis is, but it holds still: it opens at the top, **Up**/**Down**
scroll it a line at a time (held, they repeat) and it stops at the top and at
the bottom, with the same soft edge a scrolling card has wherever more text
is hidden, so the top has none and the bottom has one until the end (11's
synopsis rule is for a synopsis, which still walks by itself). **Left**/**Right**
still turn the page. The last, headed **Thanks**, is one page walked by hand
as The name is (**Up**/**Down** a line at a time, held they repeat, stopping
at the top and the bottom, the same soft edges): the README's Credits as
rows, who on the left and what of theirs on the right, short enough that no
row scrolls sideways, Eric Reinsmidt first; then, under a rule and the
heading **Help with other handhelds**, the people who help with the other
handhelds ZyperOS runs on, a name and the handheld each (src/about_screen.c's
`ABOUT_HANDHELD_THANKS`, shown only while it has a row), names and handhelds
written as they are in every language; a helper's handhelds too long to sit
beside the name with a row's height of air go on under it, right-aligned on
a row of their own, broken after a comma (`TrimUI Brick,` then `Smart Pro,
R36S`), never cut; and held at the foot, under the footer's rule, the note
"All licenses are in Licenses/". The last two have a QR code each, one a
page so a phone's scanner never picks the wrong one, since a handheld cannot
open a link. The fifth, headed **Thank You**, says "Thank you for playing,
testing and sharing ZyperOS." beside the Discord's code, named **Join the
Discord** over `discord.gg/Ust8sE22Tm`. The sixth, headed **Support
ZyperOS**, says "If you'd like to help me keep it going, a one-time tip is
welcome. It's optional and unlocks nothing." (as zyperos.com/tip says)
beside the tip page's code, named **Leave a Tip** over `zyperos.com/tip`.
On both the code is on a tile at the panel's left, as large as the panel
leaves beside the longer address, in whole units a module from the longer
address's code, the same tile in the same place on both pages; beside it the
words in **meta** **text-soft** filled to the column, and at the tile's foot
the name in **meta** **text** over the address in **meta** **text-soft**. A
code is drawn as Wi-Fi File Transfer's (11.16, `hotpanel_code_in`: ink on
Beard's surface in both themes). No colon in their words, in any language.
`check-about-shots` reads exactly one code a page with zbarimg on every
handheld.
Every page uses the standard menu panel and one measured width. The **meta**
**text-dim** page count, "1 / 6" to "6 / 6",
sits at the right of the panel's heading, with space reserved around the
centered title. No page text floats over the shelf. No row changes a
setting. Host shots: `--about 0` to `5`, and `--about-scroll F` (0 to 1) for the name's page or the thanks scrolled F of the way down. *(I picked Details, then put its page information inside the panel,
2026-11-04. On 2026-11-06 came the page on the name, a tribute to my dog,
and a thank-you page to the open-source work ZyperOS is built on. On 2026-11-07 it stopped scrolling by itself, so I can scroll it. On 2026-11-16 the thanks became one page that scrolls, like the name's, so I can thank those who help me with other handhelds there. On 2026-11-28 a helper's handhelds went on to a second line rather than be cut or shortened, and a thank-you page with the Discord's QR code came, with a page of its own for an honest, optional tip: one code a page.)*

Storage is the mounted card's filesystem in decimal GB. Free is the available
space; used excludes reserved blocks. Capacity comes from the battery
controller's charge_full and charge_full_design in microamp-hours, displayed
as whole mAh with grouped thousands. Health is their ratio, rounded to a whole
percent and capped at 100, explicitly "100% estimate" rather than a measured
wear claim. Missing, zero or invalid capacity readings show "unknown". On the
GKD Pixel 2 the full charge was only ever the design's 1730 mAh, so health was
100% on any battery. Its kernel now measures it (plastron's
9-px2-rk817-wear.patch): a full charge marks the gauge's counter, and the first
start after 30 minutes or more off at 50% or under at rest compares what went
out with that level and moves the full charge half way to the measure, kept in
the PMIC over updates, slots and cards. A start over 50% at rest keeps the
mark (9-px2-rk817-wear4-kept-level.patch): until then every rest after a full
charge came near full, cleared it, and nothing was ever measured. It says how
many times it measured (charge_full_learned); until the first, Battery health
and Full charge both read "Not measured yet", not a 100% that says nothing.
The Brick's gauge does not say, and shows the estimate as before. *(Checked
2026-11-19: updates did not lose the battery's health; it had never been
measured.)* Storage
and capacity refresh every two seconds while About is open. The charge row
uses the shared battery cache and follows the charging corner's timing.

### 11.14 MP4
The media player, Muse until it played video (2026-11-05): "MP4" on
its card, its Controls page, the tutorial and every line that names it, and
in the code from 1.1.0: `mp4` in its names, the daemon `mp4d` on
/tmp/mp4d.sock, its settings under `mp4.*`. A handheld's `muse.*` settings move
there once, at its first start (src/mp4keys.h). The shelf's tag is `MP4` too
from 1.1.1 (it kept the old name, `MUSE`, until then): what is keyed by it -
its sort, view and other settings in the handheld's database and the card's
library, a card's `.last` - moves to `MP4` once, at the first start, and the
system art is `MP4` (my call, 2026-12-01: one name, inside and out). A book's and a video's places (`book.*`, `video.*`) are
keyed by the file, not the tag, and keep their names.

- **Shelf.** One card, three kinds: MENU > Show steps All, Music,
  Audiobooks and Videos, only the kinds the card has, and is there with two
  or more. All, where it starts (2026-11-09, "Tudo"), is every album, book and
  video on one shelf, mixed: by Folder, the folders' names (a loose film's
  own), or by Title; its count row is Total, and each card carries the art
  badge (11.1) of its kind: an album, a book or a video. A film straight in
  `Videos/` is a card of its own and A plays it; a folder of videos lists its
  files like an album. A video's cover is a picture beside it with its name, else one of its
  own frames (src/mp4d/cover.c). On videos, Sort By is Folder or Title and
  there is no Album Art; Shuffle All and Album Art are on music, and on All
  when the card has songs. MENU > View and START show the shelf in Covers,
  Grid or List (11.67).
- **Video.** On Now Playing, one view, as a phone's or a TV's player
  (1.0.6; before, two views Y turned between, the smaller one giving up
  nothing to the keys but its frame): the picture as wide as the screen at
  16:9 under the header's band (the clock, the title in its row, the marks)
  on **ground**, the same size in every language; over its foot, on
  **surface** at 92%, the bar with the time played and the time left at its
  two ends on one row, and the keys under it on every screen's foot. The band
  is as tall as the keys need: a language whose words take a second row
  makes it taller, never the picture smaller. The controls come up on any
  key, which also does what it does (the first press too, as a remote's
  would), stay for **hold-controls** after the last press and for as long
  as it is paused, in over **quick** and out over **fade-out**. Y turns
  **Repeat** (MP4's MENU > Repeat on Videos and All: Off, One, All and
  round), kept, and brings the controls up as any key does, Repeat's mark
  beside the time when it is not Off; the keys say "Y Repeat" between X and
  L1/R1 (2026-11-19: Y changes it; it showed or hid the
  controls before). The header goes and comes with them, at the
  same pace, and the ground around the picture eases with them from
  **ground** to pure black (#000): hidden, there is the picture and black,
  as a TV's player has it (2026-11-18: when the footer times out while a
  video plays, the top bar goes with it and the ground goes pitch black). Then, the surround gone, the picture
  grows to the whole screen over **turn**, its shape kept and black only
  where its shape is not the screen's, so a 4:3 film fills the Pixel 2
  (2026-11-19: the video at full size once the surround
  is gone); on a key it goes back to its box over
  **quick** before the surround comes back over **quick**, so the header
  never stands over the picture. A 16:9 film is the same size either way
  (its box is the screen's middle) and waits for neither. The title in the
  header's row slides when it is wider than its room, from its start each
  time the header comes back, and is drawn as it moves, paused too. Paused
  or stopped, a play disc (`ds_play_disc`) stands in the picture's middle,
  its triangle centered by its centroid (UI_GLYPH_PLAY is drawn so; it sat
  a sixteenth of the disc right before, 2026-11-19). Under the lock the
  controls stay hidden, and with them the header, the picture whole on
  black: no key they name works there.
  **Too big, or no picture.** The daemon judges as it plays whether this
  CPU carries the video: more than a quarter of its pictures dropped in two
  stretches of 2 s running and it says the video is too big, two stretches
  under a tenth and it takes that back; the first stretch after an open, a
  seek, a pause or the screen coming back is not judged, as the decoder
  catches up then on any file (src/mp4d/vidtry.h). A format nothing here
  decodes, or a decoder that gives not one picture, it says there is no
  picture. MP4 says so in words rather than
  show a slide show or a black box (2026-11-19: a size that cannot keep up
  is said plainly): the notice's slab (11.7) centered over the
  picture's foot, **inset** over the band, what the video is ("AV1 ·
  1920x1080 · 60 fps", **meta** **text-dim**) over what that means in
  **label** **text** ("Too big to play smoothly here.", "This video's
  picture cannot play here."), on one line or two balanced (Chinese and
  Japanese set their own break), no wider than a menu panel. Too big, the
  controls come up as on a key when it is first said, and the notice comes
  and goes with them; no picture, it stands in the black whatever the
  controls do. With dav1d on the Pixel 2 (2026-11-19), AV1 plays whole up to
  1440x1080 at 24 fps, 1280x720 at 60 and 1920x1080 at 30; 1920x1080 at 60
  is too big.
  The keys are hints as the shelves draw them (`page_hint`: a glyph and a word,
  **chrome** type, **text-soft**), from x 64 to 960 with the room shared out, and
  on a second row above where a language's words need it, never cut: A, B,
  X, L1/R1 (a folder of more than one), the d-pad with its sides lit
  (11.4). Now Playing's music view keeps Y (its mode or a book's speed).
  The picture is drawn under the screen at the panel's own resolution
  (plat_video_under), so nothing scales it twice. A video keeps its place
  as a book does, per file; none is kept in its first or last minute.
- **Lock screen.** X on any MP4 screen while something plays, **SELECT** and
  **START** pressed together there (2026-11-09: one gesture locks and
  unlocks), or MENU > Lock Screen; and MENU+L2 (11.61) on any MP4 screen
  while something is playing or paused, the same lock over the same picture
  drawn live. It is the system's one lock (11.61), MP4's picture under it.
  SELECT alone still closes MP4, as it is
  let go rather than pressed, since it may be the first of the pair. With
  music, a book or a video playing, a click of POWER locks too, on any screen, over a
  game and over your PICO-8 (11.47).
  Every button is blocked, POWER too, but the volume keys; **SELECT** and
  **START** held together for **hold-unlock** unlock. While music plays POWER
  is not blocked (11.47): as it goes down the lock screen lights, under the
  unlock line a second line in its words and style, "Hold (POWER) to
  turn off" (**meta** **text-dim**, the POWER glyph of 11.9, broken over two
  rows as the unlock line is where it does not fit; the panel grows by 28
  and the line), it stays lit while POWER is held and for the
  pill's life after, as for a volume key, and the hold done turns the
  handheld off through the lock, as Auto Off does. The line shows only while
  music or a video plays, when a hold is what turns off: it answers the player on
  Press whose click, out of habit, locked rather than turned off (principle
  2: a press nobody can act on says why, and how). Host shot:
  `mp4-locked-music`. The lock screen - Now Playing
  under the menu scrim, and a panel 720 wide, wider only for a line no break
  fits: the padlock in **accent-ink**, "Locked" in **title**, "Hold (SELECT)
  + (START) to unlock" in **meta** **text-dim** with the glyphs of 11.9, on
  one line where it fits the panel less 48 each side and else on two, broken
  where they come out most even ("Segure (SELECT) + (START)" over "para
  desbloquear") - shows for **hold-lock-lit** as it locks, again for as long
  at every press of a blocked button (2026-11-09), and while the pair is
  held, the settings pill filling over the hold at the top (11.6's Hold to
  Unlock; until 2026-12-12 a bar under the line in the panel). Music turns the
  backlight off between. The volume keys step
  the volume and show the bar of 11.6 as anywhere; with music they light the
  lock screen with the bar over it for the bar's life (**hold-bar** after
  the last press, then **fade-out**), a key held keeping it lit, and then it
  is dark again. A video playing stays in sight, and the bar comes over the
  picture with no panel; a video paused is a still picture, and the screen
  goes dark between as with music.
- **Shuffle All.** MENU on the music shelf: every song on the card, the mode
  set to shuffle and kept.
- **Player Look.** MENU on the music shelf, under Shuffle All: how Now
  Playing shows a song. Cover, the cover large as it always was, is the
  default; the others are 11.64's.
- **Repeat.** MP4's MENU on the shelves with videos (Videos, and All):
  videos' own play mode, **Off** (each once, in order, as before), **One**
  (the video playing, again and again) or **All** (its folder, round
  again), never shuffled; left and right step it round, A opens the three,
  it applies to a video playing now and is kept (`video.mode`), and music's
  mode, Y's on Now Playing, is left as it is. The video's controls carry
  music's mark for it before the time left, at music's size (half again the
  times' line, so repeat one's 1 reads), and none for Off. A video looping
  holds Auto Off as music does, so the screen stays on while it plays
  (2026-11-19: loop playback, to leave a film playing as a decoration). Y in
  the video player stays the controls' key.
- **Quit.** The last row of MP4's MENU on every shelf (music, books, videos,
  All), from the shelf, an album's tracks or Now Playing: MP4 closes, as
  SELECT closes it, to the screen it was opened from (the home, a menu, a
  paused game's menu). **X** does it from any row of that MENU, heard as A
  is, and the row carries X's glyph at its right (`MENU_KEY_X`, 11.9), as the
  in-game menu's Quit and its X (11.28). Like SELECT it leaves what plays
  playing, heard behind the home as above; A pauses it first for silence.
  What is paused it lets go: it stops, a book's or a video's place kept, and
  MP4's mark and track leave the top bar (11.12) *(2026-11-27, from
  1.1.1-test.3, where a song paused and quit stayed in the top bar)*.
  *(2026-11-18: a way to quit in MP4's menu, as games have, with the
  shortcut too.)*
- **From the shelf.** While MP4 is heard behind the home or a games shelf
  (music, a book or a video's sound, playing; the menu music is quiet for
  it), **L2**/**R2** do what **L1**/**R1** do on Now Playing: the track
  before and the next, or a book's chapter where its file has them, and
  the song pop-up (11.22) says what plays now. Paused or stopped, they are
  the menu music's again. *(The follow-up to #90.)*
- **Seek.** Left and right on Now Playing and on MP4's shelf: ten seconds
  a press; held, a step on every repeat of the lists' clock (90 ms after
  300 ms), ten seconds, a minute from a second held and five from three,
  each step kept under a share of the track a second: a sixteenth, then a
  tenth, then a sixth, and never under a second (src/seekstep.h). A song
  of any length is crossed in about seven seconds of holding, and a
  seventeen-hour book in about twenty as before. *(2026-11-27, from
  1.1.1-rc.1: a held seek crossed a 5-minute song in under 2 seconds.)*
- **Its boost from anywhere.** While MP4 is heard behind the home, a shelf
  or a menu, the volume keys there open, fill and empty its boost past the
  top as on Now Playing; behind a running game, each cell the game's keys
  move reaches MP4's sound at once (11.6).

*(My picks, 2026-11-05: Now Playing keeps its large cover (A over a
wider text column), video opens full screen (C over the view with
controls), the lock stays dark until unlocked, and SELECT + START unlocks
it, over L1 + R1. 2026-11-06: the volume keys work while locked, lighting
the screen only as long as the bar shows.)*

### 11.15 File Transfer page
The web page Wi-Fi File Transfer and USB File Transfer serve
(`res/web/`), in a browser on a phone or a computer. It wears Beard, or Salt
& Pepper where the browser asks for dark, and every value is a token: the
colors are 3's roles, the radii 6's at the Pixel 2's 0.625 (panel 18, card
14, row 9, key 8), the type 4's roles with **menu** at 16 px (**title** 20,
**label** 18, **meta** 13.5, held there so a phone reads it), the motion 8's
curves and times; `tools/designdef.py` writes them into the page's token
block. *(My picks in the File Transfer lab, 2026-11-05.)*

- **The PIN**: a **panel** over the ground, Zyper over the heading, four
  boxes of one digit (fields: **ground** in an **edge** line, **accent-ink**
  when focused). The page goes to the device as the fourth digit lands; a
  paste fills all four. Zyper breathes and blinks at rest, shuts his eyes
  while the PIN is typed *(My note)*, cocks his head 18 degrees at a
  wrong one for **hold-zyper-fail** while the digits stand in **warning**,
  and hops at the right one.
- **Wide** (880 px and more): a **surface** sidebar with the ZyperOS lockup,
  the card folders as rows, each with its pixel art at 30 (the open one is the
  **accent** fill, as the focused row on the handheld), the card's room, the
  uploads in a card, SSH's command over the cable, and **Settings** at the
  foot with a line mark. The listing is one **surface** panel of rows a thumb
  tall, in a column no wider than 960.
- **Narrow**: the folders are pill chips over the list, Upload is an
  **accent** button at the bottom right with **focus-small**'s shadow, the
  uploads fold to one line along the bottom that opens into a sheet, and
  Settings is behind a **⋯** at the top.
- **Rows**: a game's cover, an album's, an artist's four; a folder's pixel
  art; or a file's line mark; the name; the size in **meta** **text-dim**; a
  **⋯**. A game's cover is the one the shelf shows, found by the launcher's
  own lookup (src/esmedia.h's `game_media`): its own in its console's
  `.media`, a game in a folder of games too, else EmulationStation's (11.40);
  a disc set's folder or a ScummVM game's wears its game's. The listing
  names the game's video the same way (`video`), which the page does not
  draw yet. Under the pointer a row is **raised** (its size steps up to
  **text-soft**, since **text-dim** misses 4.5:1 on Salt & Pepper's raised);
  keyboard focus is the **accent** fill with **on-accent**.
- **Folder art** *(My pick, File Transfer 2 lab, 2026-11-06: "Pixel art
  on a tile")*: every folder wears the shelf's pixel art (`res/system-icons`,
  the 128-unit still, drawn at 40), on a 46 x 46 tile with **radius.row**
  corners: the system's color (or Folder Color's, 3.5) at 14% over
  **surface**, ringed at 30%; a folder of no system on the same tile in
  **text-dim**. A system's folder in ROMs and
  Save States has its own picture - every system the card knows, not only
  the shelves with games; the card's folders theirs (ROMs a cartridge, Music a
  vinyl album, Audiobooks a book with headphones, Videos a video tape, Menu
  Music a cassette, BIOS a chip, Saves a memory card, Save States a floppy
  disk); any other folder the small folder drawn for rows.
  All are ZyperOS's own system art (`res/system-art/original`). A picture
  that does not come leaves the line mark on the tile.
- **Hidden folders**: a name that starts with a dot (`.media`, where covers
  go) is not listed, unless Settings' **Show hidden folders** is on.
- **The second card** *(My pick, second card lab, 2026-12-10: "Both":
  `portal=both`)*: on a handheld with a slot for one (the profile's
  `card_slots`, src/card2.h), the card is a place of its own after ROMs,
  **Second Card** (the glossary's), once cardslot has a state to read; a
  one-slot handheld, and a two-slot one whose cardslot has said nothing, keep
  the eight places. It wears the card's mark (the second card lab's microSD
  card, filled, as the handheld draws it) at the pixel art's 30, in the place's own color, where the others wear their
  pixel art. It is the card's whole tree from its top as the card has it,
  another system's names and all (`roms/psx`): an upload lands in the card's
  own folders, and under its list one **meta** **text-dim** line says so:
  "The card as it is: its own folder names, as the handheld reads them."
  (web.card2.note). In its games folder (`roms/` or `Roms/`, any case, else
  the card's top: card2_games_root) a system's folder by its own name or one
  of EmulationStation's wears the system's art on its tile and the system's
  name under it in **meta** **text-dim** ("psx" over "PlayStation"), and
  stays where it is as a console's folder in ROMs does (xfer_console); the
  games folder itself stays too. ROMs's heading says whose it is beside a
  second card: "ROMs · system card", the part after the name in **text-dim**
  at the crumb's regular weight (web.crumb.system_card). The card may be
  ext4: a path through a link anywhere on it is refused, and a link is not
  listed. A folder the card will not open or describe (a damaged exFAT
  folder gives EIO) is listed in its folder with the rest, and opening it
  says "could not look" in the toast; the listing is never refused for it.
  - **Out** (pulled out, ejected, lent to Flash Drive): the place stays,
    dimmed to **text-dim** with the card-out mark (the outline, crossed).
    Opening it shows its heading and, in the list's place, the card-out
    mark at 64 over the handheld's words in **text-soft**, "The second card
    is not in TF2." (hare.card2_out, the slot named as the profile prints
    it), with no Upload or New folder; anything asked of it is answered 410
    with the same words, so an upload sent to it fails saying so. Its room
    line goes. The page hears it at its next question to the handheld
    (the room after a batch, a folder opened); the handheld follows
    cardslot's state file by its changes (card2_changed), never by asking.
  - **Let go**: before Eject or Flash Drive takes the card
    (card2_on_let_go), the handheld counts it out at once and ends what the
    page has open on it: an upload that says which file it is pauses with
    its part kept on the card, to go on from once the card is back; any
    other upload's part goes; a download is cut.
- **The uploads** *(pick: "One line and one bar")*: the heading, "Sending 3
  of 12", over one **meta** **text-dim** line, what is left in size and time,
  "4.2 GB left · about 6 min", and an 8-high bar for the whole queue in
  **accent-ink** on **track**; each file keeps its own bar under it. The time
  is the bytes left over the speed of the last 20 seconds, its words changed
  at most once a second; none until there are three seconds to go by; under
  a minute, seconds in fives. On a phone the bottom line says "3 of 12 ·
  about 6 min". When the handheld stops after the file on its way (11.23),
  the line says so in **text-soft**, the files that stay say "not sent", and
  the panel stays until the next batch.
- **The room** *(pick: "Send what fits")*: under the folders, "88.4 GB free
  of 119 GB", the size in **text-soft** SemiBold, and a 6-high meter of how
  full the card is in **text-dim** on **track**. Beside a second card, a
  line and a meter for each card by its name, the second's 8 below the
  first's: "System Card: 26.1 GB free of 64.0 GB", "Second Card: 76.7 GB free
  of 256.0 GB" (web.room.card), each its own card's room; the second's only
  while it is in. A line too long for the sidebar wraps in two even halves,
  a size never apart from its unit. The free is what files may
  have: the handheld keeps 100 MB for saves, states and the databases
  (`HARE_RESERVE`). A batch that does not fit is asked about before a byte
  goes: "Not enough room on the card" and what it needs against what is free,
  with "Send the 9 that fit" (the files that fit, in their order) or Cancel;
  with none that fits, a note and OK. A batch is added up against the room
  of the card it goes to, less what waits to go to that card.
- **Settings** *(pick: "A page")*: a page in the main area, opened from the
  sidebar's foot (a phone's **⋯**) as a folder is, at `#settings`. A
  **surface** panel per thing, 18 x 20 inside, **label** SemiBold headings:
  Update ZyperOS (over the cable only), Box art and album covers (over the
  cable only), SteamGridDB, The card (its room, and Show hidden folders, a
  switch: **track**, **accent** when on, the knob **surface**), and Help (the
  logs). Each shows only where it works here.
- **Update ZyperOS** *(pick: "Download, then drop")*: "ZyperOS 0.4.1 is out.
  You have 0.4.0." in **text-soft** ("The handheld's system is 0.4.0." when
  only the system is behind its folder), then two numbered steps (30 circles in
  **raised**, the done one **accent**): download the update's files from
  GitHub, a button for each file, its name on it (GitHub is another site, so
  a browser opens its links as pages, and links clicked for the person at
  once cancel one another: one click a file, as on GitHub's release page);
  drop them on a dashed **edge** zone, or choose them, the
  names it waits for ticked in **accent-ink** as they come. Then one bar
  with what is left and the time, the handheld's own count while it checks
  and installs, and "Restart the handheld". An image with no release key
  says updates through the computer are off, and why, in a **ground** box.
  docs/updates.md says how it works.
- **Menus**: one per row's **⋯**, a right-click, and the narrow **⋯**: a
  **surface** pop-up with the **panel** lift beside what opened it on a wide
  screen, a sheet from the bottom over **scrim.menu** on a narrow one. They
  open in **move** and close in **exit**. Delete is in **warning**, ringed
  rather than filled under the pointer, and always asks first.
- **Dialogs** (rename, new folder, a delete's question): a **panel** over
  **scrim.menu**, centered on a wide screen and a sheet on a narrow one; the
  yes is the **accent** button, or a **warning** one for a delete.
- **Toasts**: **raised**, in **quick**, held **hold-short** or **hold-long**
  by length, a failure in **warning** on **surface**.
- **The SteamGridDB key**: in Settings, one line saying what is known about
  it ("Key ••••1a2b. It works.", not checked yet, refused, checking) over
  "Add a key" or "Change key" and Remove. Add opens the dialog with a field
  to paste into; Remove asks first, as a delete does.
- Lime is a fill only for the open folder, a focused row or item, and the
  one button that matters (Upload, the yes); as a mark it is **accent-ink**:
  a progress bar, a field's focus, the frame while a file is dragged over.

- **Moving** (2026-11-13: files dragged around to organize
  them): a row dragged onto a folder's row, or onto a crumb of a
  folder above, moves there on the card (`/api/move`). A mouse lifts it once
  it has gone 6 px; a finger once held still 450 ms, so a swipe still
  scrolls. What is lifted fades to 45% and a chip in **accent** with
  **on-accent** words follows the pointer: its name, or "3 items"; a row or
  crumb that takes it wears the drop's **raised** fill and **accent-ink**
  ring, as a file dropped from the computer does. **Select** in a row's ⋯,
  or Shift, Ctrl or Cmd with a press, picks rows (a **raised** fill and an
  **accent-ink** bar at the left), and one of them dragged takes the others.
  A loose `.cue`, `.gdi`, `.toc` or `.m3u` takes the files it names beside
  it, and the files kept by its stem (src/sheet.h); a folder goes whole. A
  move stays in its card folder (ROMs, Music...), and a folder moves only
  where a delete would take it whole (xfer_delete_rule): a console's own
  folder, or one in BIOS or Saves, stays where the shelf and the cores look.
  A name already in the folder refuses the whole move, and the toast says
  which ("Contra.nes is already in Hacks").
- **A console's own folder** (1.0.6 rc.3: console folders do not move on
  the File Transfer page): one at the top of ROMs or Save
  States named as a system is (systems.cfg, xfer_console; the listing says
  `"console":true`) is never moved, renamed or deleted from the page,
  empty or not. Its ⋯ holds Open and, under a rule, one line in **meta**
  **text-dim**: "Console folders stay where they are, so ZyperOS can find
  their games." (web.console.kept). A drag lifts nothing and a pick, Shift,
  Ctrl or Cmd with a press, or a finger held still picks nothing: the toast
  says the same line. Select all and Ctrl or Cmd+A leave it out. The device
  refuses the three itself (a delete's rule is **no** for it, and a rename
  asks that rule too), so an old page or a script cannot. Everything in it
  still moves, renames and deletes, a person's own folders of games too;
  a folder at the top of ROMs that is no system's keeps its old rules.
- **Picking several** (1.0.6, Discord: "tick several ROMs and move them to
  another folder"): once a row is picked - **Select**, Ctrl or Cmd with a
  press, or a finger held still for the lift's 450 ms and let go where it is -
  the list is picking. A press on any row picks or unpicks it (Shift with a
  press, the rows from the last one picked); a folder does not open. Each
  row's ⋯ and › give way to a tick: a ring of **edge**, filled **accent** with
  an **on-accent** check when picked. A bar on the **surface** with the small
  lift is held to the foot of the window under the list (on a phone, fixed
  where Upload is, which goes, in two lines): ✕, "3 selected · 328 KB" (the
  size when only files are picked), Select all (gone once all are), **Move
  to folder** in **accent** and a bin. Escape or ✕ puts them all down, as
  another folder does; Ctrl or Cmd+A picks every row and Delete asks about
  the picks. **Delete** asks once, with what the folders among them hold
  (each counted by `/api/count`, the one-row rules: a folder that may not go
  whole stops it, with why).
- **Move to folder** (the bar, and a row's ⋯ for one): a dialog of one height
  (600 px, 82% of a phone's height as a sheet) whatever it holds, so it does
  not jump as folders are walked: the heading ("Move 3 items to"), crumbs,
  the folders of the place shown as rows with their pixel art and ›, a note,
  and New folder, Cancel and the yes, which names where ("Move to Game
  Boy"). It opens at the folder above theirs, scrolled to their own, which
  says "current folder"; ROMs itself, the folder they are in and any folder
  inside one being moved are no place to go: the yes is off and the note
  says why. A folder being moved is dimmed and cannot be walked into. New
  folder asks for a name, makes it there and opens it. The moves are
  `/api/move` one by one, as a drag's. After a move (a drag's too) the picks
  go down and a toast says what went where ("Moved 3 items to Game Boy",
  "Moved Contra.nes to Hacks") with **Undo** at its end (**text**, bold
  and underlined: **accent-ink** misses 4.5:1 on **raised** in Beard),
  held three times **hold-long** and not while the pointer is on it; Undo
  moves each back to the folder it came from (a disc set's folder and a
  `.cue` with its tracks go back as they went) and says "Moved back.". A
  move that was refused says why instead, with no Undo. No copy: a copy is a second full copy
  on the same card, and the page's server runs in the launcher's loop, so a
  disc image would hold File Transfer for minutes.

### 11.16 Hotspot screen
Wi-Fi File Transfer when the handheld is its own network (src/hotspot.h): a
screen of its own on the **ground**, not a panel over the shelf. It opens and
closes as a panel does (8.2), the whole screen being the panel: from 96% and
clear to full over the dimmed shelf in **move**, back in **exit**. Everything
starts 48 from the left (6 grid steps). The title, **title** **text**, on the
line at 56; under it at 136 the one instruction, "Scan to join. The page opens
on your phone.", **meta** **text-dim**. From 208 down the left, the QR code
that joins the network; 64 to its right a column of three entries 120 apart
from 216 - Network, Password and PIN - each a **meta** **text-dim** name over
its value in **menu** **text** (the PIN in **title**), digits tabular. Under
the column at 584 and 632, two **meta** lines, the name **text-soft** and the
value right-aligned **text-dim** at 976: Phones (`waiting`, `1 joined`) and
Now, the transfer's news, which scrolls when it is too wide (principle 8).
The key legend "B: Close" is centered at the foot (11.4), at a page's foot
height (720, DS_FOOT_Y, every screen's foot; 718 until 2026-11-14, 704
until one foot, 1.0.6), "B: keep going or stop" while files move (11.23). No status corner, no Zyper. src/hotpanel.c draws it; tools/qr-check.c reads its code back.

- **The code.** One module is 12 units, half again the grid step, so the
  code is 444 units with its quiet zone of four modules: 5.5 cm on the Pixel
  2, read from arm's length. On the panel that is 7.5 pixels a module, so
  every other module's edge falls between two pixels; zbarimg reads a shot
  scaled to 640x480. Ink (**ink**) on a tile of Beard's **surface** in both
  themes, since a phone's camera reads dark on light, with **radius.row**
  corners and the 3-unit **edge** frame. The text is the camera's Wi-Fi form,
  `WIFI:T:WPA;S:<name>;P:<password>;;`; at level M it is version 3 (29
  modules).
- **The radio** is whatever the handheld's Wi-Fi is: a Pixel 2's USB
  adapter, or the Brick's XR829 on its board (from 1.1.1). The supplicant
  stops for the screen's time, and the platform has the radio on with no
  supplicant (`plat_wifi_radio_on`, never waited on): on the Pixel 2 the
  adapter's wlan0 stays as it was, on the Brick the chip comes on again by
  plastron's `init.d/wpa_supplicant radio` (Wi-Fi Off takes its driver
  out) and goes off after hostapd, before the Wi-Fi comes back, so it starts
  again in station mode. The XR829's driver has an access point: its wiphy lists AP,
  its own mac80211 gives cfg80211 start_ap and the stations, and its
  firmware a start in AP mode (the kernel's drivers/net/wireless/xr829).
- **The network** is `ZyperOS-` and the last two bytes of the radio's
  address in capitals: one handheld keeps one name. **The password** is new
  each time the screen opens: two groups of four lowercase letters and digits
  without look-alikes (0 o 1 l i), `q7mx-3kpa`.
- **The phone's sheet.** In a phone's sign-in sheet only, a note sits at the
  top of the transfer page, **surface** over an **edge** line: what the sheet
  cannot do in **text** SemiBold, and the two steps to the real browser in
  **text-soft** with the address in **accent-ink** (res/web/captive.js).

*(My picks in the hotspot lab,
2026-11-05: "A whole screen", the adapter-tagged name, letters and digits, a
note at the top. The Now line is this document's: the screen today says what
the transfer is doing, and the lab's whole screen had room for it.)*

### 11.17 System Update
MENU > System Update, just above About ZyperOS, on a card that has the
update program (docs/updates.md). Its value is the installed version, or the
news: "0.2.0 available", "downloading", "restart to update". The label and the
news share the row (12, Copy), so MENU names it by the glossary's short form
where the whole name leaves no room (*Actualización*, *Mise à jour*), and the
news is short as a value is ("Reiniciar e instalar"); the page keeps the
whole name *(2026-11-30: "0.1.1 disponible" cut the label in five languages;
`menu-update-row` and its `-ready` and `-back` shots hold it)*. The screen is a
full page on **ground** with the wash, as the tutorial's: "System Update" in
**label** **text-soft** centered at y 66; Zyper at rest, 150 tall, centered
on (158, 232); the versions in **title** **text** from x 270 on y 200,
"0.1.0" and "0.2.0" with a drawn arrow between them in **text-dim** (the
faces have no U+2192), or the installed version alone; under them at y 270
one line in **meta** **text-dim** (what downloads and the whole folder, "Up
to date · checked 9:41", "Looking for updates…"), **warning** when it says
something went wrong. Then What's New: the release notes' points whole, in
**meta**, filled a word at a time onto lines of 804 from x 130 (a point's
lead, its words before the first ": ", in **text**, the rest in
**text-soft**), a **text-dim** dot at each point's first line, from y 348
(362 under a two-line line) every 42, 14 more between points, down to y 548
over a bar or a line, 640 when there is none; up and down scroll it a line
at a time, and a small **text-dim** triangle at the right says there is
more above or below. *(2026-11-11: the first release's points were cut at
two lines, and at 110 characters by the release tool.)* While it works, one bar from
x 90 to 934 at y 572, 18 tall, round, **track** with **accent-ink** over it,
and its two words under it at y 626 in **meta** **text-dim** ("Downloading"
and "6.1 of 14 MB"); when there is no bar, one centered **meta** line at
y 600 in its place ("Or it goes in at the next start.", "Use the ZyperOS
Installer."). A problem (the download did not finish, the battery is low, the
card is full, a version did not start) is said in full where What's New goes,
which steps aside: **menu** **text**, up to three balanced lines from y 348
every 52, with an 8-wide **warning** bar at their left; the line under the
versions stays short ("Back on 0.1.0"). *(2026-11-05: the error was
hard to read as a cut **meta** line in **warning**.)* A card too full says what the update needs free and what the card has ("The card needs 410 MB free for the
update and has 230 MB."), and A is **Check Again**, which runs the download again: the program measures
again, and goes on if the update fits now *(2026-11-22: say how much it needs, and offer
Check Again)*. The buttons at the foot, centered on y 714: 11.9's glyph at 48
and its word in **meta** **text-soft**, 40 between pairs. A is the page's
action (Download, Continue, Restart Now, Look Again, Try Again), B is Back
("Continue in background" while it works; "Later" when it is ready), Y is "Roll
Back to 0.0.9" when the image allows one, and **Cancel** while it downloads
or checks its files *(2026-12-12)*: the download stops, what it fetched is
removed, nothing is staged, and the page is the one before it, with Download.
Cancel is not on the page once the update is ready or a system is being
installed. It is the Scraper's Stop on this page (11.19). Opened with a network and no look
in the last ten minutes, it looks at once. It also looks each time Wi-Fi
connects and once a day, and a release it finds is said once, by Zyper's
bubble on the shelf (11.23's, "ZyperOS 1.0.4 is ready to download" over
"Open MENU > System Update.", the lines balanced onto two each (the
second onto three for the last start's restart, 11.70), no
thermometer) or as a notice over a game. A download goes on behind every
screen and game: the corner shows it (11.12, an arrow into a tray in File
Transfer's ring, swept as far as the download), Auto Off waits for it, and
when it is in, Zyper says "ready to install" the same way. One cut short (Wi-Fi
gone, the handheld off) goes on by itself from where it stopped once
Wi-Fi is back, and the page says so: "It goes on from where it stopped
when Wi-Fi is back." Every state's words are
in tools/sysupdate-check.c. *(My picks in the update lab, 2026-11-05:
its own row, the full page, once a day on Wi-Fi.)*

**Over Flash Drive** *(2026-12-09)*. ZyperOS Installer can put an update in
`.userdata/<device>/update/drive/` while the card is the computer's
(docs/updates.md, "Over Flash Drive"). After the eject the launcher looks
there at once, with no network, and Zyper says it once, as for Wi-Fi: "ZyperOS
1.2.0 is on the card". The page reads as over Wi-Fi with
three changes: A is **Install** where it would be Download (nothing comes
from the network), the line under the versions says the size "From the
computer · 300 MB", and the bar's word is "Installing"; then A **Restart
Now** as always. The folder works as a network does for the page: no Wi-Fi
is needed for Install, Continue or Look for Updates while it is there. A
folder the update program refused (a file changed on the computer) is gone
at once, and the page says it one time: "The update from the computer was
not installed" under the versions, and as a problem in What's New's place
"Its files did not pass the checks, so they were removed. Copy them again
with the ZyperOS Installer." MENU's value is "Installing" while it runs.

**Update Channel** *(My call, 2026-11-30, asked for on the
Discord: "like if I want the latest stable or this nightly version")*. A
MENU row in System right under System Update, and only with it (a card with
the update program): **Update Channel**, its value **Stable**, as it ships,
or **Test**. It is a switch as USB Accessories is: Left, Right and A turn it
over, with the ring's sound. Going to Test asks first, a question with two
answers (11.3, `CQ_UPDATE_TEST`): the heading **Switch to Test**, "System
Update will also offer test builds, the release candidates for testers. They
may have bugs, and your logs help fix them. You can go back to Stable at any
time.", **Cancel** on the left with the cursor on it and B's glyph, and
**Switch to Test**, not in **warning** (nothing is lost: Stable comes back
with one press). Only Switch to Test changes the setting; Cancel, B, MENU
and POWER keep Stable. Back to Stable asks nothing. The setting is the
device's `update_channel` (`stable` or `test`), which an update keeps, and a
change looks again at once on the new channel. On Test, System Update offers
the newer of the newest release candidate and the newest stable release
(docs/updates.md, "Channels"); the page draws as on Stable, the candidate's
version in **title** as any version, and while nothing else stands where
the bar goes it says "Test channel: test builds are offered too." there.
On Stable with a test build installed, nothing steps back: the page is up
to date and says where the bar goes "1.1.1-rc.7 is a test build. Stable
updates come again with the first stable release newer than it." About
ZyperOS's first page has an **Update Channel** row, **Test**, while it is
Test (as Developer Mode has its own), and none on Stable. A row on the
page itself was not used: the page is a full page with no rows and no
cursor, and its foot has A, B and Y already; the switch is MENU's, where
every setting is.

### 11.18 Computer Connected
The question the shelf asks when a computer is plugged into the Pixel 2,
whose USB port only charges until then (src/usblink.h). Plugged in with a
menu open, the menus close back to the shelf, which asks at once
(usblink_wants_ask, 2026-11-12: the question had waited, unseen, for the
menu to be closed by hand); over a game's or a port's menu nothing closes,
and the shelf asks once the game is left. Three tiles side by
side on a panel (11.3's slab, **elevation.panel**, over **scrim.menu**),
heading **Computer Connected** in **label** **text-soft** over an **edge**
rule. Each tile is **raised**, **radius.card**, 272 x 232, 24 apart: its
mark (a bolt, a folder with an arrow up out of it, a terminal's prompt),
72 across, and its name in **menu** on two lines, in **text-soft**; the
focused tile is the **accent** fill with both in **on-accent**. The key
button hints (11.4) "< > Move   A Choose   B Charge Only" are under the
tiles in **meta** **text-dim**. The tiles are **Charge Only**, **File
Transfer** and, on a development image, **Developer (SSH)**; it starts on
Charge Only, so a quick A keeps the port charging. B, MENU, or the cable
coming out mean Charge Only. Asked once per plug, over the shelf when it
is lit, never over a game; a wall charger is never asked. Where usbrole
says which host configured the gadget (fed=, src/usbpower.h), asked once a
computer has, and never for another ZyperOS handheld that powers this one
(the Link Cable's power, its kernel's "Fed by a handheld" configuration,
2026-12-03, #627): its menus stay open. Developer (SSH)
answers with a one-line message (11.8): "Developer link on. Unplug to end
it." Opens and closes as every panel does (8.2). A host shot:
`--shot out.png --usb-ask [N]`, tile N focused. *(My picks in the USB
lab, 2026-11-05: Three tiles, starting on
Charge Only.)*

**Flash Drive** (2026-11-11; each language's everyday word for a USB
stick: "Pen drive", "Clé USB", "USB-Stick", "USBメモリ"), UI_GLYPH_USB.
With it the tiles go two to a row, a grid of TILE_W2 (408) by 164: Charge
Only and File Transfer, then Flash Drive and, on a development image,
Developer (SSH); a last row of one as wide as the grid (a release image's Flash Drive under Charge Only and File Transfer, 2026-11-12). A grid's tile has its mark at
54 and its name on one line at 110 (its two lines joined, with no space
after a hyphen), in **meta** where **menu** does not fit. Up and down move
between the rows. It starts on Charge Only, the safe answer. Chosen, ZyperOS
draws three full pages for plastron's usbdrive, which has no words or theme
of its own, saves them in /tmp and leaves. Each page is the empty home's
top (11.19): Zyper (124) at (123, 168) beside the heading in **title**
**text** at x 208 (two balanced lines when one is too long). "Connected as
a flash drive" has two **raised** tiles side by side under it
(**radius-card**, 472 wide from **inset**, y 256, 280 tall), one for each
way (2026-11-11, my pick): **Download**, to the card (the computer writes), an arrow down
into a tray (UI_GLYPH_TO_CARD, System Update's corner mark's family), and
**Upload**, from the card (it reads), an arrow up out of a tray
(UI_GLYPH_FROM_CARD). Each language's everyday words for them ("Réception" and
"Envoi" in French, "Descarga" and "Subida" in Spanish).
In each, the mark (56) and its name in **menu** **text** at the top, the
speed big in **title** **text**, and the total since the start under it in
**meta** **text-soft**. A way that moved in the last 2 s has its mark in
**accent-ink**; an idle one's is **text-dim** and its speed reads 0 MB/s.
No status row: the two tiles say it. Under them "Eject it on the computer
to finish." in **meta** **text-soft**, and a line under it, quieter, in
**meta** **text-dim**: "To update, open ZyperOS Installer on the computer."
(up to two balanced lines; the installer's Update over Flash Drive,
docs/updates.md), the page's news step (48) under the eject line, as File
Transfer's rest under its news: a blank **meta** row there left room above
the keys for one line, and six of the eight languages take two *(2026-12-09: back with the update mode in the same
release)*. At the foot two hints, the
shelves' foot's size (11.9), centered as a pair: B "Eject" and POWER "Stop
and power off". B ejects from the handheld (the medium taken away, so the
computer lets go of it, then back as after the computer's eject); if the
computer wrote in the last 5 s, or more than 1 MB of its writes is not on
the card yet, or usbdrive cannot read the gadget's counters at all, it asks
first, on a page of the same make:
"Eject anyway?" over "The computer may still be copying to the card." in
the wide tile, A "Eject" and B "Keep" at the foot. Ejecting on the computer
stays the way the eject line names. FUNCTION and volume step the
brightness on its usual rungs, and the brightness bar (11.6) shows at the
top as everywhere, pre-drawn at every rung by the launcher on the ground
it sits on (bright.raw), up for 1.5 s; the rung is kept as the launcher
keeps its own. "One moment / The
card is getting ready." (both ways) and "The card is busy / It stays on the
handheld. Try again in a moment." (fail closed: never exported while
mounted or held) have their words in one tile the width of both, in
**menu** **text-soft**. The tiles are live: ZyperOS also leaves an atlas,
each token of a number in the speeds' face and in the totals' (a digit in a
cell as wide as the widest digit, so a number does not shift as it counts),
the language's decimal mark and units ("1,24 Go"), "/s", and each way's
mark moving and idle, on the tiles' color, with where they and the six
slots are; usbdrive reads, once a second, the bytes the gadget itself
served (the f_mass_storage thread's /proc io counters: the card's /sys stat
counted a write only when the page cache reached the card, up to 30 s
late, 2026-11-12) and draws only a tile that changed, so an idle drive costs nothing (plastron's
package/usbdrive/src/atlas.h and drivestat.h; the atlas is read as
untrusted). Speeds 1000-based, one decimal in MB/s (999.9 MB/s at most),
totals with two in GB (999.99 GB); never a time left, as the handheld sees
blocks, not files. Every slot edge is a multiple of 8 so it lands on a
pixel of the saved 640 x 480. File Transfer's news (11.35) is this page too, the
tiles drawn by the same code, with what File Transfer knows that Flash Drive
does not: the file's name and the upload's bar. Without the atlas the page shows as drawn,
both ways idle. Host shots: `--usb-ask N [plain] drive`, `--usb-drive N
[in|out|both|wide]` (a copy each way, both, the widest numbers), and
`--usb-drive 3` for the question, `--usb-drive 0 bright` with the bar,
and `--usb-drive 4` for the atlas, which prints where everything is.

**Two drives** (a handheld with a second card slot; the second card lab,
2026-12-10, my pick "Both, as two drives"). With a second card in that
cardslot can lend (ready, ejected, or one the handheld cannot read, which
the computer may still read or format), Flash Drive gives the computer both
cards at once as two drives, two LUNs of the drive's one function: the
system card's games partition, ZYPEROS, and the second card's partition (the
whole card when the handheld found none on it), each with its own inquiry,
"ZyperOS Games partition" and "ZyperOS Second card", so ZyperOS Installer
refuses both. The page is the same, its tiles counting both drives' bytes,
with one line more: under the tiles "The computer sees two drives: ZYPEROS
and GAMES." in **meta** **text-soft**, the second name the card's own label,
"the second card" with none; on two balanced lines centered on the news line
where one is too wide. The eject line goes over the keys in **meta**
**text-dim**, or a step under the news where the news takes two lines. It
ends once the computer has ejected both drives (a Mac ejects them one at a
time, and the page waits for the second), on B (both drives' media taken
away at once), at the cable's end or on POWER; then the card goes back to
cardslot, which reads it again, checks it if the computer left it dirty,
and mounts it. ZyperOS saves this page beside the page for one drive
(connected2.raw), and usbdrive shows it only once cardslot lent it the
card: a card it will not lend (a program still had a file open on it, it is
being checked, it was pulled out) leaves the page and the drive for one.
With no second card, everything is as before. Host shots: `--usb-drive 0
two` as the R36S (`--device r36s`), with a stand-in state file
(ZYPEROS_CARDSLOT_STATE): a card with a label, and one with none.

**On a port that is a host from the start** (src/usbport.h: the R36S's,
2026-12-04) no plug asks Computer Connected, and MENU's row cannot ask
first (below): nothing sees a computer on the port before File Transfer
holds it. So a free port is the cable's only while Wi-Fi has no network:
with Wi-Fi of the board's own beside the port (the R36 Ultra's RK915) and a
network, MENU's row is **Wi-Fi File Transfer** (`usbport_cable_first`); a
port File Transfer holds stays the cable's. File Transfer over the cable does: once the computer has
configured the link, the moment ZyperOS knows a computer is there, it asks
**the same question as MENU's row** (below: the panel, its rows, its
marks, the cursor on Web Portal) in its way in's place (11.35), until
someone comes in (a browser's PIN or SSH, which the drive would cut off;
`usbport_xfer_ask`). Web Portal brings the way in back, and it is not asked
again while that File Transfer is open; B or MENU close File Transfer, as on
the way in. Asked each time File Transfer opens; the link going before an
answer takes it down, and its return asks again. With no computer on the
link it is not asked: the drive would wait for one in vain. *(2026-12-10:
the question in place of a Y "Flash Drive" key, so the R36S offers Web
Portal and Flash Drive as every other handheld does.)* Flash Drive chosen,
the same pages as the tile's are saved and ZyperOS leaves; File Transfer's
close lets its link go and then, in place of letting the port go, hands its
hold to launch.sh (`usbport_hand_over`: usbrole's request written again
with launch.sh's id), and launch.sh becomes usbdrive in the same process,
so usbrole keeps the port a device all the way. usbdrive writes the request
again with its own id and lets it go once its drive is unbound, as File
Transfer's close does: then the port is a host again, its 5 V on, and
ZyperOS starts where it was. Such a port reads no power coming in, and while
it is a device its controller's B session is the driver's override (dwc2's
role switch), so a cable pulled out never ends the session: the gadget
controller's state stays "configured". A pull leaves the bus idle, and 3 ms
later the controller suspends the gadget, whose "suspended" (gadget.N under
the controller's device) turns 1 and stays 1 until a bus reset or an unbind.
usbdrive ends the drive at that look, once the computer has had the bus
awake (package/usbdrive's drive.h, `drv_wait_bus`; hostport.h): no timer. A
computer that goes to sleep suspends the bus too, and the card comes back to
the handheld then as well. The image says it has this usbdrive (`has
usbdrive-hold` in /etc/zyperos/system): with an image from before it, whose
usbdrive has another handheld's facts, it is never asked. Host shots: MENU's
(`--usb-mode 0` and `1`), the same panel; `make check-usbmode` walks it as
the R36S.

**MENU > USB File Transfer asks first** (2026-12-09) where Flash Drive can
take the card from there: a port that is a device first (not the R36S's,
whose File Transfer asks, above), a computer on the cable (`usbpeer`, never
a charger or a phone), usbdrive in the image, and File Transfer not already
on behind the shelf (`usbport_drive_ask`, src/usb_mode_screen.c). Anywhere
else the row opens File Transfer at once, as it always did. A closes the
menu, and the question is up over the shelf, as What did you plug in?
(11.36) is: a list panel headed with the row's name, two rows, each with
its mark, its name in **menu** and a small line under it in **meta**:
**Web Portal**, a globe (UI_GLYPH_GLOBE), "files in a browser, with the
PIN", and **Flash Drive**, the tile's USB mark and word, "the card as a
flash drive". It starts on Web Portal, so A, A is the page as before and
the card never leaves on one quick press; Up and Down move round. Web
Portal opens File Transfer; Flash Drive is the tile's (`usb_drive`, which
ends File Transfer first). B, MENU, or the computer going close it back to
the shelf with nothing opened. Asked on every press of the row, nothing
remembered. Host shots: `--usb-mode 0` and `--usb-mode 1`. *(My picks in
the USB mode lab, 2026-12-08: Web Portal and Flash Drive, the portal with
ZyperOS's globe, starting on Web Portal, B back to the shelf, asked every
time.)*

MENU > **Developer Mode** (on or off, between Show Tutorial and System
Update) is a development image's only: on, the link is always up and nothing
is asked.

On a release image, the row opens **Developer (SSH)**, a menu panel (11.3):
two switches, **SSH over Wi-Fi** (Off as it ships) and **Developer Mode**
(On), each turned over by A, Left or Right; a rule; then up to three
full-width **text-dim** lines, left-aligned: what to type (`ssh root@<address>`,
the address first as Wi-Fi File Transfer has it, then over Wi-Fi
`ssh root@zyperos.local`, or on the cable "Password: x7k4mq2d"), the keys
SSH takes, the Developer folder's and ssh-copy-id's alike ("1 key on the
card"; with none, where one goes: "No key in the Developer folder"), and,
only while nothing listens, why ("SSH not with Wi-Fi", "SSH needs a key",
"SSH locked"); then "A Change  B Close". The cursor rests on SSH over Wi-Fi
and Developer Mode is under it, since turning it off is not one press to
undo (the hold on About); off, the page closes back to MENU. SSH over Wi-Fi
turned on says once, as a message with "B Close", that over Wi-Fi only a key
signs in, never the password, and how the first key gets on. Turning
Developer Mode off turns it off too. *(My pick, 2026-11-15: the switch on
the page, not in MENU.)*

The same tiles ask File Transfer's questions while files move (11.23), with
a **meta** **text-dim** line under the rule saying what moves and a **meta**
**text-soft** line under the tiles saying what the focused one does.

### 11.19 The empty home
The home when the card has no games (MP4 alone included), under the home's
own header (11.12) and with its MENU and SELECT hints in the foot
(src/emptyhome.h). Zyper, 124 tall, at the left of **No games yet** in
**title**, and under it "Add them from a computer or a phone." in **support**
**text-soft**: where a page has them (the page frame, section 15; Zyper at
168, the heading at 150 and its line at 208, the cards from 256, since
2026-11-14). Then the two ways as cards side by side, **raised**,
**radius.card**, 476 x 368, from the screen's **inset** (24) with 24 between:
each has its mark (the USB trident, or three arcs and a dot for Wi-Fi), 56
across in **accent-ink**, and its button at the right (A for **USB File
Transfer**, Y for **Wi-Fi File Transfer**, 48, on-accent style); the way's
name in **game-title**; and its three steps in **support**, numbered in
**text-dim**. "BIOS files go in Bios/ on the card." is under the cards in
**support** **text-dim**. One press of the button opens that way's transfer
screen (11.15).

It follows the port, live: on the Pixel 2 the cable and the USB Wi-Fi adapter
share it, so the way that cannot start now has its name, mark and steps in
**text-dim**, its button plain, and one line at the card's foot saying why in
**text-soft** ("Unplug the Wi-Fi adapter." / "Plug in the Wi-Fi adapter
first."); its button plays **deny**. The Brick's words are its own (a cable
that links when a computer is on it, Wi-Fi built in). Nothing on it moves by
itself.

When games arrive (the transfer screen closes and rescans, or Roms/ changes
by any other way, which it looks at every two seconds), the home becomes
Spotlight, Gallery or Grid, and Zyper cheers once over it: the home fades toward
the **ground** (65%) on **move**, Zyper hops and pants (8.3) at the middle,
the tutorial's lime check pops on **zyper-pop**, his bubble says "12
games!", and with the **reward** sound it holds **tour-reward** and leaves
on **fade-out**. Any button ends it early. Host shots: `--ways
usb|wifi|both|none[,brick]` on a card with no games, and `--cheer MS` over a
home. *(My picks in the empty home lab,
2026-11-06: Two cards, with the USB
trident; Follow the port; Zyper cheers first.)*

---

### 11.19 Scraper and video snaps
MENU > Downloads' Covers, Videos and Names and Details rows (11.53; MENU >
**Scraper** until the Downloads row took its place) open a page in the Flash
Drive pages' look (11.18):
Zyper and the heading at the top, the keys at the foot. A console's own
**Box Art** opens the same page for that console alone. MENU's Scraper row
still says what is missing (the count, "complete", "needs Wi-Fi"), counted
as the page closes. The page says four things before anything runs: what a
run will get, for which systems, which games get videos, and their room.

Its frame is Flash Drive's page's, the page frame of `src/ds/page.h`
(section 15): the sides at **DS_INSET** (24 and 1000), the heading at 168,
or at 150 with a second line in **meta** **text-soft** at 208
(DS_HEAD_SUB), what the page holds from 256 (DS_PAGE_BODY_Y), one line over
the keys at 648 (its box DS_PAGE_LINE_OVER over theirs), and the keys on every
screen's foot, 720. Every state keeps to it, the
Systems grid's focus ring and the run's lit cover inside the sides
(2026-11-14, on the Pixel 2: Systems did not keep to the window's
padding, and the whole interface's margins and spacing were reviewed).

A size is either still to fetch, "+525 MB" on a tile and "525 MB to fetch"
in words, or on the card, "525 MB on the card"; the plan adds up its two
tiles' figures in its line, Systems' line is the focus's own share, and
Videos for's choices add up the systems with videos on, which the line
under its heading says ("For 3 systems with videos on"). A video's size and
a cover's are the card's own average once it has five (24 covers a system
sampled), else 2.5 MB and 0.25 MB. (2026-11-14: the videos pop-up
said 1.9 GB for all games, and the collapsed line 883 MB for the videos:
the popup added up every system with videos on and Systems' line
was the focus's alone, with its videos on the card added in.)

- **The plan**, the page as it opens: each system's icon (nine at most, or
  eight and "+N") over two marks, a cover and a video, lit when the system
  gets them; then two **raised** tiles, **Covers** (the covers a run will
  look for, "on 7 systems") and **Videos** (the videos it will get, "+525
  MB" on the number's row, "on 3 systems", "all off" or "needs
  ScreenScraper"), each tile with what it adds to the card on its number's
  row; the heading's second line is about how long the run takes beside a
  clock ("about 35 min"), or "needs Wi-Fi"; the line over the keys the room,
  "656 MB to fetch · 11.2 GB free", in **warning** when the run would leave
  less than 200 MB free, and then A does not start it and says "Not
  enough room on the card". A fetches, Y opens Systems, START Settings, B
  closes. From a console's Box Art there is no Y.
- **Systems**: a tile a system, three by three, the rows following the
  focus, each with the system's icon and its two marks. A switches the
  focus's covers, X its videos, Y asks Videos for, B is back on the plan.
  The focus is named under the heading and again over the keys, as marks:
  the covers it misses ("41 missing") and its videos to fetch ("883 MB to
  fetch", "complete", "needs ScreenScraper"), or "off". Three tiles a row
  fill the page between its sides with the focus ring inside them.
  Covers start on and videos off, as a video is ~2.5 MB and one
  ScreenScraper lookup (snaps_covers, snaps_get); a system with no switch of
  its own follows 1.0.4's Fetch with Box Art and console switch, so a card
  that was getting videos still does.
- **Videos for**: tiles over the page, as Computer Connected's (11.18):
  **All Games**, **Favorites**, **Played** (a game with play time), each
  with "210 · 525 MB to fetch" (no-break spaces keep a number with its
  unit), and the systems they add up under the heading.
- **Settings**: a list, as What did you plug in?'s (11.36), of
  **ScreenScraper**, **SteamGridDB** and **Videos**, each with its value
  under it: tiles left "ScreenScraper" no room, 264 wide in **meta** where a
  tile has 248 inside, with "linked as" and the account under it. Up and
  Down move. A source opens its page: what it is linked as and a dead Status row,
  **Unlink** (which asks first, 11.8's question), and two notes under a
  rule on where an account or a key comes from; SteamGridDB's tile says
  "key refused" when it is. libretro needs nothing and has no tile.
  **Names and Details** (1.0.6) is the fourth row, the open book its mark,
  `on` or `off` under it: a choice of two, so A switches it where it is and
  the list stays open. Off, a run asks no names for covered games with none
  (artscrape.c, art_names) and fetches only what is missing; on, the plan's
  line over the keys starts with the names a run will look up ("199 names"),
  the book its mark, before the room.
- **The run**: the game it is asking about is the heading, cut to the
  screen; under it its system's icon, the mark of the source being asked
  (a cloud for ScreenScraper, a book for libretro, a grid for SteamGridDB),
  a bar and "31 / 142": games LOOKED AT, which moves with every game. Each
  cover found lands big at the left over 520 ms while the six before it
  move one place along, three by two, each with its source's mark and a
  play mark when a video came with it; the pictures are decoded off the
  frame (mediatex). The covers and videos found, and the time left beside
  a clock, over the keys, as marks. B is **Continue in background**
  (System Update's words, 11.17): the page closes and the run goes on
  behind the screens (below); Y stops. The time left is the part it
  is in at its own pace once it has one (six games and 15 s), else 2 s a
  ScreenScraper lookup, 1 s a libretro try and 2 s a video's download, and
  in the covers part the details part's games after it, counted as
  details_count picks them. The newest lands in a 360 square at the page's
  left side, the six before it in 168 squares to its right side. The card
  is looked at every 2 s: under 100 MB free, the run stops and done says
  "Not enough room on the card" (the downloads' queue's rule, DLQ_FLOOR,
  for every run).
- **Done**: "All done", the covers found as a wall (fourteen at most), the
  counts as marks (covers, videos, missing) and the room said plainly
  ("Videos: 3 systems, 525 MB on the card", or "Videos: needs
  ScreenScraper"); A runs again, B closes. A problem that ended the run is
  the heading's second line, in at most 25 characters.

**Behind the screens** (src/dlq.h; my pick in the downloads lab,
2026-11-19: continue in the background, wait in a game). A run is a lane of
the downloads' queue, not its page's: it has a network slot of its own, so
it asks its servers beside the achievements download's run and beside every
screen's request (a game's Cover and Video page, an account's answer), and
it is stepped from behind every screen - as one draws (tick_theme, not while
a button is held, so a held direction scrolls without paying for a step)
and while one rests (the input wait, cut to 16 ms while a run goes). The
status corner shows it (11.12's download mark, swept as far as the runs
have got), MENU closes over it as over anything, and Auto Off waits for it
(11.38). While a game runs it waits, nothing of the game's frame spent on
it, and goes on when the game is over. POWER stops it, as everything; the
next run starts from what is missing. Opening the page again shows the run
where it is, or, when it ended while the page was closed, Done as it ended;
a run that ended behind the screens leaves its names, covers and snaps to
the shelf's next pass (scraper_after_run), as the page's close does.

A run gets covers for every system first, then the details (names, years,
synopses) of games that already have a cover, with a count of their own.
The details went first on each console once and held the count at 0 for
minutes on a card of covers from elsewhere (a player's "hangs" on 1.0.4,
and its logs, 2026-11-13). libretro is asked right after each ScreenScraper
miss, ten misses in a row on a console leave the rest of it to libretro,
and a game ScreenScraper says it does not know is left alone for 30 days
(the ss_miss table). A system with covers off gets no cover pass and no
names, only its videos.

Video Snaps opens a page from Settings: **Play on the Shelf**, **Sound**
(muted, quiet, full), a rule, every console with "on · 212 MB", and
**Delete All**; every switch steps round with Left and Right (9's ring).
Its console switches are the shelf's, which play; the Systems grid's get.
Host shots: `--scraper-page STATE`; tools/scraper-live.py plays the real
loop on the Mac, network and all (ZYPEROS_SCRAPER_TEST).

On the games shelf, after **hold-snap** on a game - the shelf still, lit,
nothing over it - the focused cover turns into its video snap: over
**turn** the cover fades out while the snap shows through a frame that
grows from the cover's rect to the snap's own (4:3, inside the cover's
384 x 328 box), never stretched; the cards either side stay where they
are. It loops. A move takes it away at once, with the card; a menu, the
dark screen or MP4 fade it back over **quick**. It is muted to start.
While it waits, a bar under the focused cover says the snap is coming: the
cover's own width, 12 below it, **UI_BAR_H** tall and round-ended, a
**track** that fills with **accent-ink** over **hold-snap**, held full
while the first picture comes, and fading with the cover as it turns.
Highlight's bar gives way to it meanwhile (3.5). Only a game that has a
snap shows it. Host shots: `--snap-wait F`; `games-long-title` and
`games-long-title-wait`, a name that reaches under the cover.
A snap's picture goes to the GPU in a texture never smaller than 640x480,
in its corner when it is smaller, and is drawn from its own rectangle:
the Pixel 2's GPU faulted, and the launcher with it, on narrower ones (a
Nintendo DS game's 320x480, a Game Boy game's, 534x480), 2026-11-09.
Halfway through **hold-snap** the snap is asked for held: MP4 opens it and
puts out its first picture with no clock and no sound, so the cover turns
the frame the bar is full, from the clip's first picture, and its sound
starts then. Not sooner: a shelf being scrolled opens no file.
*(2026-11-07, on the Pixel 2: the video showed half a second after the
bar was full; it loads as the bar fills, about 500 ms after it starts, and
scrolling stays smooth.)*
Every cover whose game has a snap carries a mark at its bottom right, inset
12: an **accent** disc 40 across with the play glyph in **on-accent** (its
triangle's centroid on the disc's middle), 30 and inset 9 on the cards
either side (at the turned corner of a turned cover), fading with the cover
as its snap takes over, and none when Play on the Shelf or the console's
switch is off. The
shelf knows from one listing of the folder's .media, taken when it is first
drawn and again when the folder changes (looked at every 2 s at most). A
Scraper run, from MENU or a console's Box Art, and a game's Cover and
Video page that got or deleted a snap say the card's media changed
(snapshelf_media_changed): the listing is taken again at once, and the
focused game's snap file, worked out when the focus moves, is worked out
again under the same focus, so a snap the run brought for it plays after
the wait as soon as the shelf is back (2026-11-14, on the Pixel 2: a video
downloaded from A4 did not play by itself back on the game list).
*(My picks in the Scraper lab,
2026-11-06: one list, a page per source, a Video Snaps page, the cover
turns wide, sound a setting muted to start, 3 seconds. Later that day, on
the Pixel 2: the bar under the cover, and 1 second.)*
*(2026-11-13, on the panel that came before the page: it stood at 0/523
while the game in the header changed, which was confusing; it said too
much, and its video part looked like an afterthought. My picks over five
rounds of shots: the images coming in, more icons, and nothing crowded or
overflowing in any language or theme, with Zyper on or off.)*

### 11.20 First start
The first start of a freshly written card copies the ZyperOS folder the
system image carries onto it, and the first start of a newer system image
copies that image's: 468 MB, about 54 s on a Pixel 2 (2026-11-06), where the
boot animation's loop played on with nothing said. The loop goes on (Zyper
pants), and once the intro has written the word, under the lockup: one line
in **meta** **text-soft**, centered on x 512 with its baseline at y 706,
"Setting up ZyperOS on this card", or "Updating ZyperOS on this card" after a
system update; under it a **bar** 420 wide at y 728, **track** filling with
**accent-ink** from the left as the copy lands on the card, as the progress
strip of 11.7: lime on Salt & Pepper, the dark green on Beard. In the theme
the boot animation is in (11.21). *(My pick of three,
2026-11-06: the line alone, the line and the bar, or a screen of its own in
the port loading screen's shape.)* tools/genfirststart.py draws the line and
the bar in panel pixels (res/boot/first-start/); plastron's splash lays them
over the loop and fills the bar.

The line is in the card's language (11.30; my pick in the languages
lab, 2026-11-07): res/strings' `boot.setup` and `boot.update`, drawn into a
folder a language beside English's pictures, Chinese in its face, no line
past 64 units inside either edge. plastron's splash takes the language from
the copy's line, which its init ends with the card's `.userdata/<device>/language`
(the launcher's copy of the setting), else from `zylang` on the kernel's line
(11.21), else English: a new card, which has no language yet, says it in
English, and the first start's first step asks.

**Slower than usual** *(2026-11-23: the boot screen says so when a start
takes too long, with something that helps debug it if players ever see it;
my picks in the boot notice lab, 2026-11-24)*.
A start reaches the home in 1.4 to 2 s on a Pixel 2 (its kernel's log, seven
starts) and about 2.2 s on a Brick; one that does not says so, over the
animation, in the theme and the language of the copy's line, in two steps:

- **From 5 s**, the step under way, where the copy's line is (meta
  **text-soft**, baseline 706): "Checking the card · C3", its code after it
  in **text-dim**. The steps are what the start's scripts write as they go
  (datapart and zyperos.init, `/tmp/splash-stage`): C1 the games partition
  mounting ("Opening the card"), C2 a new card's partition made ("Preparing
  the card"), C3 its check after a power-off that was not clean ("Checking
  the card"), U1 System Update's switch ("Switching to the new version"), L1
  ZyperOS starting ("Starting ZyperOS"). The copy (U2) has its own line and
  bar and none of these.
- **From 20 s**, over Zyper: "Taking longer than usual" in **label**
  **text-soft** (baseline 80), and under it in **meta** **text-dim**
  (baseline 136) what to do if it never ends, "Stuck? Hold POWER for 10 s,
  then turn it on." (the tutorial's "Frozen screen? Hold POWER for 10 s." in
  other words). It promises no restart: whether a watchdog will restart a
  start that hangs is not the screen's to say.
- **Arriving**: each line comes in over **quick** on **out**, from nothing;
  the first line and the help coming down 14 as they do, the step in place.
  A step that follows another is simply the next.

*(My pick put the help under the step at the foot. Measured on the frames
and the drawn lines: the animation is from 157 to 658 on every handheld, and a
Chinese or Japanese letter at meta reaches 35 units over its baseline and 11
under, so two lines under the wordmark either touch it or pass the screen's
inset. The help went up under the first line, where there is room for both.)*
The lines are pictures (tools/genbootslow.py: every language, coverage only,
for each handheld's scale; no line past 896 units), laid on the animation's
ground in the theme's ink by plastron's splash (splash/src/slowline.h), where
no frame of the animation reaches. A start on time reads and draws nothing
new.

- **The copy's bar still for a minute** (SLOW_STALL_S, 60 s): its line becomes
  the help, in the line's **text-soft**, and the bar stays. launch.sh is
  copied last, so turning it off there and on again copies again.
- **The tester's view**: SELECT held 2 s on the boot screen shows the
  kernel's latest lines on a dark band from under Zyper (481) to the foot,
  over the wordmark and the step, wrapped at spaces, and under them the
  step, the time and the frames shown, in the splash's ASCII letters at 35
  units on every handheld (each one's glyphs.bin); the first line and the
  help stay. Let go and the screen is as it was, to the pixel.
- **The beat**: every 2 s from the start, a line in the kernel's log,
  "splash: 12.0 s, 663 frames, stage=L1", until ZyperOS draws. After a
  watchdog's restart the console the kernel kept ends with it: a start whose
  splash was still drawing (the chip alive, something stuck) is told from one
  whose whole chip stopped, and a count under 60 a second says it struggled.
- **On the Brick and the Smart Pro** the same, on their boot screen, which is
  Salt & Pepper's whatever the theme (they have its frames only); the panel's
  line (/tmp/splash-say) gives way to the step. Their splash held its last
  frame 15 s at the most; now as long as the start takes, half an hour at
  the most. The R36S's splash is the Pixel 2's, at the same scale.

**Checking the card** *(2026-11-29: my Pixel 2 sat on "Checking the
card · C3" after a crash and I took it for stuck; one player's check of
141,000 files took 237 s)*. The card's check (C3) after a power-off that was
not clean prints nothing as it goes, so its screen shows that it moves, from
the step's 5 s, over Zyper where a slow start's two lines are:

- **The time it has taken**, in **label** **text-soft** (baseline 80):
  "1 min 20 s" ("48 s", "1 h 5 min"), every second. Its digits are each as
  wide as the widest, so the line does not move from side to side.
- **Under it** in **meta** **text-dim** (baseline 136), the time left when
  there is a fair estimate: "About 3 min left", "About 40 s left" (in tens),
  "Almost done" (under 15 s); when there is none, "This can take a few
  minutes on a full card"; and the help ("Stuck? ...") once what the check
  reads has not moved for a minute, as the copy's line becomes it.
- **The bar** under the step, the first start's (420 by 6 at y 728,
  **track**, **accent-ink**), filling as the check reads what the card's
  last check read. With no estimate a quarter of it in accent-ink sweeps
  across and back (**sweep**, 1200 on **turn**). A check that reaches its
  last total and goes on gives the estimate up there and sweeps: the bar
  never sits full, the time left never sits at nothing.
- **Arriving** with the step, over **quick** on **out**, as the slow start's
  lines do; and gone with it when the next step comes.

What is measured is what the check asks to read (rchar, from /proc), which
grows with its time: it reads every folder from the card once, and again
from memory each time two names in a folder share their hash, which on a
folder of thousands of games is nearly all of its time. Measured on a
computer with the handhelds' exfatprogs 1.2.9 (2026-11-29): a folder of
20,000 files read 30 GB in 9.1 s, a quarter, a half and three quarters of
it at a quarter, a half and three quarters of the time; the bytes it read
from the disk came early (83% at half time) and say little. The same files
in 20 folders read 1.5 GB in 0.5 s, and nothing in the filesystem's own
header (its clusters, its FAT, how full it is) tells the two apart, so a
card's first check has no estimate. Each check's total is kept on the card's
boot partition (`zyperos-card-check.txt`), the one place on the card that can
be read before the games partition is checked, for that games partition only
(its serial, which a format gives anew), and is the next check's estimate.
Where the kernel has no rchar (the Brick's and the Smart Pro's), the CPU
time the check has taken stands in, which grows with its time the same way.
The splash's `cardcheck.sh` does the measuring around each device's
datapart, which runs the same check as before.

`check-bootslow` holds all of it on the splash's own code and frames, and
`check-genbootslow` the pictures; `check-cardcheck` the measuring and the
kept total; `build-native/bootslow-check --shots DIR` shoots every handheld,
theme and language, the card's check with an estimate and without. A full
card's check measured on a computer (a 119 GiB exFAT volume, 32 KB clusters,
44,040 files in 163 folders, 60 GB): fsck.exfat -p read 5.0 MB from the
disk in 1,367 reads; the hash lookups, which that count leaves out, are what
make a card with big folders take minutes.

### 11.21 Boot screen theme
The boot animation is in the theme MENU > Appearance chose: Salt & Pepper's
as it was, Zyper on his dark ground; Beard's on its ground, the word in the
cap's dark with the Z in accent-ink (the README's light lockup), and Zyper with the
focus-small shadow under him, as the light loading loop has it (10). Auto is
Salt & Pepper in the Night Hours by the clock and its zone, as in the
launcher: its word carries them (`zytheme=auto-1260-420`, 21:00 to 7:00), and
a 1.0.5 launcher's plain `auto` is 19:00 to 7:00 until the launcher writes
the file again. A
card with no choice yet starts in Beard, the launcher's own default. *(
2026-11-06: the boot follows the setting; the Beard version approved from
a mockup.)* The animation plays before the card is mounted, so the choice
travels another way (src/boottheme.h): the launcher keeps it in theme.txt on
the boot partition, boot.scr puts it on the kernel's line, and the splash
reads it there. tools/genboot.py --light draws Beard's frames. The TrimUI
Brick follows it too from 1.1.1 (its own 1024x768 Beard frames,
frames-brick-light.bin); the Smart Pro has Salt & Pepper's only for now and
plays it whatever the choice. The Brick's boot partition stays read-only at
/boot, so the launcher makes it writable for the write, under the same lock
as System Update (src/bootlock.h). The language
travels with it (`zylang=`, 11.20), and a card whose boot.scr is older than
that, which System Update leaves as it was, keeps the language on the card
as well.

The boot screens are at the player's brightness, not the kernel's full light
*(Discord, 2026-11-15: "Update, boot and charging screen brightness. Can
those screens follow the set brightness? Currently they illuminate the whole
room.")*: the boot animation, its first start's and update's lines, and a
charger's start before the charging screen (11.25). The launcher keeps the
backlight's own value at the player's rung (the device's ladder) with the
theme (`zybright=`), and the splash sets it before it lights the panel. On a
card whose boot.scr is older than that, the launcher keeps it on the card as
well (`.userdata/<device>/boot-brightness`), and plastron's init sets it as
soon as the card is mounted, before an update's or a copy's line. Until a
brightness was ever kept (a new card), the panel lights at the kernel's
level, as before; a value of 0, or above the backlight's maximum, is never
taken.

### 11.22 Song pop-up
Zyper saying the menu music's new song on the home and the games shelf
*(2026-11-06: Zyper pops up
with the new song's name whenever the menu music changes)*: whenever a new song starts there - by itself
at the last one's end, by the shuffle, or by **L2**/**R2** - and never over a
menu, a game, a port or MP4, nor when the music is off or quiet, nor for a
song that changed while a menu was open. One track starting over by itself
is not new. **MENU > Menu Music > Song Pop-up** turns it off.

The notice's slab (11.7) with Zyper where an achievement's badge is:
**surface** at 85%, **radius.panel**, its padding the notice's (a third of
the **menu** line at the sides, a sixth above and below), lifted with
**elevation.panel** since it lies over the shelf and not over a game.
Centered, its top at y 96, where a panel's may be, clear of the header and
the volume bar above it, which comes first where the two meet. Zyper at its
left, 64 tall as in the menus, with his **focus-small** shadow on Beard;
beside him where the song is from in **meta** **text-dim** (the album, which
for a soundtrack rip is the game, else the artist, else "Now playing") over
the song in **label** **text** (its title, else the file's name tidied:
src/bgm_tags.h). As wide as its longer line and at most the standard panel's
800; a line wider than that scrolls as a marquee does.

In over **quick** on **out**, sliding down 14 as it fades up (the bar's
motion, 11.6); he hops and pants as each song comes, and breathes and blinks
while it stays. Held **hold-long** after the last change, or until a name
that scrolls has reached its end and rested there, whichever is longer; out
over **fade-out**. A new song while it is up changes the words where it is,
back to full at once if it was fading, with no second slide: songs do not
queue behind one another. No sound of its own; an **L2**/**R2** press plays
**move**, or **deny** with no music to move. It never takes a press. The
library's pop-up (11.79) shares its place, one slab at a time: while a
song's is up it has the place, and the library's comes in again after.

**MP4's track.** While MP4 is heard behind the shelf, **L2**/**R2** move MP4
(11.14), and the same pop-up says MP4's track as the press lands: music and
video the artist (else the album) over the title; a book the book (its
album, else its author) over the file's title, or, in a file with chapters,
the book over the chapter as Now Playing names it ("Chapter 3" for one that
is only a number). It comes up with the file's name, all MP4 knows of a
track it has only just asked for, and while it is up its words follow
MP4's - the tags a moment later, the next chapter, the track after one
that ended - changed in place, with no second hop. R2 on the last track of
a queue that does not go round moves nothing and plays **edge**; the
pop-up still says what plays. It goes when MP4 stops being heard (a
headset's pause), and **Song Pop-up** Off turns it off too. MP4 moving by
itself is not said: the home header already names its song.

### 11.23 Getting hot
The chip's temperature said when the kernel slows it down hard *(
2026-11-06: both built; the picks in the battery and heat lab,
over a game: the notice with a
thermometer)*. The Pixel 2's kernel slows the CPU
and GPU at 70 and 85 C and powers off at 115 C; at 85 C, the second step, a
game gets visibly slower. src/heat.h: read every 5 s from the two thermal
zones, the hotter counting; said after two readings in a row at 85 C or
more; said again only once the chip has been under 80 C since, and never
within 5 minutes of the last time. No sound: the slow-down is nothing the
player did.

On the home and the shelves Zyper says it himself *(My pick, "Zyper's
bubble", with my note: a thermometer in it too)*: 220 tall, his middle at
(200, 632), he comes up from under the bottom edge in **move**, hopping and
panting - a dog cools off that way - and as he lands his bubble comes in
beside him in **quick**, sliding up 6: the tutorial's bubble (11.10),
**text** with **radius.panel** corners and a tail toward him, its top left at
(334, 452), "I'm getting hot!" in **label** over "Slowing down to cool off."
in **meta**, both in **ground**, and at their left a thermometer as tall as
the two lines, its outline in **ground** and its mercury in **warning**.
Held **hold-heat**, then the bubble out over **fade-out** and Zyper down in
**exit**. It takes no press, and it goes with the shelf when another screen
takes the display. Due over a menu, MP4 or the tutorial, it waits for the
home, and goes unsaid if the chip cools under 85 C first. Over a game it is the notice (11.7) with a thermometer in
**warning** where an achievement's badge goes, the lines left-aligned
beside it, held **hold-heat**, ahead of every pop-up waiting (an alert,
src/noticeq.h). Over a port it is the same notice, put up by portkeys where
11.6 says the bar goes, on every handheld with ports. Host shots: `--heatpop MS` (MS ms after he starts up) and
`--notice "Slowing down to cool off." "Getting hot" --notice-heat`.

At 115 C the kernel powers the handheld off in order (/sbin/poweroff): the
system's shutdown ends the launcher and Diatom, Diatom saves the game and its
state as it does for POWER, and the game stays marked so the next start goes
back into it. The chip's own cut, at 120 C, is outside Linux.

### 11.24 A battery too low to start
A start at 2% or less off the charger (BATT_EMPTY_PCT, where a game already
saves and the handheld powers off) used to come up to the home and power off
ten seconds later with nothing said. Now it is the first screen, before a
resume, the tutorial or the home *(My picks in the battery and heat
lab, 2026-11-06: Zyper and two lines, a bar that empties, Charging then the
home)*: on the
ground, Zyper 230 tall, centered at y 226, his head cocked to 18 degrees with
his tongue in, breathing and blinking; the status corner's battery mark,
half again as large and empty in **warning**, before "Battery too low" in
**title** **text**, centered as one row at y 418; "Plug in a charger." in
**label** **text-soft** at y 508; and the first start's bar (11.20), 420 wide
at y 640, **warning** on **track**, emptying from the right over
**hold-low-battery**. Then the send-off from where he stands, the power-off's
last two parts: his head straight as the words fade, and dimmed to the
ground. POWER powers off at once. A charger plugged in meanwhile turns the
mark to charging and the line to "Charging.", Zyper settles, hops and pants,
the bar goes over **fade-out**, and after **hold-short** the start goes on as
it would have. The power-off is decided by a second, fresh reading at the
end of the hold; a battery that reads over the line then goes on to the
home, where the empty battery's own watch goes on. src/lowbatt.h has the
rules; a host shot: `--lowbatt MS [charging|off]`.

The level a start reads is the battery gauge's. On the GKD Pixel 2 it is its
kernel's (plastron's rk817 patches): after 30 minutes or more off, the
battery's voltage at rest, with its current's drop taken out, unless the
counter counts from a full charge and the voltage at rest is over 50%;
otherwise, after less time off and at a charger's start (over 300 mA into the
battery, the charger's own end of a charge), the level kept before the
power-off, or the counter when it rose over it (a charge while off). A sample
under a charger's current reads high (1.0.5: 85% at the power-off, 49% two
hours later), and the counter is not the battery while the handheld is off: it
falls 100 to 160 mA's worth, so in 1.1.1 a few minutes off took a point or two
at each start (100% and then 98% after 10 minutes off). Near full the voltage
is wrong too: the table's 100% (4.333 V) is a fuller charge than the charger's
end, 300 mA at 4.35 V, so a Pixel 2 charged full read 97% after 40 minutes off
(4.299 V at rest), and another 95% after 320 minutes (4.281 V). Rockchip's own
U-Boot and kernel driver keep the level kept over a power-off too
(9-px2-rk817-wear4-kept-level.patch).
The line was 100 mA, and a Pixel 2 whose starts from POWER read +110 mA with
no cable in kept a falling counter at every start: at 93% by its voltage it
read 64%, 38% and 30%, and once 0%, and this screen powered it off *(a
player's logs, 1.0.6, 2026-11-20: "lost 30% in 4 hours" off)*. Near empty the
kernel sets the level from the voltage too (9-px2-rk817-wear2-empty.patch),
and the launcher powers off under the device's empty voltage whatever the
level says (src/battempty.h).

### 11.25 Charging while off
The screen of a handheld that is off and on a charger *(2026-11-06: a
charging screen for a Pixel that is off but charging, with the charging
speed and the time left; my picks in the charging lab,
Zyper asleep over the numbers, the speed
too, lit 10 seconds, hold POWER to start - with my note, to say press and
hold as the unlock screen does - and the power-off on a charger going
to it)*. Two ways in. A charger plugged into a Pixel 2 that is off wakes it:
plastron's bootloader starts it with `zycharge=1` on the kernel's line
instead of turning it straight off again, and this is the launcher's first
screen, before a resume, the tutorial or the home; plastron's splash shows
only the theme's plain ground then, no boot animation, and neither the
system's slots nor a new ZyperOS on trial count it as a start. And POWER, or
Auto Off,
on a charger: the game saved and the send-off played as ever, then this in
place of black, ZyperOS off (the music too).

On the ground: Zyper asleep, 211 tall, his middle at (512, 198), his eyes and
mouth shut, tongue in, rising and falling with a slow breath
(**zyper-sleep**), and his pixel z's (10.1) on his head's own cells, from
the cell nearest his head's right edge at his middle, up and to the right,
fading in and out (2026-12-11: the same pixel z's as Try It's
sleeper; they were the letters z, z and Z in **text-dim** at **meta**,
**menu** and **title**); the clock in its corner (11.12); under him the
status corner's battery mark, half again as large and charging, before the
percentage in **title** **text**, centered as one row at y 390; at y 506 the
speed in **label** **text-soft**, "Charging · 7.4 W · wall charger" ("Plugged
in · ..." with nothing going in, "Charged · ..." when full; "computer" on a
computer's port), shown only once the charger is named: the USB port names
it a moment after the cable comes, and some 6 s into a start, so the line
waits for it rather than say "charger" first (up to 8 s; "charger" after
that); at y 580 the time to full in **meta** **text-dim**, "Full
in about 1 h 10 min" (rounded up to 5 minutes; "Working out the time to full"
for its first 30 seconds, "Almost full", "Fully charged"); and at the foot
"Hold (POWER) to start" in **meta** **text-dim** with the button drawn
(11.9), the lock screen's bar (11.14) filling under it in **accent-ink** on
**track** while POWER is held.

Lit for **hold-charge-lit** from the last button, then dark, the side lights
showing the charge; any button lights it again. POWER held for
**hold-power**, one second, the same as Power Button's Hold (11.47; since
1.0.6), starts ZyperOS: a start the charger made goes on, and a
power-off on a charger starts afresh, back into a game as any start goes. The
cable out: "Unplugged" for **hold-short**, the screen dims to the ground and
the handheld turns off; the cable back while it dims, or in the 5 s after
it, brings the screen back, and back later in the power-off, the handheld
starts again onto it (plastron's last step of the power-off, as the charger
itself starts an off handheld only for a cable that comes while it is off).
POWER pressed from "Unplugged" to the end of those 5 s starts ZyperOS, as a
press starts an off handheld, without the hold the charging screen asks
for. src/charging.h has the words, the time to full (the current smoothed
over 30 s; the last 15% of the charge falling toward the end current, as a
battery's CV phase does) and the rules; a host shot:
`--charging MS [hold|unplugged|off|pending|kept|limit]`; a test from a
shell: `/tmp/zyperos_fake_charge` and `/tmp/zyperos_charge_boot`.

### 11.26 Charge limit

My picks in the charge limit lab (on
2026-11-06). A charge the battery stops at, to keep it healthy for longer: a
lithium battery ages slower when it is not kept full.

**Charge Limit** in MENU, directly under Auto Off and over LED Lights:
**Off**, the default on every card, a full charge as before; **80%**,
**85%**, **90%**. Left and right step it round, A opens its list (11.3), heard as a
ring, as LED Lights is. Only where the charger can stop short: plastron's
rk817 driver on the GKD Pixel 2 (`charge_control_end_threshold`), and its
AXP2202 driver on the TrimUI Brick (kernel patch 0047, 1.1.1: the USB input
held to 100 mA the same way, the same band). Not on the R36S: its DC port
feeds a charger of its own, beside the RK817's, that nothing in the system
can stop (docs/devices/r36s.md, "Charging"), so its profile says
`no_charge_limit` and the row is not there, and a limit kept on its card is
read as Off. The default offers it, so every other handheld is as before.
The drivers that have one at
the limit let the cable give only 80 mA, less than the handheld draws, so
the battery takes no charge and slowly gives the rest, and 2 points under it
(`charge_control_start_threshold`) charges again: the battery holds between
the limit minus 2 and the limit, 78 to 80% at 80%, it does not sit full all
day on a desk, and it is never off the system (turning the charger off took
it off, and pulling the cable then cut the power, on a Pixel 2). The band was
5 points at first, and 80% fell to 75% before it charged again, which looked
like a limit that slipped (2026-11-07). 2 is safe: the level is the gauge's
coulomb counter, which moves only with the charge, so each switch waits for a
point of charge, minutes, and never flickers on and off. And it is kind to
the battery: held, it gives the handheld the same current whatever the band,
so a narrow band only cuts that into shorter top-ups, and a top-up of a point
near 80% stresses it little. The launcher writes the start as well as the
end, so a system from before the change holds the same band. The kernel
forgets the limit at a power-off, and the launcher sets it at every start.
The percentage stays true: 100% is still a full battery. With the cable out
the charger is on again, so a charger on a handheld that is off, with no
kernel to keep the limit, charges it.

On the charging screen (11.25), with a limit: the time is to the limit, "85%
in about 40 min" ("Working out the time to 85%", "Almost at 85%"); held at
it, the speed line is "Kept at 85% · wall charger", the time line "Charge
Limit in MENU", and the battery mark has the plug (11.12). With a limit
saved and the battery short of full, charging up to the limit or held at
it, the hint grows to "(Y) Charge to 100% · Hold (POWER) to start"; Y, on a
lit screen, is a full charge this time only: the hint says "Charging to 100%
this time" in its place, the time goes to full, and the saved limit is back
when the cable comes out or the battery is full (a file in /tmp, so a
restart ends it too). A Y that lights a dark screen only lights it.
*(2026-11-11: until then it was "Hold (A) for a full charge", and only
once held at the limit.)* A battery charged full before the limit was set is
held at 100%: the screen says "Charged" and "Fully charged" as any full one,
with the plug, and offers no full charge. The corner's battery has
the plug while it is held, everywhere.

### 11.27 LED lights

My picks in the side lights lab (on
2026-11-06), to light the lights one by one for
more modes. The GKD Pixel 2's four lights under POWER, bottom to top: the
bottom one red or green (both at once read as yellow on the device, as I
saw it 2026-11-06), then three green. Each is on
or off, nothing between (GPIO pins, no PWM). plastron's gauge draws them
(package/gauge/src/lights.c, a pure function with host checks); the launcher
only tells it what happened, a line at a time on its FIFO `/run/gauge`
(src/sidelights.h), and never waits. Diatom does nothing for them, so a game
loses no frames. A step of a moving pattern lasts 100 ms ("Even, 100 ms").

The TrimUI Brick (1.1.1) shows the same four lights on its 23 RGB LEDs, the
A133's LED controller (plastron's kernel patch 0046 powers their 5 V while one
is lit and takes every LED in one write, `/sys/class/led/frame`): four groups
of them, bottom to top, which its `/etc/default/gauge` names, in colour, the
bottom group red or green (amber for both), the three above it green, at one
low brightness (TrimUI's own limit). The same gauge and the same rules draw
them; L2+R2 and MENU > LED Lights are the Brick's too (its profile's
battery_chord). Which LED is where on the Brick is a first guess until a
tester has seen them lit.

The R36S has one light, a red and a green LED on one GPIO (gpio2 PB5), red
while the line is high and green while it is low, so it is always one or the
other, never dark: its own firmware drives it so ("Change LED to Red.sh",
"Change LED to Green.sh", and its battery warning, which keeps it green and
turns it red when the battery is low). The same gauge, the same setting and
the same lines show on it each part a colour can say, green the rest
(package/gauge/src/lights.h, lights_one), the LED modes as on the Pixel 2
(2026-11-30):

- **Charging Bar**: red while it charges, green when full or while Charge
  Limit holds it.
- **Low Battery**: the four's red flash, the same times, over everything.
- **Files and Covers**: files moving, red for the filling half of each run of
  the wave and green for the emptying half, at the wave's pace; Done, red as
  the climb reaches the top, twice.
- **Achievements**: the sparkle's two pairs as red and green in turn.

Battery Level and Volume and Brightness are not on its page: one light cannot
say four levels or eight steps, and the one it could say, under 10%, is Low
Battery's. Nor is L2+R2: there L2 and R2 are game keys. Its page has four
rows, and "All on" counts those four (its profile's side_lights).

- **Charging Bar**, on the cable: the lights held for each full quarter, then
  one more every 400 ms up to all four, and again, in games as on the shelf
  ("Moving, as today"). Still at all four when full, and still at the level
  (at least one light) while Charge Limit holds the battery ("Still at the
  limit"; the battery's status says Not charging); it moves again when
  charging starts again under the limit.
- **Low Battery**, off the cable ("Two stages"): under 10% the bottom light
  flashes red 200 ms every 5 s, under 5% twice (150 ms on, 150 off, 150 on)
  every 2 s. The first flash comes the moment it falls under each, and when
  the cable comes out.
- **Battery Level**, all the time (from my test of 1.0.6, 2026-11-17:
  with the cable out every light was dark although there was battery, and
  only L2+R2 showed it): the level L2+R2 flashes, still, at the same lights
  (all four from 75%, three from 50%, two from 25%, one green from 10%), on
  the shelf, in menus and in games. Off the cable, and on it when Charging
  Bar is off; on the cable the bar shows instead. Under 10% off the cable it
  gives way to Low Battery's flash, which says how low; with Low Battery off
  it is a steady red. Off to start, so a card that never turns it on sees
  what it saw before. Everything below shows over it for its time, then the
  level comes back; L2+R2 over it flashes it, so the press still shows.
- **Volume and Brightness**, while one changes ("Eight steps, a half
  blinks"): each light is two of eight steps; the one above the lit ones
  blinks (250 ms on, 250 off) for a half. Volume at 0 lights the bottom one
  red; the dimmest brightness is a half, never red. Held as long as the
  screen's bar (**hold-bar**, 1.5 s after the last change). From the volume
  keys on the shelf and in menus, from Diatom's LEVEL lines in a game (a
  move only: the levels Diatom reports as a game starts are not a press), and
  from portkeys over a port.
- **Files and Covers**, Done ("Climb twice"): one light runs up the four,
  twice, 0.8 s, when a File Transfer batch is in (files arrived, then none
  for 2 s: the page sends a batch one file at a time) and when a Scraper run
  ends without a problem.
- **Files and Covers**, files moving: my picks in the transfer lights lab
  (2026-11-13), for an upload
  and download animation in Flash Drive and on the web page.
  While files move to or from the card, a wave fills the four lights and
  empties them ("Fill and empty"): from the top down while they come in to
  the card (Download), from the bottom up while they go out of it (Upload),
  as the Flash Drive screen's arrows point ("As the screen's arrows"). Eight
  steps a run, the last one dark. Its pace follows the speed ("Follows the
  speed"): under 1 MB/s 200 ms a step, under 10 MB/s 100 ms, faster 60 ms.
  With both ways moving, the way moving more bytes shows ("The bigger one"),
  chosen again as each run begins, so a run is never cut. It lasts as long
  as bytes move, and 1.5 s past the last word of it; then the lights show
  what they showed before ("Back to the battery": a Flash Drive copy ends
  with no Done, since a computer writes small files of its own when it
  opens the drive). Flash Drive (plastron's usbdrive) says so once a second
  from the gadget's own counters, a way under 64 KB/s taken as still; the
  web page at most every 500 ms, counting only a file's bytes (an upload or
  a download on its way), never the page, its covers or its lists. One row
  with Done in MENU ("With Files and Covers Done"), named Files and Covers.
- **Achievements** ("A sparkle"): the bottom and third lights, then the
  second and top, three times each, 150 ms a step, 0.9 s, the moment one
  unlocks in a game, while its pop-up waits for the menu.
- **No game light** ("Not on the lights"): nothing shows that a game runs.

Sharing them ("Newest on top"): a level, a Done or a sparkle takes the lights
for its time, over the charging bar (or Battery Level) and over files moving,
and the newest replaces the one before; then the wave, the bar or the battery
level comes back. Files moving is over the charging bar and Battery Level for
as long as they move. The low-battery red is laid over everything, a
pattern included (it is the bottom light's red, which no pattern uses but
silence), and is hidden only when Low Battery is off. L2+R2 flashes the
battery level over all of it, four times in 2 s, in every setting.

**Dark** (the FN switch on Lights Off, 11.82): while the switch is on, no
light shows, the low battery's red included; MENU's previews on this page
and L2+R2, which are asked for, still do. The launcher tells the gauge
`dark on` and `dark off` on its FIFO, at its start and at each flip, and the
gauge keeps it until told otherwise; an older gauge leaves both lines alone.

**LED Lights** in MENU, under Charge Limit, says how many parts are on ("All
on", "3 on", "Off"); A opens its page ("A page of switches"): Charging Bar,
Low Battery, Battery Level, Volume and Brightness, Files and Covers,
Achievements (on the R36S the four its light shows), each On or Off, stepped by Left, Right or A and heard as a
ring. All on means every part, Battery Level too, so a card that kept the
default (Battery Level off) reads "5 on" *(2026-11-21: with Battery
Level off, the row said All on)*. Every change is
written to the card at once and the gauge reads it again, so the lights
follow the row. The row under the cursor plays its part on the lights in a
loop, On or Off, for as long as the cursor stays on it (2026-11-13):
the bar filling from none, one red flash then two, the battery's level as it
is now (still), the level up its eight steps then silence's red, the wave
down and up then Done, the sparkle. It
takes the lights over everything but L2+R2, and they go back to what they
show on their own as the page closes. Everything is on for a new card and for a card that said
Auto ("Everything on"), Battery Level aside; a card set to Charging, Low
Battery or Off before keeps what it said, the newer parts off. The setting is
a line in `.userdata/pixel2/side-lights`: the old word first (auto, charging,
low, off), which an older gauge reads alone, then `level`/`-level`,
`done`/`-done`, `cheer`/`-cheer`, `battery`/`-battery` (off unless named,
whatever the first word; an older gauge leaves the word alone); `done`
covers files moving too, so the line needed no new word for it.

**RGB lights at rest** (2026-12-12, my ask: the Brick's lights, and any
handheld's RGB lights, in colors the player picks; each zone on its own was
asked for on the Discord). Where the lights are
RGB LEDs that the gauge writes as one frame (the profile's `rgb_lights`: the
TrimUI Brick's, Brick Pro's and Smart Pro's 23), LED Lights' page has, under
its parts and a rule (the Hotkeys list's kind, 11.3):

- **Color**: Theme Accent, the theme's own accent and followed when Theme's
  Accent changes, then the ten accents by Theme's names (3.5). No free color
  picker. A dot in the color before the value, as Theme's Accent row has
  one. Its list on A. The LEDs give the light the screen does: the gauge
  takes the color as the screen draws it (sRGB) and turns each channel into
  the light it stands for before it scales it, as an LED's channel is light
  itself. Sent as plain numbers, every channel under the brightest got too
  much light and each color went paler, towards white (1.1.2-rc.2 on a
  Smart Pro).
- **Effect**: Off (as it ships: dark at rest, as the lights always were),
  Steady, or Breathe (dim to bright and back in 4 s, a step every 100 ms,
  never quite dark). Its list on A, a note under each choice.
- **Brightness**: Low, Medium (as it ships: the level the lights always had)
  or High (TrimUI's own limit), for every light, the parts' and the color
  alike: the board's three levels (FRAME_LEVELS, 20, 40 and 60). A scale, so
  Left and Right stop at its ends. Its list on A, one note.
- **Each zone**, On or Off, where the profile names zones (`light_zones`,
  the same words as its board's FRAME_ZONES): the Smart Pro's Center Light
  (LED 0), Left Stick Ring (1 to 11) and Right Stick Ring (12 to 22). A zone
  that is off keeps the color at rest dark there; the parts use every LED as
  they always did. The Brick and the Brick Pro have no zone rows until a
  tester has seen which of their LEDs is where.

The color shows only when the lights have nothing else to say: no charging
bar, no Battery Level, no level, no files moving, no pattern, no preview, no
L2+R2, and no low battery off the cable (dark between its flashes too, so
the red reads alone). Any of them shows over it in its own colors, the LEDs
it does not light dark, and the color comes back after it. The row of the
look under the cursor shows the look on the lights, and a list the choice
under its cursor (*on the lights*, 11.3), over everything but L2+R2, Color
and Brightness Steady while Effect is Off so there is something to see;
nothing is saved until A. The look is kept on the same line, in words an
older gauge leaves alone and written only away from their defaults, so a
card that never had them keeps the line it had: `rest=steady` or
`rest=breathe`, `rgb=RRGGBB` (the color itself, which the launcher works
out: the gauge cannot know the theme), `color=` (the row's choice, an
accent's id), `glow=low` or `glow=high`, and `unlit=` (the zones that are
off, by their words). The line is written again when Theme's Accent changes
while the color is Theme Accent and shows.

### 11.28 Controls in a game

My picks in the controls lab (on
2026-11-06), made over on 2026-11-13 for the in-game menu's tabs and button
remapping (11.45).
The in-game menu is MENU's tab row (11.3) over four tabs, in the order L1
and R1 go round them, and the panel is the same size on every tab:

| Tab | Rows |
|---|---|
| **Game** | Continue, Save, Load, Undo Load (after a load, below), Quick Slot, Disc (a game on more than one disc), Player 2 (an NES game, 11.43), Link Cable (11.72), Core Settings (11.65), Cheats (11.66), Achievements, Reset, Quit |
| **Display** | Display, Border and Handheld Color (11.59), Shader, Strength (11.50), a DS game's Screens, Swap Screens, Stylus, Screen Colors (a display with a table, 11.42), On-Screen Stats (11.52) |
| **Controls** | Applies To, D-pad as Stick, Left Stick as D-pad (11.76), Pak, Rumble (11.54), Face Buttons, one row a button, Reset Buttons, Hotkeys (11.45) |
| **Achievements** | the game's achievements, or the sentence that says why it has none (11.46) |

**Undo Load** (1.0.6). Every load the player makes, Load's slot strip or
SELECT+L1, first saves the game as it is to `<game>.undo.state` (SLOT_UNDO),
then loads the slot over it. While that file is there the Game tab has a
plain Undo Load row right under Load, and A on it loads it and resumes. One
is kept, for each game: Undo Load itself writes none, so A on it twice goes
back to the same moment, and the next load replaces it. Delete Game, Rename
and Storage count it with the game's slots.

**Display's names and picture** (1.0.6). The modes say what they do: Full
Screen, Original Shape, Square Pixels (1.1.0), Sharp Pixels, Sharp Pixels,
Tall, Sharp Pixels, Zoomed, Fill, Edges Cut and Actual Size (the card keeps
display.<TAG>'s old names: stretch, aspect, square, integer,
integer-vertical, overscale, fill, native).
The Display row, on the Display tab and in the shelf's menu, says only the
mode; A opens their list, and beside it a picture of what the mode under the
cursor does with its sentence under it (11.3, a choice with a picture). In
a game the picture is the paused frame, at the size and shape Diatom says
(DISPLAY's `source=` and `aspect=`), placed as Diatom would; on a shelf, the
game under the cursor's last frame with the shape its system's games last
said, or a drawn scene for a game never played. Two lines under the row said
it until the list did (1.0.6's first builds): they pushed Shader down, and
said the mode in words where a picture shows it. The row is named Display, as
in game: "Display Mode" beside the longest names fitted in no Latin-letter
language.

**Square Pixels** (1.1.0). Every pixel of the game square, whatever shape
its core reports: the picture as tall as Diatom's surface, its width in
proportion, centred; a picture wider than the surface at that height (the
GBA's, the PSP's) fills the width at the same factor instead. It is
RetroArch's 1:1 PAR with integer scaling off: NES and SNES games at 8:7,
their 256x224, where fceumm and snes9x2010 ask for a CRT's wider shape; the
Game Gear at 10:9 where genesis_plus_gx asks for 4:3; the PC Engine at
16:15 (the shapes the cores ask for: diatom/docs/reference/core-facts.md).
Sharp Pixels draws square pixels too, but at whole multiples, so
it can leave a border all round; this is the full-height one, with no whole
step. The card's name is `square`. In the list it sits between Original
Shape and Sharp Pixels, the step between them: the one's height, the
other's square pixels. The filter stays the Shader row's, as for every
mode (mode and filter are two axes, diatom/src/diatom.h): at about 3.4
times (224 lines on 768) Off draws some rows three lines and some four, and
Sharp-Shimmerless evens them out, which the guide's Shaders part says. The
arithmetic is Diatom's (diatom/src/scale.c, `square`), written again in
src/dmodefit.c for the list's picture and in integers in both, so the two
agree to the pixel: make check-dmodefit holds the four systems above on the
Pixel 2's 640x480 and the Brick's 1024x768 (an NES game's 256x224 on the
Brick: 878x768), and diatom's check-stateplane the rect DISPLAY says.
*(moroboshi69's ask on the Brick, #346; my yes for 1.1.0 on 2026-11-19.)*

**Where it opens.** The first MENU of a game opens on Game, on Continue.
After that it opens on the tab and the row it was left on, until the game
ends (Quit, POWER, or another game), so tuning a button is change, MENU, try,
MENU, with the cursor where it was. Applies To keeps its value with them. The
panel stands 24 units from the screen's sides, the most 11.3 allows, to make
room for the handheld on the Controls tab: its content is 864 units wide
(`menu_most_w`; 860, 26 from the sides, off the grid, until 1.0.6).
Over a program of its own, your PICO-8, OpenBOR, a port, PortMaster and the
standalone Flycast, it is this menu too, the same tabs and rows in the same
places, with only what the stopped program can do, and no Achievements tab,
as none earns any. What it cannot do is not there, never greyed:

| Tab | Your PICO-8 (11.55) | OpenBOR, a port, PortMaster, Flycast |
|---|---|---|
| **Game** | Continue, Reset (once it has drawn), Quit | Continue, Quit |
| **Display** | Display, Border, Shader, Strength, Screen Colors, On-Screen Stats, where a game's would show them | Screen Colors (11.42): its picture is its own |
| **Controls** | this tab, its buttons | **All Controls**, the read-only pages below |

Continue reads **Keep Waiting** over a program still starting, over its
loading screen. Each MENU over a program is a process of its own, so where
it was left is kept in a file for the next (`PORT_MENU_MEM`), and a game's
first MENU opens on Game, on Continue, as over a Diatom game. *(1.1.0-rc.8,
mine: PICO-8's menu had no tabs, OpenBOR's lacked the menu other systems
have, and the ports get the same menu too. Until then OpenBOR's
and the ports' menu was Continue, Controls and Quit with no tabs.)*

**X is Quit** from any row of any tab (gm_x_row, src/game_menu.h), in every
in-game menu ZyperOS draws: over a Diatom game, over a "run:" program or a
port, and over PortMaster. It does what A on Quit does and is heard as A is;
Quit asks nothing first, so neither does X. The Quit row carries X's glyph at
its right where a value goes (`MENU_KEY_X`, 11.9), so the menu teaches the
button, and the In a game page says it as "MENU, X  Quit". B and MENU
continue the game. *(2026-11-08: I wanted to leave a game without scrolling
down to Quit.)*

**The Controls tab** (src/ctltab.c is its rows, src/ctltab_screen.c its
screen), in this order, the rows in brackets only where they apply:

1. **Applies To**: **This Game**, or the system by name ("PlayStation"), or by
   its short label where the name does not fit beside the row.
2. [A quiet row, "This game keeps its own buttons.", under it, while it says
   the system and this game has buttons of its own.]
3. [**D-pad as Stick**, On or Off, this game's whatever Applies To says (11.45).]
3b. [**Left Stick as D-pad**, On or Off for the scope Applies To shows, a
   game of a system whose controllers had no stick on a handheld with a left
   stick (11.76).]
4. [**Pak**, an N64 game's, as it was in the Game list.]
4b. [**Rumble**, Off, Low, Medium or Full for the scope Applies To shows, a
   game whose core asked for the motor on a handheld with one (11.54).]
5. [**Face Buttons**, **By Letter** or **By Place** (11.45).]
6. **A, B, X, Y, L1, R1, L2, R2, START, SELECT**, the handheld's button at the
   left and what it does in this game at the right, in the core's own name
   for it (src/controls.c, measured from the pinned cores), the PlayStation's
   and the PSP's faces drawn as their shapes (src/padglyph.h, drawn by ui.c
   as it draws MENU's key). Left and Right step it, A opens its choices, and a
   changed value is in the **accent-ink** (11.45).
7. [A quiet row, "Cross has no button now", under a button whose change left
   a game button with none.]
8. **Reset Buttons**, live only when what shows differs from its default; A
   asks first, a question with two answers (11.3), "Put back the
   PlayStation's buttons in Spyro the Dragon?" or "Put back ZyperOS's buttons
   for every PlayStation game?".
9. **Hotkeys**: A opens the Hotkeys list (11.61), at its own width, Applies
   To first; its last row, **All Controls**, opens the read-only pages
   below, as a panel of pages (11.3).

A row that cannot change here is a quiet row with its value: the N64's SELECT
("C buttons"), the Dreamcast's while D-pad as Stick is on ("Held: D-pad"), and
a button Diatom keeps for itself, a DS game's L2 and R2 ("Other screen",
"Stylus on/off"). A swap never lands on one, and what Diatom does with a
button is no choice. The PSP's R2 was one ("D-pad as stick") until the stick
became a button's choice: it is a live row now, **Stick On/Off** by default
(11.45).
The list goes round and scrolls as every list does (11.3), six rows in view
beside the handheld. The handheld stands in a 280-unit column at the left of
the rows, under the tab row, and is drawn only here and on a button's choices
(11.45).

**The read-only pages** are what the Controls row opened before the tab,
behind the Hotkeys row now (All Controls), and over a program of its own its
Controls tab's one row, All Controls, and at their own width, with no handheld
(their rows do not fit beside it in every language). Over the paused game, in
the standard panel with the system's rule color: Left/Right turns the pages
and comes round, B goes back to the tab, MENU to the game, and POWER stops the
game as it does from the achievements. **By button**, as the home's pages are:
the handheld's button at the left, what it does here at the right. **This game
only**: what works in this game, on this system and core, and nothing else.
Which page of how many is at the heading's right, "1 / 3" (11.3). The system's
own buttons are the tab's rows, so they are not a page here.

- **What a system adds**, a page of its own: the Nintendo 64's C buttons
  (SELECT held with X, A, B, Y), and its own D-pad (SELECT, then the d-pad:
  the d-pad alone is its stick), the same on both its cores, with "Pak:
  Rumble Pak" under them, which Pak the controller holds (the Controls tab's
  Pak row chooses it); the DS's two screens (L2 the other screen, R2 the
  stylus, then the d-pad moves it and A touches). An FDS game adds L1/R1, the
  disk's side and eject, and a pop-up says what each did (11.58).
- **Hotkeys**, SELECT held with one more button (11.61): the game's own, as
  the player set them (SELECT+R1 quick save and SELECT+L1 quick load where
  the core keeps states, SELECT+R2 faster and SELECT+L2 slower until set
  otherwise, and in a DS game SELECT+Y the Microphone), a row each set one,
  and under them "SELECT alone stays the game's" where SELECT is one of the
  system's buttons and the page has room. The home's page, every game's,
  leaves the Microphone out: it is a DS game's alone.
- **In a game** last: MENU (the menu), MENU then X (Quit), the volume
  rocker, brightness (MENU+VOL on the Pixel 2, F1/F2 on the Brick), POWER.
  The same rows as the home's pages, from one place in src/controls.c.

**Six rows a page**, or five and a note (the count in the heading, no
footer, 11.3). A row more sends a list with no cursor past the panel, where
it scrolls itself, wrong for a table read a button at a time. So pairs are
written as one where they read at a glance, START/SELECT first, then the
shoulders (L2/R2 with L1/R1, so the two read alike), then the faces when the
names say it plainly ("X/Y  Turbo A/B", "A/B  A/B", "A/B/X/Y" when each is
its own name); otherwise the page splits, the faces on one and the rest on
the next. Genesis is one page: A C, B B, X Y, Y A, L1/R1 X/Z, START/SELECT
Start/Mode. (Built first with four rows and "Left/Right: more", until I
put the page in the heading.) "X/Y  Y/A" is a puzzle and never a row. A row's button and value
together are 26 characters at most: "START/SELECT  Right/Left soft key" ran past
the panel on the Pixel 2, so those two stay two rows. The launcher measures
every page with the font (`--controls-fit`, in check-controls-shots). The page
is made when it opens and when it turns, never in a frame of the game and
never at its start.

There is no save-state or screenshot hotkey: Save and Load are menu rows.
MENU+L1 no longer switches a DS game's screens: L2 is the one way, and
L1 under MENU is the DS's own L.

### 11.29 System order

My picks in the same lab. The home lists the systems **A to Z** by their
full name, as the Gallery shows them, on a new card and after an upgrade:
case and accents do not count, numbers count as numbers (3DO before 32X,
Atari 2600 before Atari Lynx). **Favorites** stays first; **Ports** and **MP4**
stay last, after the consoles; the arcade shelves (Arcade, MAME, NAOMI,
Atomiswave) take their places in A to Z with the rest. Sorted once when the
card is read (`cfg_sort_systems`), never per frame.

**System Order** in MENU, under Home Screen: **A to Z** or **Release Date**,
systems.cfg's own order (by US release date, its comments say why). Left,
right and A step it round, heard as a ring; the shelves are read again in the
new order at once, the cursor kept on its system, as File Transfer reads them
when it closes. It also decides what Up and Down do on the home (11.1): three
systems with Release Date, a letter with A to Z.

### 11.30 Languages

ZyperOS speaks **English**, **简体中文**, **Español**, **Português
(Brasil)**, **Français**, **Deutsch**, **日本語**, **Italiano**,
**Tiếng Việt** and **한국어** *(2026-11-07: the five most spoken languages,
Portuguese among them, my picks in the languages lab; then German, Italian
and Japanese; Vietnamese and Korean on 2026-12-12)*: in that order wherever
they are listed, the five by how many speak them and the five I added after
them, each named in its own words. Hindi and Arabic would need a text shaper and right to left.
Every word a player reads comes from one table,
`res/strings/`, a block a string and a line a language, in the terms of
`res/strings/GLOSSARY.md`: the launcher's screens, the in-game menu, the
charging and low battery screens, the File Transfer page and the boot
screen's line (11.20). tools/i18n.py makes the tables; `T(id)` is a load
and an add, and a change of language swaps two pointers, so a frame costs
in French what it cost in English.

- **MENU > Language**, after Date & Time and Clock, the regional settings
  together. Its value is the language's own name, so a player who chose one
  they cannot read finds their own word there. A opens a panel of the ten,
  each in its own words and its own face, a tick (a stroke heavier than the
  finish's) on the one that is on and the cursor starting there; A chooses
  and the menu under it is in the new language at once; B leaves it.
- **The first start** asks before anything else: Zyper as on the welcome,
  his bubble saying hello in the language under the cursor, the languages
  beside him in **menu** rows of 75 with an A on the focused one, five shown
  and the panel's marks (11.3) where there are more. The cursor starts on
  the language that was on and holds still until the player moves it: UP
  and DOWN look, the screen and Zyper's hello speak the focused language at
  once, and A keeps it and goes on to the welcome in it, Zyper already
  there. START skips the rest, as it skips every step, keeping the language
  under the cursor. *(2026-12-09: until the first press the cursor used to
  step to the next language every second, so the screen greeted in each in
  turn; a press meant for one language could land on the next, and a
  tester picked the wrong one that way. Nothing moves it now.)* MENU > Show
  Tutorial starts here too.
- **Capitals** are each language's own (12): Title Case is English's.
- **The File Transfer page** speaks the handheld's language, served as a
  file a language with the page.
- English until a first start or the menu says otherwise. The setting is
  kept in the device database as its code (`pt-BR`), written to theme.txt
  for the boot screen (11.21) and to the card's `.userdata`.

`make check-strings` holds every string complete in all ten with English's
printf conversions, and every character in its face; `make
check-i18n-shots` shoots the main screens in each language and fails on a
string cut, broken past its lines, slid in a marquee or drawn off the
screen, and on a screen where a language cuts or slides more formatted
text ("vinculado: tarik") than English does. The
pseudo-locale, `--lang xx` on a host, writes every string accented, 40%
longer and in brackets, to find what a longer translation would meet.

### 11.31 Delete Game

A game's details (X on the shelf) end in **Delete Game**, after Cover and
Video (11.34) *(2026-11-07: a game deleted from its details, with its saves
and media)*. A plain row, as
Cover and Video is: live on every shelf, with no value, since what it
takes is the question's to say. Never where the page opens, and A on it
only asks. A BIOS set on a shelf (`neogeo.zip`) is never deleted: A says so
in a one-line message (11.8), "neogeo is a BIOS other games need. It stays."

**A port** (the Ports shelf) is its script and the folders it runs from,
which its folder's `port.json` names (PortMaster writes it: its "items",
`["stardewvalley/", "StardewValley.sh"]`), or, with none, the folder its
script's `GAMEDIR` names (src/portinfo.h). Its question says so, "Delete
StardewValley? Its folders go too, its saves with them.", since a port
keeps its saves in them. A folder another port on the shelf names stays.
PortMaster itself, which every port runs on, never goes: "PortMaster runs
every port. It stays."; nor does a port nothing names a folder for:
"Nothing says which folders are Mystery's. It stays." Both are said before
anything is asked. *(2026-11-08, from my Pixel 2: Storage showed each
port as its script alone, and deleting one from there left its folders.
Ports had had no Delete Game, since nothing had said what was a port's.)*

- **The question** is a question with two answers (11.3): over the shelf
  on **scrim.menu**, heading **Delete Game**, then the question, then
  **Cancel** and **Delete** side by side, the cursor on Cancel, Delete in
  **warning**; B is Cancel, MENU leaves, POWER turns the handheld off with
  nothing deleted. The question names the game, says what goes with it and
  that it cannot be undone, "Delete Metal Gear Solid? Its saves and states,
  cover and video go too. This cannot be undone.", wrapped to the panel
  however long the name. *(Until 1.1.0 a name that did not fit moved to the
  heading, where it slid, and the question said "this game".)*
- **The yes** draws one frame, "Deleting..." (11.8), deletes, closes the
  details page onto the shelf as it is now, and says what came of it in a
  one-line message: "Deleted. 1.2 GB given back.", or that some of its
  files would not go, or that nothing was deleted and why.
- **The shelf** changes in place, with no read of the card: the game is off
  its own shelf and Favorites, the cursor on the next game or the one
  before at the end. A shelf left empty goes from the home, as an empty
  system always has, and the home stands on the system in its place; with
  no games left, the empty home (11.19). Favorites keeps the game its
  cursor was on.

**What goes**, every path built from the game's key - its system's folder
and tag, its launch path, its name - and none found by a pattern or a
listing (src/gamedel.h): the game's file, or its folder for a game in one
(a multi-disc set, a ScummVM game); the tracks a `.cue`, `.gdi` or `.toc` at
the top of the folder names, a `.cue`'s `.sbi`, a `.ccd`'s `.img` and
`.sub`; an arcade set's `.zip`, and on NAOMI and Atomiswave the folder of its
name holding its CHD; a zipped DS game's copy DSperate unpacked, in
`.dsperate/` beside the zip with its tag (src/dscache.h); its saves (`Saves/<stem>.srm`, `.sav`, `.dsv`, and the
arcade cores' own folders); the six state slots and Auto with their
pictures; its cover and video snap, the cover Cover and Video put aside (11.34) and
what a fetch stopped halfway left;
its cached achievement set; and its rows in the library: details and
title, favorite, play sessions. A file another game on the card builds too
stays. A path that would leave `Roms/<console>/`, `Saves/` or the states
folder refuses the whole delete, with nothing touched. Earned achievements
stay: they are the player's.

Host shots: `--info-delete` (the details, the cursor on Delete Game),
`--delete-ask` (the question), `--gm-said K` (its messages and Rename's),
`--delete-now` (the shelf after the yes).

### 11.32 Storage

MENU > **Storage**, just above System Update, is how the card is used, as a
phone's Settings shows its storage *(2026-11-07: a page in the menu
that shows the storage, as the iPhone's does; my picks in
the Storage lab)*. The row's value is
the room left, "7.4 GB free", asked of the card at most every 2 s, as About
asks it.

**The page** is a full page on **ground**, as System Update's (11.17):

- "Storage" in **label** **text-soft** centered at cap y 56, and the card's
  size as it is sold, "128 GB", at its right in **meta** **text-dim**, where
  a panel of pages keeps its count (11.3). A card of 127.9 GB is 128 GB: the
  next size cards come in when the device is within a tenth under it.
- At cap y 128 the room used, its number in **title** **text** and its words
  in **menu** **text-soft** ("120.6 GB used", the words where the language
  puts them), and the room left at the right in **menu** **text-soft**.
- **The bar**, x 64 to 960, y 172, 32 tall, a pill: the parts in a fixed
  order, square where they meet and 3 apart on the ground (**frame**), the
  free room the **track** under them all; a part with anything in it is at
  least 4 wide.

  | Part | Is | Color |
  |---|---|---|
  | Games | each system's `Roms/<folder>` but its `.media` | **store-games** |
  | Saves | `Saves/` and the states | **store-saves** |
  | Art | covers and video snaps, the systems' `.media` | **store-art** |
  | Media | Music, Videos, Audiobooks, Menu Music | **text-soft** |
  | ZyperOS | the `ZyperOS/` folder, `Emulators/` and the system's partitions beside the card's filesystem | **accent-ink** |
  | Other | BIOS, the library and settings, the filesystem's own tables: what is used less everything above | **text-dim** |

  Lime is ZyperOS, as everywhere; the three parts of games have a hue each,
  none of warm, pink or red-orange, whose meanings are taken (3.3). A
  system's own color would have been its own, but the two largest on my
  card, the PlayStation's and the Nintendo DS's, are both grey.
- **The legend** at cap y 230, **meta** **text-dim**, a 20-unit dot and the
  part's name, 26 between, centered; a longer language takes two lines, and
  the list a row less.
- **The list** from y 254: rows as a menu's (1.5 **menu** lines, the focus an
  **accent** fill that glides in **quick**, the window moving a whole row at
  a time, never round), five at a time with a rule's room. First at most three
  **recommendations**, a sparkle in **accent-ink** for their mark, the larger
  saving first, shown when one gives back 10 MB or more, a rule under them;
  then everything by size: each system with its home sprite (its games, its
  saves and states, its art), Videos, Music, Audiobooks and BIOS with
  their folder pictures from the File Transfer page (Music's vinyl album,
  Videos' tape, Audiobooks' book with headphones, BIOS' chip), ZyperOS with Zyper's
  face, and Other with the small folder. The more-rows triangles of 11.3.
- **Under the list**, the focused row's facts in **meta** **text-dim**, at
  most two balanced lines 40 apart, the last at cap y 720 (its box 28 from the screen's foot): "116 games · saves and states 1.3 GB · art 900 MB", "318 songs",
  what a recommendation is. Their room is the page's tallest caption, with
  the more mark's and the sort key's line (22) right over it, and
  the list keeps the whole rows that fit over it, laid out by rules (src/ds/flex.h):
  a page whose captions take two lines in a longer language shows a row
  fewer, the same while the cursor moves, and the sort key never meets them.
  A row's text stands on the 64 margin, its fill 16 outside it. A name too
  long for its row ends in "..." as a menu row's does (`ui_fit_text`), its
  room ending 24 before the size; on the focused row it rests so, then
  slides to its end and back.

**A system's page**: its name as the heading, its sprite at the left (x 56,
y 92, 112 square) where System Update has Zyper, its size in **title** and its
games' count at the right, its own bar of games, saves and art with each
part's size in the legend. Then **Delete Video Snaps** when it has snaps
(Video Snaps' own delete, 11.19; its question names the system, "Delete the
PlayStation video snaps?", where until 1.1.0 it said "every video snap"), a rule, and its games, largest first: a
game's size is what Delete Game gives back (11.31's plan, summed), its facts
"Played 22h 5m · last played 3mo ago · saves and states 69 MB" or "never
played". A on a game is Delete Game's question, as it is, over this page;
the page is what every panel it opens stands on. B goes back to the card,
on the system's row.

**On the Ports shelf's page** a port's size is its script with its own
folders and cover (11.31's plan), PortMaster's its script with its folder,
and each folder no script on the shelf names is a row of its own, by its
`port.json`'s title (a port whose script is gone, "Grand Theft Auto: Vice
City") or by its name: "Its script is not on the card, so the shelf cannot
start it." A on it asks before its folder goes; PortMaster's folder is never
one. On every system's page a last row, **Other Files**, holds what no game
on it owns (art of games gone, a loose file), so the rows come to the
system's whole. *(2026-11-08, from my Pixel 2.)*

**A media folder's page**: A on Music, Videos or Audiobooks *(2026-11-08:
Storage had no way into the videos and songs)*. Its name as the heading,
its folder picture from the File Transfer page at the left (the first of its
two frames), its size in **title** and its songs, videos or books at the
right, and the bar its share of the card. Its rows are what MP4's shelf calls
an album (src/mp4lib.h): an album or a book in an artist's or an author's
folder, a folder at the top with no folder inside or with tracks of its own,
a track at the top; in Videos a film at the top, or a folder of them (a
series) whole. Each by its folder's name or its file's without the
extension; under the list "The Lowlights · 40 songs", "Jane Austen · 61
files", or a film's file name. Music's has **Menu Music** too, the menu's
own tracks in its `Menu Music` folder, which the card's Music row counts; A on it is
**deny** (MENU > Menu Music is where they are chosen). A last **Other
Files** holds what none of the rows does - a cover beside the albums, a
playlist, a hidden file - so the rows come to the folder's whole. A on an
album, a film or a book asks as Delete Game does, under the page's name:
"Delete Neon Harbor and everything in it? 812 MB. This cannot be undone."
(a file: "Delete Sintel? 4.2 GB."); MP4 stops first if it plays from it, and
the shelf is read again after. The walk finds the rows with the roots'
sizes, before the systems, from the cache too, so a page opened at once has
them; a delete takes its row and its bytes out at once. B goes back to the
card, on the folder's row.

**The order**, X on every list of the page: the card's, a system's (the
Ports shelf's with its folders), a media folder's *(2026-11-08: X changes
the order: by size, A to Z or last
played)*. X steps Size, A to Z, Last Played and round, with **move**'s
sound, and the cursor stays on its row. Size is the largest first; A to Z
by the row's name, case not counting; Last Played the newest first (a
system's by its newest game), then what was never played by size. A media
folder has no Last Played, as MP4 keeps no record of what was played, so X
there steps Size and A to Z. Every order falls back to the others and then
to the row's place, so a list never reshuffles between two draws (src/sort.h's
rule). The recommendations stay first on the card, and Delete Video Snaps on
a system's page. Each list keeps its order, as Sort By keeps a shelf's: the
card's, each system's by its tag, each media folder's. Under the list at the
right, on the more-rows mark's line, X's glyph and the order it is now
("Size", "A to Z", "Last Played") in **meta** **text-dim**: the button and
what it is, as the keyboard's action row names its keys (11.5). Up or Down
is a row, pressed or held, as in every list: held, sooner the longer it is
held (11.3), stopping at the end with **edge** once. *(2026-11-22 to
2026-12-13 a held step went further instead, a letter in A to Z and five
rows in the other orders, twice as far from a second and four times from
three; 2026-12-13: any list held goes faster the same way, a row at a
time.)*

The page is a base, as MP4's shelf is: MENU's panel leaves over it as it
opens, and a panel opened on it - a question, "Deleting...", a result - comes
from nothing, and leaves over it when it closes. *(2026-11-08, on the Pixel
2: the question first opened as a swap from the last panel drawn, which left
over the page before the question came, so a panel showed, went and came
back.)*

**The recommendations**, each a question as Delete Game's (a paragraph, a
rule, the answer, Cancel focused), then "Deleting...", then "Deleted. 1.2 GB
given back.":

- **Unused Art**: the covers and video snaps in a system's `.media` of no
  game on its shelf, by the name Delete Game uses for them, a fetch's
  leftovers with them; a dotfile (a Mac's `._` twin) is not a cover.
  "A fetch can bring them back."
- **Old Save States**: the states of a game none of whose states was written
  in a year and that was not played in one, or is no longer on the card.
  Saves never: "Their saves stay."
- **Unpacked DS Games**: the copies DSperate unpacked of zipped DS games, in
  `.dsperate` at the top of a system's folder and in each folder of games
  in it (src/dscache.h): `<name>.nds`, its `.nds.tag` and a `.nds.part` an
  unpacking stopped halfway left, the folder too once it is empty; nothing
  else there, never a link. A cache: each game unpacks again the next time
  it starts, a few seconds. "Saves and states stay, and each game unpacks
  again when it starts." Its line: "Copies of zipped DS games, so they start
  at once. Saves and states stay." *(2026-11-23, asked for on Discord:
  "Decompressed ROMs are piling up inside .dsperate".)* The copies are kept
  to 2 GB a folder besides, the least recently played first, by the core as
  it unpacks one and by the launcher after each DS game; Delete Game takes a
  game's copy (11.31) and Rename moves it (11.41).

Each lists its folders again and holds each file to its rule at the moment
it deletes it, so nothing a stale number counted goes.

**Measuring** (src/storage.h): allocated bytes, the clusters a file holds
(128 KB on a 128 GB exFAT card), so the parts come to what the card says is
used. A thread walks the card at the lowest CPU and I/O priority there is,
only while the page is open, never while a game runs; each folder is kept
with its time in `ZYPEROS_SHARED/storage.cache`, and a refresh lists again
only the folders whose time moved, so the page opens at once with the last
numbers and they move to the new ones as the walk reports. When Other moves
more than 64 MB with no folder's time to say why (a card changed on a
computer that kept the times), every folder is listed again. The first time,
with nothing cached, the room used and left are there at once, the bar is
striped where the walk has not been, and Zyper, his head cocked, stands over
"Measuring the card", the system it is in, "PlayStation · 41 of 116", and
"Only the first time. After this it opens at once."

**A tab for each card** *(2026-12-10, the second card's lab, my picks:
storage=tabs, switch=page, both=system, names=second; and the second tab
ALWAYS on a handheld with two slots)*. On a handheld whose profile has a
second card slot (`plat_card_slots() > 1`, the R36S's TF2) and whose system
reads it (`card2_offered`: "cardslot" in /etc/zyperos/system's has line) the
page has two tabs, **System Card** and **Second Card**
(res/strings/card2.txt), the second whatever is in its slot. A handheld with
one slot has the page as it was, with no tab and nothing new, and so has an
R36S whose system is older than its ZyperOS folder (no cardslot: no "No card
in TF2" for a slot nothing reads). MENU's Storage value follows the same
rule, asked once while the launcher runs.

- **The tab row** stands where the heading was: MENU's tab row (11.3, the
  same part, `src/ds/tabs.c`), the L1 and R1 glyphs at the list's edges
  (x 48 and 976), the tab on in **label** **text** with the **accent-ink**
  bar under its name at y 108, the other card's name beside it in **meta**
  **text-dim**. Two tabs do not go round: the row ends at its first and
  last, so its names stand as one group in their order, centered on the
  page (centered between the glyphs and the size where that would meet
  either; where it is wider than that room, the tab on stays whole and the
  other fades into the room's end). The card's size as it is sold, "256 GB",
  in **meta** **text-dim** before R1, 12 clear of it, and the names 32 clear
  of the size. Everything under the row
  (used and free, the bar, the legend, the list) is 40 lower than on the
  page without tabs, as the lab draws it; the caption stays on its line, so
  the list shows a row fewer.
- **L1 and R1** turn between the cards on a card's page, with **move**'s
  sound; the tab row moves as MENU's does and the list comes in the way the
  press went, 64 units and faded up, in **move** on **out**. L1 on the
  System Card and R1 on the Second Card are **edge**: nothing turns. On a
  system's or a media folder's page, which keeps its own heading and no
  tabs, L1 and R1 are **deny**. Only the card whose tab is on is walked:
  turning stops the other card's walk, which keeps what it finished.
- **The System Card's tab** is the page as it is above.
- **MENU's Storage row** with a second card mounted gives both cards' room
  left, the system card's first: "36.2 + 76.8 GB free", the first number
  without its unit when both have the same one (`storage.free_two`); where
  the row's name leaves no room for the word (Spanish *Almacenamiento*,
  Portuguese *Armazenamento*, Italian *Archiviazione*), the two sizes alone,
  "36,2 + 76,8 GB". With the slot empty, ejected or the card not read, the
  system card's alone, as before. The value is made again when the
  language changes, as well as every 2 s.

**The Second Card's tab**, its card mounted: its numbers as the system
card's (its size sold, used and free, the bar, the legend), then its rows:

- **Use for Games**, its value **On** or **Off**, Off in **accent-ink** (a
  switch that is off, as 11.3's); under the list "Its games are in the
  library, beside the system card's." or "Its games stay on it; the library
  does not show them." A turns it, heard as a move, and says so in the
  pop-up at the top ("Its games join the library" / "Its games leave the
  library", the card's mark): the answer is the card's, by its
  filesystem's serial (`card2_use_set`), and the library joins or drops its
  games when it sees it move. Until a card's first answer it reads Off.
- **Eject**, with Eject's mark (a triangle over a bar, `UI_GLYPH_EJECT`, the
  lab's), its line "Stops reading it, so it can leave TF2 safely." (the slot
  as the handheld prints it, `plat_slot2_name()`). A lets go of the card
  everywhere the launcher has it open - the library's read, this page's
  walk, the Web Portal (`card2_let_go`) - then asks cardslot (`card2_request
  ("eject")`), heard as back. The page stands under "Ejecting..." (a
  message as "Deleting..." is, over the scrim) until cardslot's state file
  answers, followed as it changes (`card2_follow`), never on a timer:
  "ejected" brings the pop-up "You can take the second card out" with the
  card-out mark and the tab's page for it below; "refused eject busy" (a
  program still has a file open on it) a message, "It is still in use, so it
  stays in.", and the card's page again.
- **Games on Both Cards**, a recommendation (the sparkle, shown from 10
  MB, as Unused Art is): the second card's copies of the games the system
  card has too (the same system, the same launch path; the library plays
  the system card's, 11.77), their bytes, and under the list "1
  game is on both cards: this deletes this card's copy. Saves stay." A asks
  as Unused Art does ("Delete Copies on the Second Card", "Delete the second
  card's copy of 1 game the system card also has? 32 MB. The system card's
  copy and its saves stay."), then "Deleting...", then "Deleted. 32 MB given
  back.". Each copy is Delete Game's plan for it on the second card
  (11.31: a disc set's tracks, its art in `.media` beside it, a file another
  game on that card shares kept) held to its folder on that card: never the
  system card's copy, never a save or a state. Read again from both cards
  at that moment. The second card can be ext4, so it can hold links, and a
  link can point at the system card: its games root, a system's folder or a
  game that is a link is never followed, counted or deleted. Each file goes
  only when it is reached from the card's root with no link on the way
  (src/pathat.h), is a plain file or folder on the card's own filesystem,
  and is not the same file as its twin on the system card (device and
  inode); the game's own files go all of them or none, and each is deleted
  by its name in its opened folder.
- A rule, then what is on the card by the list's order (X: Size and A to Z;
  no Last Played, as its games' play time is no shelf's when it is not used
  for games): each system with its home sprite, its size, and under the
  list its games and where they are on the card, "212 games · roms/psx";
  Videos, Music and Audiobooks only when it has them, with their counts;
  and **Other**, "Files no system reads": everything else used on it, another
  firmware's own folders, its BIOS folder, its other partitions and the
  filesystem's tables. A on any of them is **deny**: the second card's
  folders are only read here (a game's delete is its details' Delete Game).
- **Cannot Be Read** *(2026-12-10, my stock R36S card: a damaged exFAT
  whose kernel answers EIO for seven of its system folders)*: when folders
  of the card cannot be read, a rule under what it holds, whatever the
  order, then this row, its value how many ("7 folders") and under the list
  their names, as many as fit on two lines and "and 21 more" after them
  ("gb, gbc, genesis, gx4000, mastersystem, nes, pcengine"). The names are
  the library's own list (src/card2lib.h: the games root and the systems'
  folders it reads that gave an error other than not there, not a folder,
  a link or no memory), so this page and the library say the same. Such a
  folder is never a system's row with nothing in it, and its bytes are
  Other's; the walk never takes a folder it could not list as empty (it is
  listed again at the next walk and never kept in the cache). A on it is
  **deny**, with a pop-up that says why: "The card has errors. Check it on
  a computer."
- **Repair** *(2026-12-10, after the device test: in rc1)*,
  right after Cannot Be Read, only where the card is damaged: folders cannot
  be read, or its check found errors (cardslot's check after its last
  repair, else the one at its read). Never on the System Card's tab, never
  on a sound card. Its caption "Fixes errors in the card's own records". A
  asks as Delete Game does, Cancel first (it loses what no press brings
  back): "Repair the Second Card", "It fixes the card's own records, so the
  folders can be read. A few damaged files may be cut.", Cancel and
  **Repair**. Repair: everything of the launcher's that has the card open
  lets go of it (`card2_let_go`, as for Eject), cardslot is asked "repair"
  on its FIFO, and the page stands under "Repairing..." (Eject's message)
  while cardslot unmounts the card, runs the filesystem's own repair
  (fsck.exfat -p, fsck.fat -a, e2fsck -p), checks what is left and mounts it
  again, and until the page has read the card again (its walk ended,
  `st2_walks`): the state followed, never a time. Then "Repaired. Every
  folder can be read."; or, something still wrong, "Repaired, but some of
  it is still damaged.", with "3 folders still cannot be read." when some
  still cannot be read. Refused, a file still open on the card: "It is
  still in use, so it was not repaired."; refused otherwise: "It could not
  be repaired.". **Why it is asked and never done by itself**: a repair
  can cut a damaged file, so the second card is never repaired at a start
  or when it is put in (its check there only reads), only here, asked.

Its bar has the parts it has: **Games**, **Art** (the systems' `.media`),
**Media** when it has Music, Videos or Audiobooks, and **Other**; its saves
and states are the system card's, always (no Saves or ZyperOS part).

**The Second Card's tab with nothing to measure**: the card's mark at 96 in
**text-dim** (y 348), a line in **menu** **text-soft** (cap y 450) and one
under it in **meta** **text-dim** (cap y 520, two balanced lines 44 apart),
and at the foot B **Back** and L1 **System Card** (`ds_page_foot`). As
cardslot's state says:

| State | Mark | Line | Under it |
|---|---|---|---|
| no card in the slot (or no cardslot) | card out | "No card in TF2" | "Put one in to see its room and its games." |
| ejected | card out | "You can take the second card out" | "To read it again, pull it out and put it back." |
| reading | card | "Reading the second card" | "Its page comes as soon as it is read." |
| checking after a power cut | card | "Checking the second card" | "It was not ejected before the power went. A big card can take a few minutes." |
| unreadable, or its mount failed | card | "This card cannot be read" | "ZyperOS reads cards formatted as exFAT, FAT32 or ext4." |
| lent to Flash Drive | card | "Flash Drive has the second card" | "It comes back here when Flash Drive ends." |

The card pulled out or put in while the page is open: the tab follows the
state (its rows from the top for another card); the pop-ups that say so are
the library's (11.77), when the home comes back.

**Measuring the second card** (`st2_*`, src/storage.h): the same walk with
the same rules - allocated bytes, a thread at the lowest priority, only
while its tab is open, never under a game - with a memory and a cache of
its own, `ZYPEROS_SHARED/storage-<serial>.cache` by its filesystem's serial,
so a card put back opens at once with its own numbers and never another
card's. Its systems are where the library reads them (src/card2lib.h's
listing: its `roms/` or `Roms/` folder in any case, else its top; a
system's own folder while it has games, else its EmulationStation folder
with the most), whether or not its games are in the library. Its first walk
is the system card's first walk: Zyper over "Measuring the card".

Host shots: `--storage main|system|art|states|delete|done|first|music|videos|books|media-delete|videos-delete [ROW]`
and `--storage-sort size|az|last`, on a stand-in card of 128 GB nearly full;
on a handheld with two slots (`--device r36s`) `--storage card2 [eject|both|system|other]`,
`card2-off`, `card2-both`, `card2-ejecting`, `card2-busy`, `card2-out`,
`card2-ejected`, `card2-reading`, `card2-checking`, `card2-unreadable`,
`card2-held`, `card2-first` and `card2-pop-joined|left|ejected`, on a
stand-in second card of 256 GB from ROCKNIX, and `--press l1|r1` with
`--shot-at` for a turn; on a handheld with one slot each is the page as it
was. `tools/storage-shots.py` takes them all in both themes and every
language. The numbers, the cache, the media pages' rows and their deletes,
X's orders, the second card's numbers, cache and Games on Both Cards, the
tabs' turns and ends, and MENU's row with both cards are held by `make
check-storage`; the tabs, Use for Games and Eject against a stand-in
cardslot (its state file and FIFO) in the real launcher by `make
check-storage-walk`; what fits, in every language, by `make check-i18n-shots`.

---

### 11.33 Install PortMaster

The Ports shelf installs the official PortMaster (portmaster.games) when it
is not on the card (src/pminstall.h). It is the shelf's own entry and System
Update's page (11.17) with its own words, and its own art.

- **The art** (`res/portmaster/`, copies of the system art's
  `res/system-art/original/utility`), drawn for ZyperOS, with no part of
  PortMaster's logo or any brand's art: a dock crane lowering a game
  cartridge (ZyperOS's lime label with a gear, gold contacts at its foot)
  onto a stack of shipping containers in Ports' pink, blue and teal, on a
  quay over the water, in the home's pixel art. **The cover** is 512 by 656,
  a generated card's size, with its corners and the band of Ports' color
  across the top, so it stands in a row of generated cards as one of them;
  one file a theme, as a generated card is: its sky is the card's slab, with
  the sun in Beard and the moon in Salt & Pepper; the crane, the cartridge
  and the water are the same in both. It is the entry's cover on the card or not, on the Ports
  shelf, Favorites, any order of either and the port's loading screen, in
  place of box art: a scrape skips PortMaster, and its details have no Box
  Art row. MENU > Storage's Ports page lists games as words (11.32), so it
  has no picture there. **The icon** is the crane, cartridge and containers
  on a piece of quay with nothing behind them, on the Install PortMaster page
  where System Update's has Zyper, at 0.8 of its 256 square. *(2026-11-08: I wanted
  PortMaster to have art of its own in ZyperOS's style.)*

- **The entry** is PortMaster's, `Roms/Ports/PortMaster.sh`, on the Ports
  shelf whether it is on the card or not, wherever the card's ZyperOS has
  the installer (the Pixel 2): the same name, cover and favorite before and
  after, so installing it changes no place on the shelf. While it is not on
  the card, A's hint says **Install** and the line under its name **Not
  installed** (11.1's line, its first part). A shelf with nothing but this
  entry is still no game to the empty home (11.19) and to Random Game.
- **The page**, A on the entry: heading **Install PortMaster**; "PortMaster"
  in **title** where the versions go; under it the facts, "By the
  PortMaster team", or the version while it works; two
  points where What's New goes, what PortMaster is and that some ports need
  a game you own, kept up while it looks, downloads and unpacks; where the
  bar goes, "It downloads from GitHub over Wi-Fi." or, with no way out,
  "Connect to Wi-Fi to download." and no A. The keys are **Install**
  (Try Again after a problem) and **Back**; while it works only **Back, it
  goes on**, as System Update's download goes on.
- **The bar** is System Update's: "Downloading" and "9.8 of 24 MB", then
  "Checking the download" full, then "Unpacking" by bytes.
- **Done:** "Version 2026.06.23-0015 · installed", two points (it is on the
  Ports shelf; open it to get ports, it updates itself), **Open PortMaster**
  and **Back**. The shelf's hint says Play from then on.
- **A problem** is said in full where the points go, as System Update's
  (no GitHub, a download cut short, a checksum that does not match, a full
  card with the room it needs, a card that refused a write, a release list
  that makes no sense, a stop), with Try Again. A system with no Python
  (from before PortMaster could run) says to update it in MENU > System
  Update, and has only Back.
- **From the card, with no Wi-Fi:** when one of PortMaster's own release
  files is in `Roms/Ports/PortMaster-offline` (`Install.Full.PortMaster.sh`,
  `Install.PortMaster.sh` or `PortMaster.zip`; ZyperOS Installer's
  "PortMaster for use without Wi-Fi" puts the first there, File Transfer
  can too), Install takes it instead of the download, network or not, and
  needs none: where the bar goes, "It installs from the PortMaster file on
  the card." and **Install** with no network. Its bar: "Reading the file"
  by bytes (the file read once, its MD5 checked on the way), "Checking the
  file" full, then "Unpacking" by bytes, PortMaster and the runtimes the
  full file carries. A file cut short, damaged or not PortMaster's says so
  in full ("Copy it again"), and nothing was installed. The file stays on
  the card after the install, for a Reinstall with no network.
  *(2026-12-03: players with no Wi-Fi on the handheld asked for it on the
  Discord.)*

- **Reinstall PortMaster** is the same page with its own heading, for a
  PortMaster that is on the card (`pm-install.py --reinstall`): a fresh copy
  of the latest stable release, the ports beside it and their saves never
  touched, its runtimes (`libs/*.squashfs`), downloaded themes and waiting
  autoinstall zips kept, its settings (`config/`) started over. The offer
  names the version on the card and has two points (what stays, the
  settings start over), **Reinstall** and **Back**; then the install's bar,
  "A fresh PortMaster is on the card." and **Open PortMaster**. A reinstall
  that fails or is cut off leaves the PortMaster that was there, and the
  page names it. It opens from a **Reinstall PortMaster** row on
  PortMaster's details page (**X**), where another game's page has Cover and
  Video, above Delete Game; and A on the entry while a reinstall still runs
  opens it again rather than a PortMaster about to be swapped.
  *(2026-11-12: a player's PortMaster closed at every start after its own
  update and a few ports, with no way back but deleting it.)*
- **A PortMaster that closed with an error** opens this page by itself when
  the launcher comes back (launch.sh's `/tmp/zyperos_pm_ran`, its log read
  by `pm_failure`): the problem in full where the points go ("PortMaster
  closed with an error. Reinstall it to fix it: your ports and their saves
  stay."), the line of its log that says how where the bar goes, in
  PortMaster's own English, and **Reinstall**. An error is its program
  killed by a signal, a fatal Python error, an exception nothing caught
  with no more than a few lines after it in the log (a traceback it logged
  and went on from is none), or no display; and a start that left no log
  and ended within 20 s.
- **Before each start**, the launcher removes a file of PortMaster's
  `config/` that a cut-off write left (empty, cut short, zeros: the whole of
  the ones up to 256 KB checked, the ends of the bigger), and its settings
  with a cut-off source list; PortMaster makes them again. Its stable
  release 2026.06.23-0015 never starts again with a cut-off
  `runtimes.json`. And launch.sh puts PortMaster's own `PortMaster.sh` back
  over the shelf's each start, as PortMaster's update replaces only the
  folder's copy on a system it has no layout for.

Host shots: `--portmaster [running,nonet,nopython,installed,repair,failed,card]`,
the page as the file ZYPEROS_PM_STATUS names says (`failed` with the log
line ZYPEROS_PM_WHY gives, `card` with PortMaster's file on the card).

### 11.34 Cover and Video

A game's details (X on the shelf) have **Cover and Video** where Get Box Art
and Replace Box Art were, and it opens a page of its own: the cover on the
shelf beside what the sources offer, each named with its source, picked with
the d-pad and A; and the game's video snap. *(2026-11-09: until then
it was only 'Trocar capa', which did not say what the cover changed to, let
no one pick, and said nothing of the video preview. Approved
as mocked the same day, with libretro asked first and one level of undo.)*
The row is live with no network too, since what is on the card still works
there; its value is what is missing, "no cover" or "no video", and none when
both are there. PortMaster's entry, whose art is its own (11.33), has no row.

**The page** is a full page on **ground** under the top bar (11.12), the
game's name in the bar's row between the clock and the marks, as a video's
title is (11.14), sliding when it is longer. A base, as Storage's page is
(11.32): the details panel leaves over it, and a question opens on it.

- **Now**, the heading in **meta** **text-dim** at x 64, cap y 116, and the
  cover the shelf shows in a 264 x 232 box standing on y 384, in its own
  shape, never stretched; under it at cap y 420 its source ("libretro",
  "ScreenScraper", "SteamGridDB") when the card knows it, "No cover yet" with
  the generated card (11.1) when there is none.
- **Found**, the heading at x 352, and at its right the count, "1 / 9", or
  while a source is asked, "Asking ScreenScraper" in **text-soft** with the
  status corner's three dots (11.12); the source's name alone where the
  words would meet the heading. Under them **the strip**: the focused
  picture in a 264 x 232 box with an **accent** ring 7 out and
  **focus-small**'s lift, the others at three quarters and a little faded,
  24 apart, one before the cursor and as many after as the screen holds,
  every picture standing on y 384. A picture still coming is its place, a
  **raised** card. Under the strip the focused one's kind and region in
  **menu** **text** at cap y 420 ("Box Front · USA"; in **meta** where
  that does not fit), and its source in **meta** **text-dim** at cap y 462
  ("SteamGridDB · Midgarsormr", the artist's name dropped where it would
  meet the hint), with A's glyph and **Look Closer** at the right.
- **Before**, first in the strip after a change: the cover there was, with a
  **Before** chip (a **surface** chip with its **edge**, **radius-chip**,
  29-unit words); A on it is **Put Back**, at once. A picture the same as the
  one on the shelf carries a **Now** chip.
- **Look Closer** (A on a picture): the picture as large as fits 592 x 488
  at x 368, lifted, Now beside it at its own size with a chevron between;
  its kind and region in **menu** **text** centered under it at cap y 640,
  its source and "4 / 9" in **meta** at cap y 682; B's **Back** at the
  left and A's **Use as Cover** at the right of the foot, cap y 724.
  Left/Right go through the pictures there. The small copy stands in, with a
  bar under it, until the whole picture has come. A makes it the cover; the
  page comes back with it as Now and the one there was first, as Before.
- **The video**, under a 2-unit **edge** rule at y 488: **Video** in
  **meta** at cap y 524, its picture in a 256 x 192 tile at x 64, y 552, in
  its own shape, with the shelf's play mark (11.19) while the cursor is on
  the strip; it plays muted while a video row has the cursor. Its rows from
  y 504, x 344 to 960, as a menu's: **Watch** ("12 s"), **Replace** (the
  size on offer) and **Delete** (its size) for a game with one;
  **Download** for one with none. A row's value falls to **meta** where it
  would meet its label. With no video, the tile says why in **meta**:
  "No video", "Looking it up" while ScreenScraper is asked, "None found";
  while one downloads, a bar under the tile fills and the row says "1 MB /
  2 MB". **Watch** plays it on the whole screen under the top bar, with its
  sound (none while MP4 plays music), B's **Back** at the foot. **Delete**
  asks first, as 11.31's question does.
- **No network** (Wi-Fi not connected, which on a Pixel 2 with no adapter is
  always, though its USB cable's network is up; or every source asked gave no
  answer): where the strip would be, "Connect to Wi-Fi first." in
  **menu** (on two lines where one does not hold it) and "Or add covers from
  a computer with File Transfer." in **meta**, Zyper at the right under
  them. Before still shows and still puts back.
- **The video's rows** are only the ones that work: Watch and Delete with a
  video on the card, Download (Replace, with one) only while ScreenScraper
  offers a video or one is coming (2026-11-09: Download stood there with
  nothing to download). With no rows, the empty tile says "No video", "None
  found" or "Looking it up", and a line in **meta** where the rows would be
  says why: no Wi-Fi, ScreenScraper not linked (and where to link it), or
  ScreenScraper has no video of the game.
- **Nothing found**: "Nothing found." and a line a source in **meta**,
  "libretro · no match", "ScreenScraper · unknown game", "SteamGridDB · not
  linked" (or "no answer"), with Zyper.

Up and Down go between the strip and the rows, the strip one stop above
them; Left and Right move along the strip, stopping at its ends (11.3's
rule). B leaves Look Closer, then the page. The cursor opens on the strip,
or on the video's first row when there is nothing to pick (no network and no
Before).

**The sources**, asked when the page opens, one request at a time (net.c's
one slot), each answer appended so no picture moves: **libretro** first,
needing no account and answering at once (its box, title screen and
screenshot, by the game's name, else by its catalog's, as a Box Art run
matches); then **ScreenScraper** with an account, one lookup that also
keeps the game's text and offers its box in three regions (the shelf's order
of regions), its 3D box, title screen and screenshot, and its video snap;
then **SteamGridDB** with a key, three of its covers. ScreenScraper's
pictures are each a request on the account, so only the small copies of the
pictures on screen are fetched (at most 256 across), and the whole (512) only
for Look Closer; libretro's come whole with the answer. They land in RAM and
are decoded off the frame (src/mediatex.h).

**On the card**, the cover is `.media/<name>.png` as before; Use as Cover
copies the picture in beside it and renames it over, the one there was
renamed to `.media/.before/<name>.png` first; Put Back swaps the two. Where
each came from is kept in the library database (src/artsrc.h), and a Box Art
run records its covers' too. Delete Game takes Before with the game (11.31),
Storage counts it as the game's art and as unused art once the game is gone
(11.32). The video is `.media/<name>.mp4`, downloaded beside it and renamed
over only once it starts as an MP4 does.

Host shots: `--media page|look|video|videoget|fetching|offline|nothing|after|novideo|delete|failed [TILE]`,
`--media live` (the real sources for the game under the cursor, over the network, then the page; never in a check),
from a fixture, with `--media-art DIR`'s pictures (now.png, before.png,
c0.png..., snap.png) or the generated card; `--info-art`, the details as for
a game with a cover and no video.

### 11.35 File Transfer's heading and steps
The transfer panel (11.3) of USB and Wi-Fi File Transfer, 2026-11-10. Its
heading, in **label** **text-soft**, has the handheld's name on the network
beside its address and the PIN. The address comes first, over the cable as
over Wi-Fi, and the name beside the PIN: "192.168.1.42" over "PIN 4071 ·
zyperos.local", or on the cable "10.42.99.45" over "PIN 4071 ·
pixel2-4f2a.local". Over Wi-Fi anyone on the network could
answer for a name, and what a person types should come from the handheld's
own screen. Over the cable the name came first until 2026-11-23, but
Windows does not resolve it there (Discord: Edge, Chrome and Firefox could
not open http://zyperos.local over the cable, and the address could), and
the address works on every computer (`make check-xferway`). With a port
other than 80 both carry it. Where the PIN and the name do not fit one line
of the steps' heading (Chinese, with the cable's own name), the PIN moves up
beside the address and the name has the line under it, so neither slides,
as the hotspot's heading does. On the cable the address and the name are
the handheld's own (2026-12-04, src/cableid.h), made from a SHA-256 of its
chip's serial, so the serial cannot be read back from them: a /30 in
10.42.2.0 to 10.42.255.255, the handheld first and the computer second, and
the device's id with four hex digits of the hash ("pixel2-4f2a.local"). Two
handhelds on one computer have two addresses and two names. Every handheld
answers zyperos.local on the cable too, but with two on one computer that
name reaches only one of them, so the screen shows the handheld's own. The
own name is the cable's alone: on Wi-Fi a name that is the same on every
network would let others on a shared one follow the handheld, so there the
name is zyperos.local, probed for and given up after three taken, as
before. With no name (multicast DNS did not start, or gave the
name up) or no link (the heading then says "Cable unplugged" or "Wi-Fi went
away"), the heading is the address over the PIN.

**The way in** (2026-11-12: until someone gives the PIN, the address
and the PIN at full size in the panel; the stats only once someone has come
in). Until someone has come in (a browser gave the right PIN, or, over
the cable, an SSH session opened), the panel is not the stats but what to
type, at full size. In a header of 352 under no heading: the screen's name
in **meta** **text-dim** where a heading would be; the first thing to type
in **title** **text**, a step down to **label** and then **menu** where it
does not fit whole (a port on the name, a long address), and sliding past
that, never cut; the other way to reach it under it in **menu**
**text-soft**; "PIN" in **meta** **text-dim**; and the PIN as one key a
digit, 80 by 96, a **raised** fill in an **edge** frame (DS_FRAME) with
DS_RADIUS_KEY, the digit in **title** **text**, as the page's four boxes
take it. The order is the heading's: the address first and the name under
it, over the cable as over Wi-Fi; over the cable the name is written with
http://, "http://pixel2-4f2a.local", so a browser opens it rather than
searching for it (the heading writes it bare: with http:// it did not fit
beside the PIN). With no name the address is alone. Under the header one live row
says where the link is (**Cable** "unplugged" or "waiting", **Wi-Fi** "not
connected", **Address** "waiting", **Browser** "waiting", or **PIN**
"waiting" once a browser has the page), then the rule and the key legend
(11.4), "B: Close". On a port that is a host from the start (the R36S),
over the cable, once the computer has taken the link and until someone
comes in, Web Portal or Flash Drive (11.18) is up in the place of the
loading bar, the way in or a stalled step's hint, until it is answered.

**Connecting** (2026-11-12: USB File Transfer takes a while to start, so it
shows that it is loading). Over the cable the address and the PIN cannot work
until the computer has taken the handheld, opened its network on it and
taken its address: a few seconds, and more the first time Windows sees it.
Until then, on a device that can see those steps (the Pixel 2), the way in's
panel says so in the same place and size: the screen's name, "Connecting to
the computer" in **label** **text** (**menu** where a language's words do not
fit it whole) with its cap centre 160 down the header, and under it a
**bar** 420 wide at 232 on **track**, filling with **accent-ink**, a third
for each of the three. While one is waited on, its third creeps toward three
quarters of the way, 63% of that in 3 s (never the whole: the computer has
not done it yet); no computer, or one waiting for power, does not creep.
The fill eases up in 150 ms and drops at once when a step is lost (the cable
out). The step row under the rule says which step it is on. Once the address
is in, the bar runs to its end and the way in takes its place. On a handheld
whose USB port is a host until File Transfer holds it (the R36S, its
`plat_usb_port`'s `cable_hint`, src/usbport.h), one short line under the
bar says which cable works, "Use a USB-A to USB-C cable." in **meta**
**text-soft**, its cap centre 286 down the header (two balanced lines only
where a language's words do not fit one): a USB-C to USB-C cable meets that
port's power side and the computer waits (`--hare-cable-note`).

**The link at the open, and after it.** The open asks for the link and makes
it fresh when it is not whole or the computer does not answer over it
(`plat_cable_reconnect`, src/cablefresh.h: a Mac once dropped the handheld
while the controller went on saying "configured", 2026-10-08). That is for
the cable as the screen finds it. The steps only say where the link is; a
computer that comes onto the cable after the open has its link looked at as
Developer Mode's is at a plug (`usblink_transfer_watch`, src/usblink.h): 3 s
after it came (`USBLINK_SETTLE_MS`), a link it took is left alone, and one
it did not take is made fresh, once. On my Pixel 2 with a Mac (1.1.1-rc.10,
2026-12-04) the cable went in a second before the screen opened: the Mac's
port first took the sink side, usbrole made the handheld's port a host a
second after the open and the open's fresh link went in that moment, and
when the Mac came back as a computer the step stayed at **Cable** "waiting"
(a computer, the link not taken) for 37 s, until the screen was closed and
opened again. The port a host ends a computer's session, so its coming back
is a new plug. Never a loop: a fresh link the computer does not take is the
last until it takes one, since where the computer is read from the
controller's own state (the R36S) the fresh link makes it go and come back;
where the controller cannot tell (the Brick, the Smart Pro) a computer is
one that already reset the bus, so there is nothing to make fresh. While
the screen is open the plug is its watch's alone, Developer Mode's look
behind the shelf included (`make check-usblink`).

The hotspot screen (11.16) keeps its code, network and password and PIN
until someone comes in; it is its own way in. **Starting the hotspot**
*(2026-12-03: as the cable does)* is the same panel and
bar: "Starting the hotspot..." over the bar, a third for each of its steps
(the Wi-Fi going off where it was on, the radio coming on, the network
coming up), each creeping as the cable's do, and **Network** "Starting"
under the rule. It is up within a second or two; once it is, the bar runs to
its end and the hotspot screen takes its place, the code only then, so a
phone that scans it at once can join. A start that fails says "Could not
start the hotspot." and closes, as before. Until 2026-12-03 the screen
waited on one still panel for all of it.

Once someone has come in, the news, and it stays when every browser
leaves: the way in comes back only when the screen opens again, with a new
PIN. The news is Flash Drive's page (11.18), not a panel *(2026-11-13: the
same upload and download news in Wi-Fi File Transfer as in Flash
Drive)*: the panel is at most 648 tall, and over
the cable its heading and rows already took 487 of it, so Flash Drive's
tiles did not fit beside them. It opens, closes and is kept for its way out
as the hotspot's screen is (PANEL_MOVE), the whole screen being the panel.
Its top is Flash Drive's, the page frame of `src/ds/page.h` (section 15):
Zyper (124) at (123, 168), and beside him at x 208 the two-line heading
above (DS_HEAD_TWO), its first line in **title** **text** and its
second in **title** **text-soft** (**label** where a line does not fit
whole, sliding past that, never cut). Then Flash Drive's two tiles where it
has them, drawn by the same code (ud_tile): **Download**, to the card (a
browser's upload), and **Upload**, from it (a browser's download), each with
its mark, its speed once a second and its total since the screen opened, in
Flash Drive's words, units and rules (1000-based, "0 MB/s" when still). A
file's bytes only, as the side lights count them (11.27): the page's own
lists and covers are not a transfer. A way that moved in the last 2 s has
its mark in **accent-ink** and keeps its speed through a pause between two
files. What Flash Drive cannot know, File Transfer shows: while an upload of
a known size is on its way, a **bar** at Download's foot (22 up from the
tile's bottom, the tile's padding in from each side) on **track**, filled in
**accent-ink** as far as it has come; and where Flash Drive's eject line is
(592), **Now** and what happened ("receiving Tobu Tobu Girl.gb", the file's
name), the label **text-dim** and the value **text-soft** in **meta**; at
640 **Browsers** and, over the cable, **SSH** on one line, a dot between
them; and B's hint at the foot (720) as Flash Drive's: "close", "keep going
or stop" while files move, "hide" while it closes after the file on its
way. Either line slides where it is too long. The In / out row is gone: the
tiles say it. Play after this file's wait (11.23) is the same page, its
heading the screen's name and "Finishing Tobu Tobu Girl.gb..." where the
news is, B "back to the shelf". On the hotspot the code goes and the heading
is the network and its password over the PIN, for another phone to join;
where the two do not fit one line (Chinese), the password moves down beside
the PIN, so neither slides. Host shots: `--hare ADDR WHO FILE --hare-move
idle|in|out|both|closing|finish|gone` (`cable` for the cable's own address,
with SSH),
and `--hotspot ... --hotspot-in`.

**The steps.** A step before the browser that waits too long (the cable 5
seconds with no computer and 10 with one, the address 10) means the address
cannot work yet, so its hint takes the way in's place: under the two-line
heading the steps of the connection as the handheld sees it
(src/linksteps.h), over the cable **Cable**, **Address** and **Browser**,
over Wi-Fi **Wi-Fi** and **Browser**. A step that is done has MENU_TICK as
its value; the step waited on is a live row, its value "waiting" (or
"unplugged" for a cable with no computer, "not connected" for no Wi-Fi);
under it the hint, one sentence saying what to do about that step, in
**menu** **text-dim**, centered and balanced onto at most three lines, in
place of the other steps, then the rule and the legend. Three steps and a
three-line hint do not fit under a two-line heading, and a hint is about
one step. The hints name the things a person can act on: another cable or
port, a USB-A to USB-C cable (for a computer that did not connect, 11.36),
Windows' Device Manager and its Network adapters, a VPN or proxy. A
browser that does not come has no hint: the way in already shows what to
type, at full size. The way in comes back as the step moves on, and the
steps come back if the cable or the Wi-Fi goes before anyone came in.

Host shots: `--hare-steps usb|wifi STATE [noname]`, STATE one of unplugged,
taking, opening, nocomputer, noanswer, nodriver, address, noaddress,
browser, nobrowser, waits, replug, nonetwork and pin (a stalled step shows
the steps; over the cable a step before the browser shows Connecting, its
step waited on for 1.5 s; the rest the way in); `--hare-addr
ADDR` for the way in's address (a long one, for the fit); `--hotspot SSID
PASS PHONES NOW --hotspot-in` for the hotspot after someone came in.

### 11.36 What did you plug in?
The question the shelf asks when something on the Pixel 2's USB port wants
power and gives none (plastron's usbrole, src/usbpower.h), 2026-11-10: a
USB accessory (headphones, a Wi-Fi adapter, a keyboard), a computer
whose port took the sink side, or a phone, which the handheld cannot tell
apart without powering it. A list since 2026-11-13 (a better design for
the What did you plug in screen; three tiles 272 wide left USB
Accessory's examples three lines and the other two none): heading **What
did you plug in?** over its rule, then three rows the panel's width (the
screen's insets), as a phone's "Use USB for" is, each **raised**
(**accent** when focused) with **radius.card**, 100 tall at least: its mark
(64) centered in a 96 square at the left in **text-soft** (**on-accent**
focused), and beside it its name in **menu** **text** over what it does in
**meta** **text-dim** (both **on-accent** focused), one line, two where a
language needs them: **USB Accessory**, headphones, "headphones, Wi-Fi,
keyboard"; **Computer**, a laptop, "files, or the card as a flash drive";
**Phone**, a phone, "its internet, or files in its browser". Up and Down move (Left
and Right too, as the tiles did), so the button hints (11.4) are "A Choose
B Computer", as a menu's. It starts on Computer, so a quick A or B never
powers a computer. Host shot: `--usb-power [0|1|2]`. Asked once per plug, two seconds after usbrole says it may be,
over the lit shelf, never over a game (a plug made in a game is asked about
back on the shelf); it goes by itself when the plug stops wanting power.
Every plug is its own: nothing carries over from the plug before, however
soon (a cable swapped for an adapter in a second, 2026-11-10). One thing does: an accessory powered when the handheld turns off is
powered again at the next start, with no question, when it is the first
plug and there from the start (usbpower_resume; the handheld cannot see
what happened while it was off, so a computer put in its place gets the 2 s
Automatic gives one). And a question that comes by itself, this one or
Computer Connected (11.18), came while the player was pressing through the
menus, and a press meant for them answered it (Discord, 2026-11-11): a
button that was down as it appeared counts only once let go and pressed
again, and so does one pressed in its first half second; after that a
press answers at once, POWER always. Its button hints show from the half
second, their room kept.

**Phone.** A phone takes the side that waits for power at every plug: its
port prefers it, where a computer's takes either at random (an iPhone
and an Android phone, 2026-11-13: Computer, then the replug message, again
and again, for good). The handheld has no Type-C controller and no USB Power
Delivery, so it cannot ask the phone to swap, and on a USB-C to USB-C cable
a phone is always the device; Android's "USB controlled by: This device" did
not swap either (an AYN Thor, 2026-11-13). But powered, a phone is on the
handheld's bus as a USB device (the iPhone, 05ac:12a8 "iPhone"; the Thor,
18d1:4e11), so the handheld is its host, and a phone's **USB tethering**
makes it a USB network device that shares its network over the cable
(src/phonelink.h). So Phone powers it as USB Accessory does and puts up the
phone message, the replug message's slab with the phone mark under
**Phone**: "On the phone, turn on USB tethering (Settings, Hotspot and
tethering). The handheld then goes online through the phone.", and under it, where
Computer's cable line goes and up to three lines, "No USB tethering? Use
Wi-Fi File Transfer, or a USB-C to USB-A adapter on the phone for Flash
Drive." Some Android devices have no USB tethering at all (the Thor offers
it neither in Settings nor in its USB notification, 2026-11-13), and Flash
Drive needs the adapter on any phone (the phone is the device here, never
the computer that opens a drive). Its driver (rndis_host for Android's
RNDIS, cdc_ncm or cdc_ether for NCM and ECM; plastron's modules) is loaded by usbrole by the phone's alias;
the launcher renames its interface `phone0` while it is down (the kernel
named it `usb0` when that was free, and USB File Transfer's gadget needs
that name), brings it up and asks the phone for a lease with udhcpc, as
Wi-Fi does (its default route through the phone too: the clock syncs). With an address the phone message goes (phonelink_new, once a link), and
the top bar's link mark (11.12) says the handheld is online through the
phone. **USB File Transfer** does not open by itself on it (#481,
2026-11-30: it opened over the shelf when the phone only shared its
connection, and read as if the phone's browser were the only way to use
it): MENU's row is **USB File Transfer** while the phone's link has its
address, and opens it there, its way in the address the phone gave in
**title**, "in the phone's browser" under it where the cable's shows the
name (no mDNS there), and the PIN; no steps (the link is there before it
opens), no SSH. Only for the plug answered Phone: a USB network on a plug
powered as USB Accessory or by Automatic gets no lease by itself (anything
can say it is one). An **iPhone** shares its network over USB only with
a computer it trusts (paired, through Apple's usbmuxd; Linux's ipheth answers
nothing until then), which the handheld cannot be: once the bus shows one
(Apple's and not "Mac", phonelink_is_iphone), its own message takes Phone's
place: "An iPhone can't open the handheld's files on a USB-C to USB-C cable.
Use Wi-Fi File Transfer, or a USB-C to USB-A adapter on the iPhone and a
USB-A to USB-C cable." (no smaller line: it names the adapter). The phone's
messages stay while the port powers the phone, whose power reading is then
the port's own, and go with the cable out, another plug, power in while the
port is no host (usbpower_said_ends), or the phone's network having its
address. In **menu**
up to four balanced lines, else in **meta** up to six. Never on Automatic,
which powers a phone as any plug and asks nothing. Host shots: `--replug
phone|iphone`, `--hare-steps phone browser`.

**A port that is a host from the start** (src/usbport.h: the R36S's) powers
whatever is plugged in, a phone too, and asks nothing, so no plug there is
ever answered Phone. Its phone's tethering is asked about as it comes
instead, over the shelf as the other questions are (never over a game), with
the two-answer panel (11.3): **Use the Phone's Internet**, "The phone on the
cable is sharing its internet. Go online through it?", **Cancel** (where the
cursor starts, and B's) and **Go Online**. Once for each network interface
the kernel makes for it: a phone whose tethering goes off and on again makes
a new one and is asked again; Cancel leaves that one as it is, no lease and
no route. Go Online does for it what Phone does for a plug: renamed `phone0`,
brought up, a lease asked for, and the client gone with it. Another ZyperOS
handheld's gadget on the port (its maker "ZyperOS", phonelink_is_handheld:
the Link Cable's other end, whose network its own screen takes) is never
asked about. Host shot: `--ask phone-net`.

**The phone's internet.** The phone's lease gives the handheld a default
route through the phone (udhcpc's default script; the Pixel 9 Pro XL's,
2026-11-13: 10.44.47.242/24, default via 10.44.47.248 dev phone0), so a
phone's tethering is a way out to the internet as Wi-Fi is. One rule says so
for every fetch, net_internet (phonelink_way_out): Wi-Fi joined, or a
default route on a link other than lo; never the USB cable to a computer,
which gives the handheld no route (it leads nowhere, 2026-11-09). It gates
MENU > Downloads, a game's Cover and Video, Box Art, Album Art, Achievements,
System Update and PortMaster's install, and with no radio Achievements, Box
Art and Album Art come back while it holds (sys_ui.online). The phone may be
on mobile data: when the route out with the lowest metric is phone0's
(metered), nothing large starts by itself. System Update still looks, as
that is small, but a download cut short waits for A (su_auto_step). Closing USB File Transfer (B) leaves the link, its lease and its route
(xfer_stop never touches phone0). The rows keep "needs Wi-Fi": with no radio and no tethering they are not
there at all.

**The phone charges from the handheld** while it is on the cable, which a
player found backwards (#481: the phone's battery is the bigger one). It
cannot be helped from here: the phone takes the side that waits for power,
so the handheld is its USB host, and the host powers the bus (dwc2 turns on
the RK817's boost, `otg_switch`, the device tree's `vbus-supply`); without
VBUS the phone drops the link (a USB device pulls up only with VBUS, and a
Type-C sink detaches when it goes). Giving power the other way and keeping
the data roles needs USB Power Delivery, and the handheld has no Type-C
controller; the RK817's boost has a voltage and an on/off switch and no
current limit to set. So nothing changes on the device: the guide says why
the phone charges, and that a charge limit on the phone keeps its battery
from filling up. *(My pick in the phone tethering lab, 2026-11-30, over a
boost lowered to 4.7 V by guess.)*

**Asking again.** While a plug waits for an answer (put off, made in a
game, Computer by mistake), the corner shows the USB plug mark (11.12) and
MENU's first row is **USB Device**, value "choose": A asks the question
again for the same plug, no replug needed. Both go when the plug ends or is
powered.

**The setting.** MENU > **USB Accessories**, under File Transfer, Ask (the
default) or Automatic, stepped round as Clock is, as on a phone's USB
preferences. Automatic: usbrole powers a plug that has waited 2 s, under
every safety rule, and the question, the mark and USB Device are never
shown. Chosen, it says once, as a message of up to four balanced lines,
what it does and its one risk: a computer that has not connected yet gets
about 2 seconds of power before it is seen (on the bus, "Product: Mac") and
the port goes back for the rest of that plug. A computer seen pauses
Automatic until the port has rested empty 3 s or the player answers: a plug
meanwhile gets the question and the replug message (the Mac's port dropped
and came back half a second after each feed, and was fed every 4.5 s, on
the device, 2026-11-10). Told to usbrole in
/run/usbrole/mode, as the request is. Host shots: `--usb-menu
[auto|said]`, with `--status ... usb=on` for the mark.

**The offer.** The same Wi-Fi adapter, plugged in again and again, was
asked about every time (until 2026-11-13, when Zyper learned to remember). So
the player's USB Accessory answers are counted on the device
(`usb_accessory_answers`), and after the second, while the setting is Ask
and the offer was never answered, the shelf offers Automatic once the
accessory has its power (the power waits for nothing): a question with two
answers (11.3), **Power Automatically**, "Power without asking? Automatic
powers what you plug in after 2 seconds. A computer not connected yet gets
about 2 seconds of power.", then **Keep Asking** and **Automatic**, the
cursor on Keep Asking. It comes by itself, so it takes a press as the
question does (a button held through its start, or pressed in its first
half second, counts once let go). Automatic is the setting's own, told to
usbrole. Either answer is kept (`usb_auto_offer`) and it is never offered
again; B, MENU, POWER, Auto Off or a quit answer nothing and keep nothing,
and the next USB Accessory offers it again. *(Until 1.1.0 B was kept for
good as Keep Asking: B never takes an answer that stays, 11.3.)* On the
shelf only, after the question, so never over a game (an answer in MENU >
USB Device offers it back on the shelf). Host shot: `--usb-offer`.

**The replug message.** Computer, B or MENU, and a plug a computer showed
up on (fed by USB Accessory by mistake, or by Automatic), bring up "Your
computer didn't connect. It can take a few tries: unplug the cable and plug
it back in." (a few tries: the two ports settle which side gives power
at each plug, at random, 2026-11-11) over
whatever screen is up, never over a game, and it stays until the plug
ends: the cable out, another plug, or the computer connected. On the launcher it is a slab at
the top under the header, 960 wide at y 104: **surface** with the
**panel** lift, the laptop mark (64) at its left in **text-soft**,
**Computer** in **meta** **text-dim** over the words in **menu** **text**,
up to four balanced lines, and under them, 8 lower, in **meta**
**text-dim** up to two lines, the cable that always connects: "A USB-A to
USB-C cable connects every time." Some computers' USB-C ports take the side
that waits for power at every plug, as a phone's does, and then the tries
never end (a Windows 11 laptop with USB-C cables only, on Discord,
2026-11-13); a USB-A port always gives power, so with USB-A at the
computer's end the handheld gets power and Computer Connected asks at once.
Phone's message has no such line: it names the cable itself. The slab is
drawn by every screen's frame, under the
volume bar (plat_set_overlay), and last on a frame that skipped the bar
(plat_overlay_present); the home's focus frames, which redraw the machine
alone, stop while it is up (it was drawn under the animated machine on the
device, 2026-11-10; tools/home-shot-check.py holds it, `--replug`), and never come on the Brick, whose screen is its window: after a swap the window holds an older page of fb0, and a focus frame over it showed a menu closed a moment ago, flickering (a tester, 2026-11-21; plat_screen_kept). USB File Transfer's Cable step says
it shorter after 5 seconds (11.35), under its "waiting" row, in the
hint's three lines: "Unplug the cable and plug it back in, or use a USB-A
to USB-C cable: it connects every time." The user-facing words never say "power".
*(My wording after the plug test, 2026-11-10.)* Host shots: `--usb-power
[0|1|2|said|phone|iphone]`, `--replug [phone|iphone]`.

### 11.37 Screensaver
After a while with nothing pressed on the shelf, the video snaps of random
games play over the whole screen, one after another, each named; **START**
boots the game on screen, as A on its card would, and any other button goes
back to the shelf as it was. *(2026-11-12: a screensaver of random games'
videos from the collection, where Start on one boots that game.)* Host shot: `--saver [cover]`, with
`--saver-pic FILE` and `--saver-alpha F`.

**When.** **MENU > Screensaver**, on Display after Battery Icon: **off**, 30s, 1m, 2m,
5m or 10m with nothing pressed, Auto Off's ladder, stepped with Left and
Right; **1m** to start with, shorter than Auto Off's two minutes so that a
handheld on battery shows it before it powers off. It starts only on the
shelf, the home or a games shelf, once its delay has passed with no button
down. Never in a game, over a menu, MP4's shelf, its Now Playing or File Transfer, and
not while music plays, File Transfer is on behind the shelf, a long task
runs (11.38) or the Video view plays a snap (11.57: somebody watching it,
whose first press the screensaver would take): the countdown does not run
while any of them does, and a whole delay passes after it ends, as Auto Off's does on the charger. A game,
a menu or any other screen in between restarts it. The charger does not
hold it: a handheld on the cable shows it too. Under 20% on battery it does
not start (src/saver.h).

**What.** The shelf's loop goes on, and where it would draw the shelf it
draws this, so every other thing the shelf does keeps working: the power
button, Auto Off, the dark screen on the cable, a computer plugged in,
px2-open's commands. The picture on **ink**, which both themes keep for
content (MP4's full view, 11.14), as large as the screen takes it, in its
own shape, never stretched, fading up from black over **SAVER_IN_MS**
(400 ms, **out**), shown for 15 s (it loops when it is shorter) and fading
to black over 300 ms (**fade**, linear) before the next. The next is picked
at random from every game on the systems row's menu that has a snap on the
card and on for its console, never one of the last twelve shown; a clip
whose first picture does not come in 4 s is skipped. It is muted always,
whatever Video Snaps' Sound says for the shelf: the snap is asked of the
daemon the shelf's own snap uses (11.19), and a muted one opens no sound.

Two slabs in the notice's shape (11.7, **surface** at 85%, **radius.panel**),
fading with the clip. At the foot, 48 from the left and the bottom: the
game's system in **meta** **text-dim** behind a disc of its mark (as the
rail's), over its name in **label** **text**, as a notice says its heading
over its body, up to the screen's width less the margins, cut with an
ellipsis. At the top right, 48 in: **START**'s hint with **Play** (the games
shelf's word) over "Any other button goes back" in **chrome** **text-dim**.

**With no snap on the card** it shows the games' covers instead, one at a
time, each for 8 s, the cover in its own shape at most a third larger than it
is, on the same ink, as large as it goes in the middle of the screen's
width **without going under either slab**, 12 clear of each (src/saver.h's
`saver_art_place`: the band between the slabs, or the column between them
when that is larger). A snap still plays over the whole screen, the slabs
over it; only a cover keeps clear of them. *(2026-11-23: a tall cover ran
under the keys' slab; `check-saver-place` reads every frame's cover whole and
every snap over the whole screen, three handhelds, eight languages, both
themes.)* A game with no cover is not picked. With neither, **nothing**: it
does not start, the shelf stays as it is, and it does not try again until a
button is pressed.

**Its snaps and covers are the shelf's**: a game's own in `.media`, else
EmulationStation's, by the one lookup the shelf, the details and File
Transfer's page use (src/esmedia.h's `game_media`, asked for a whole shelf
at once by `game_media_listed`): a picture or a video gamelist.xml names,
`./images/...` and `./videos/...`, and EmulationStation's own names in
`images/`, `videos/`, `media/` and the rest. Until 2026-11-23 it read
`.media` alone, and a system whose gamelist.xml named its pictures never
came on (moroboshi69 on the Discord: only his PlayStation did).

**Auto Off and the battery.** It never keeps the device on past Auto Off:
every pass of the shelf's loop asks idle_due before it asks the
screensaver, so Auto Off fires at its own time with the screensaver up as
with the shelf up, and nothing here touches its clock. On the charger Auto
Off's time darkens the screen (11.25), which ends the screensaver. A
delay as long as Auto Off's or longer is never seen on battery, since Auto
Off comes first. Its cost is kept low by what it does not do: it plays muted,
draws a frame only when the daemon has put out a new picture, while a fade
moves, for the volume bar and once a second (a cover is one drawn frame
for 8 s), and ends by itself, until a button, when the chip reports
"Getting hot" (11.23), the battery falls under 20% off the cable, a long
task begins, or - on battery only - it has run for 10 minutes, so a
forgotten handheld with Auto Off at never does not play video until it is
flat.

**Buttons.** START boots the game as Random Game's pick does (pick_launch:
the shelf is put on the game and A's launch runs). The volume and brightness
buttons do their own work and leave it be. POWER powers off as it does
everywhere. Any other button, MENU and SELECT too, leaves, and is spent
doing so: it opens nothing. Nothing is heard. *(Defaults mine: a minute, 15 s
a clip, START and then anything.)*

### 11.38 Long tasks and Auto Off
**One rule.** A job running in the background holds Auto Off the way the
charger does: the countdown does not run while it works, and a whole fresh
one starts when it ends. The jobs: MENU > Downloads' lanes (covers, videos,
names and details, achievements and their badges, cheats; a run of the
Scraper's page, from MENU > Downloads or a console's Box Art, and one behind
the screens, its page closed: 11.19, src/dlq.h), System Update's download,
check of its files and install, PortMaster's install or update (whichever
screen is up, or a game), the library read again (11.79, its tidying too),
the second card read, checked or repaired by cardslot or its games listed,
Storage's walk of a card and its repair of the second, File Transfer's
copies, connected browsers and phones, a Developer Mode SSH session, MP4's
album covers, Sync while it works (files moving, a folder scanned, a
pairing open, a game's start waiting on a newer save or a BIOS file: 11.83,
said by Sync's own pass, so it ends with the work), and music playing
(`idle_due`). The rule is one function,
`long_task_busy` in src/zyperdraw.c, asked by `idle_due` for every screen
and by the game's SETIDLE; a new job is one more thing it asks, or a
`task_note` from its loop (src/taskhold.h), never a clock reset of its own.
A job that is a process or a state of its own is asked (a lock, a run's
flag, a thread's count, each ending with the job); a loop says it each pass
and the note lasts 2 s, so a loop that ends by any road out stops holding by
itself. Which job holds is `task_holding`, where tools/taskhold-check.c
reaches it. Not jobs: System Update's look for a release (a second's
request, made again if cut off, and a fresh countdown each time Wi-Fi
connects would keep a handheld on), a game's first hash for its
achievements and the unlocks sent behind the shelf (seconds, and done again
next time). In a game the Downloads lanes wait, so they do not hold it
there: a download left behind a game is no reason for the game to run
until the battery is flat. The screen is not a job's: the dark on the
charger comes at its time as before, and the lanes go on in the dark. The
battery running flat still ends everything, and the power button
always does. The log says it once when it changes: "idle: Auto Off waits,
Scraper is running", "idle: Auto Off is back, nothing long is running".
*(2026-12-12: every job in the background, not only the first few; the
library read and the second card were the ones that did not hold, and a
download left behind a game held a game on.)*
**Somebody there.** A button down counts, one the screen ignores too, and
so does a stick off its dead middle, on either stick, read as buttons or as
they are, in a game as on the launcher's screens (`ie_sticks_pushed`; in a
game Diatom's `diatom_port_input_sticks_pushed`, which takes the same dead
middle from the handheld's table and the kernel's flat). A game of analog
sticks is played with no button down. A stick that rests inside its dead
middle is nobody, so Auto Off still fires. A stick that rests outside it
(a worn one) holds Auto Off as a button held down does, and moves the game
by itself as well; the calibration (11.74) measures reach, not the middle, so
it does not change this.
*(2026-11-12: while the scraper runs, Auto Off does not put the device
to sleep. It had been the other way on purpose - "a library left
scraping unattended on battery is exactly what Auto Off is for" - and was
the one job of these that did not hold.)*

### 11.39 Folders on a shelf, and the list

**Folders** (src/shelfdir.h, src/library.c). A folder in a system's folder
on the card is a folder of games on its shelf, to any depth: someone's
"Homebrew and Aftermarket", "Commercial Owned", "Rom Hacks/Translations".
The shelf shows one folder at a time: the folders in it first, A to Z, then
its own games in the shelf's Sort By order (a sort orders games, never the
folders). A on a folder opens it, on its first entry; B goes up one, its
cursor back on the folder it left, and at the top B goes to the systems as
it always did. X and Y on a folder have nothing to do and play **deny**.
The heading names the way down, "Game Boy Advance / Rom Hacks / Pokemon",
in the heading's place and style, sliding when it is too long; the count
beside it is the folder's entries. A folder with no game at any depth is
left out, as an empty system is, and is one line in the log's left-out
names.

A folder that **is** a game stays one game: on a shelf that takes discs, a
folder holding the game's set - an `.m3u`, a PSP game's `EBOOT.PBP`, two or
more discs of the one game (their names the same game's, "Disc 2" and
"Track 01" aside), or a sheet with its tracks beside it - or one disc image
named as the folder is ("God of War/God of War (USA).iso", by the same
cleaned name), launched by its best image as before, and a Dreamcast
`.gdi` set by its sheet. A folder with one image named otherwise is a
folder of games with one game in it (2026-11-13: a folder in PSP
with one game in it went straight to the game when opened); on
ScummVM's, a folder with a file in it (a folder of game folders is a
folder of games); on Ports', every folder is a port's own and is never
looked into. A folder of several games' discs is a folder of games, each
image a game in it. A shelf that takes no disc (the Atari 2600's and the
Genesis's `.bin` are cartridges) has only folders of games. The folders
EmulationStation keeps a system's art in (images, videos, media, boxart,
snaps, wheel, box3d and the rest, lib_es_media_dir) and MinUI's Imgs are
never folders of games, and are not counted as left out.

**A game with a loose `.m3u`** is one entry too, the `.m3u` *(metior and
Davistoa on the Discord, 2026-11-19; my OK)*: the disc images it names are
not entries, so they are off the shelf, the Grid, the list, Search Games and
Random Game, and the `.m3u` starts the game with its discs to swap. Its names
are read as Delete Game and File Transfer read them (src/sheet.c): relative
to the `.m3u`'s folder, into the folders under it (a set folder whose launch
disc it names goes whole; a folder of games keeps the games it does not
name; discs kept in a hidden folder were never entries), `#` lines and CRLF
ends skipped, matched without case. A disc no `.m3u` names stays, a name
that is not on the card or that leaves the system's folder hides nothing,
two `.m3u` may name one disc, and every `.m3u` stays. Disc images only
(src/library.c's SET_EXTS): Doom's `.m3u` names WADs, and each is a game too.
In the scan, once per read of the card (hide_m3u_discs, after the walk), so
the saved library and the check have it, and a shelf with no `.m3u` pays
nothing but a look at each entry's extension: on the Mac, 1,000 loose
three-disc sets (4,000 files) read in 36-39 ms against 3.4 ms, and 4,000
games with no `.m3u` in the same time as before. `check-titles` holds the
cases.

Everything about a system's games rather than what its shelf shows goes by
all of them, in every folder: the home's count, Favorites, Search Games,
Random Game (which opens the folder of the game it picked), Storage,
Delete Game (a game in a folder of games goes alone, the folder stays),
px2-open, the Scraper, the saved library and the place a start comes back
to, folder and all. Saves and states go by the game's file name, as they
always have.

**A folder's card** (ui_make_folder_card, src/folderart.h): the folder
itself in pixel art in the system's color, or the one color Folder Color
gives every folder (3.5), on no slab: a folder on the
shelf is a folder, not a card with a folder on it. Drawn on a grid of 128 x
112 cells and scaled four times whole (nearest), so a cell is 4 units on
the 512 x 448 card and about 2 panel pixels on the focused cover: its back
with a tab at its top left (the color at 74%), two sheets of paper standing
out of it (`#dcd9cc` and `#f5f4ee`, a line of writing on the front one),
then its front (the color itself), each in a 1-cell edge of the color at
42%, the front's top edge lit (the color 35% of the way to white) and its
foot shaded (86%), its corners a cell in as a pixel artist rounds them. On
the front's foot at the right a paper label (`#f5f4ee` in the edge color,
its shadow a cell down and right) holds the count of games in pixel digits
5 x 7 in **ink**: part of the picture, the same in both themes, as the
folder's color is. The folder's name on its front in the card's title face
from x 40, y 144, in **ink** on a light color and paper on a dark one. A
system with no color has its folders in its marks' **text-dim**, unless
Folder Color gives every folder an accent. The list's small folder takes
the same color. Under the
row the name is the title and the line under it "12 games" (shelf.games);
A's hint is **Open** (games.open), and in a folder B's is **Back**
(games.back). *(2026-11-13: a folder that looks like a folder, in
pixel art. I picked the folder with papers of
three looks drawn: a plain folder, this, and a manila folder dyed. When the
system art came with a gold folder of its own, a large one with the count on
its label and a small one for rows, I kept this one: it carries the folder's
name and its system's color.)*

**The list** (MENU > View > List, src/gamelist.h). A system's menu has
**View** under Sort By (and Favorites First, 11.70): **Covers**, the row as it always was, **Grid**
(11.47), **List**, or **Video** (11.57).
Each shelf keeps its own, Favorites too, in the device's database by the
system's tag (`view.<tag>`): the choice belongs with Sort By and Display
Mode, which are per shelf, because it follows what a shelf holds - a
shelf with good covers reads as a row, an Arcade or a long library as a
list. Right steps it on, Covers to Grid to List to Video and round, Left
back, and A opens the four as a list (11.3's option rows); the shelf under
the menu turns with it, on the same entry.

**START** on the shelf steps it on too, Covers to Grid to List to Video and round,
with no menu *(2026-11-13: START on a system's shelf switches it to
List and back; the grid between them, 2026-11-15)*: the
row's own setting, saved the same way, the shelf on the same entry, with
the move sound. Favorites, folders and Ports alike; MP4's shelf too, as it
is let go and round its three (11.67). Not with MENU or SELECT held:
MENU + START is the way out (tools/zyhome.c) and SELECT + START MP4's lock.
Before, START did nothing on a shelf. On the home it steps the Home
Screen's layout the same way (11.1). The foot names where it goes:
**START Grid** under the covers, **START List** under the grid, **START
Video** under the list, **START Covers** on the Video view (11.57); MENU >
Controls has it
on the shelf's page, as **Home Screen or View**: the two MENU rows START
steps, the home's first, as A's **Open or play** puts the home's first. The tutorial is as it was: it teaches one button a
step, its START skips it, and its last page sends you to MENU > Controls.

The heading and the foot are the cover row's (START's word apart), so
turning View moves only the middle:
- Rows down the left: the focus plate from x 40 to 464, rows 56 tall
  from y 200 to 648, eight in sight; names in **meta** at x 120, 320 units
  of room, **text-soft**,
  the focused one on an **accent** plate in **on-accent** (radius.row) -
  with Highlight's Bar, as it ships; with Border a ring of the row's corners
  inside the plate's place, with Lift a plate of **surface** on a soft lift,
  with None no plate and the name 12 in, each in **text** (3.5) - sliding
  when too long; the others fitted. The plate and the window glide
  in **ms.move** and **out**; a jump of more than a row lands with a short
  glide, as the cover row's jumps do. More rows above or below: the menus'
  small triangle in **text-dim**.
- Each row's mark, centered at x 80: a game's, a small card 36 x 46 of
  **surface** in an **edge** frame, its band and its name's first letter in
  the system's mark color (ui_sys_mark) - the generated card, small,
  drawn rather than loaded, so a list of a thousand games costs no art
  reads and no textures, and a 512-unit cover is never squeezed to 40
  units; a folder's, the card's folder drawn small (32 x 28 cells, two
  units a cell, no label), its count at the row's end (x 440) in
  **chrome**. A favorite has the heart at the row's
  end, not on Favorites.
- The focused entry on the right, **its media as tall as the rows**: its
  card or box art whole in a box 448 x 448 from x 512, y 200 to 648, at
  its own shape, its middle on the box's and **its foot on the box's foot**
  (so a wide box or the snap leaves the ground above it, never under it).
  On a wider canvas the box takes the width past 4:3's, up to a 4:3 snap's
  at 448 (600 x 448 on the Smart Pro's 1368), and the list the rest. A 4:3
  snap plays at 448 x 336 (280 x 210 pixels on the Pixel 2, 200 x 150
  before). src/listbox.h, check-listbox.
- **Its details over the media's foot**: A's hint inset 24 from the box's
  left and its foot (its middle at y 604), the facts standing on it, 32
  apart and the last 48 over A, in **chrome** **text-soft** (its system
  on Favorites, Played, Achievements, cheats, or a folder's "12 games"),
  firmware it lacks in **warning**. Under them the theme's **ground** fades
  up from the foot, none 64 above the first fact's top and full from there
  down, across the picture, as the Video view's ground fades down over its
  snap (11.57): the media melts into the page at its foot. **How full is
  worked out, not typed**: the least ground under which every line keeps
  its 4.5:1 (3.2) over any picture, its worst black or white, in the theme,
  tone and accent that are on (src/listbox.h's gl_ground_alpha). For
  **text-soft** that is about 75% in both themes (191 of 255 in Beard, 189
  in Salt & Pepper; text-dim would need 87 to 94%, so the facts are in
  text-soft). With a firmware line it is as much as **warning** needs, up to
  the Video view's band's 92%; where that is not enough (Beard's warning is
  4.53:1 on the bare ground, so no picture may show through it) the line is
  walked toward **text** in twentieths, no further than it must, as the
  port's loading band is (11.11): three of them in Beard, none in Salt &
  Pepper (90% there). check-listbox holds
  every line at 4.5:1 or more in all 60 looks.
  to 3.3 over black art. A fact wider than the details (400) takes a second
  line where the facts after it still fit in three: the system's line with
  its time (Recents, Screenshots) at its dot, the time under the system, and
  Played with its word over the time ("Tiempo de juego:", "10 min 0 s");
  where they do not, the system's name is the part cut, never the time, and
  Played is cut as before. The snap's play mark at the cover's foot, as on
  the cover row, over the fade.
- **The details go down at rest** *(my pick in the List View lab,
  2026-11-23: full height, the details over the video, subtle, on a
  gradient, and down after 2 s so the whole picture shows)*: after **hold-band** (2 s) with no press on a
  game whose snap plays, counted from the later of the last press and the
  snap's start, the facts, A's hint and the fade under them fade out and
  sink 24 units in **move** (out), and the whole picture shows. Any press,
  a page or a menu over the list, and the snap going (a move, the dark
  screen) bring them back up in **quick** (out). A game with no snap keeps
  them up, as the Video view keeps its band. It is the Video view's band's
  rule in the same code: src/snaprest.h drives both (check-snaprest,
  check-games).
- Up and Down step, Left and Right jump a letter, L1 and R1 a page: the
  row turned, as the cover row's d-pad turns with it. A press goes round
  past the ends; **a held Up or Down stops at the end** with the edge
  sound once, and the next press goes round, as every list's does (11.3)
  and the home's Grid's *(my pick in the List View lab, 2026-11-23; before,
  a held Down ran from the last game to the first and on)*. Held, Up and
  Down go faster the longer they are held, as every list's (11.3), the
  plate and the window gliding as much quicker *(2026-12-13)*. Held faster
  than the first pace, the focused game's cover on the right is drawn if
  it is in hand and none is asked, as its snap waits for the let-go: a
  cover put on costs about 5 ms of a frame on the Pixel 2, and at two
  frames a row it cost every other frame, for a cover seen for two. The
  one the hold slows or stops on is asked at once, the newest first
  (src/texload.h). L1 and R1 page
  by the same rule: eight rows on, or to the end, then a press round and a
  held one stopping (11.3's list page). The grid's Left
  and Right step the same way (11.47); the cover row and the Video view's
  band go round held or not, as the home's row does. check-shelfkeys.
- The focused game's video snap plays in its cover's place, **asked the
  frame the focus comes**, as the Video view's is (11.57): no hold-snap,
  no bar, not while a direction is held, so a scroll opens no file and the
  snap is asked when the press lets go; until its first picture the cover
  shows, then it turns into the snap over **turn**, in a frame that grows
  from one to the other, the play mark on a cover that has one. *(2026-11-13:
  the List plays the video preview too; at once, my pick in
  the List View lab, 2026-11-23.)* The snap is decoded at its own size as
  on every view (at most 640 x 480, one decoder thread); only the scaled
  draw grows.
- The focused name slides when it is too long, as every long name does:
  still for **slide-hold** (1.4 s), on at 70 units a second, still for
  **slide-end** (0.9 s) at its far end, and back, its ends faded over 36
  units (src/ui.c's marquee, the same for the heading, MENU, MP4 and the
  details).

Host shots: `shelf-list-snap` (the test picture, the details up) and
`shelf-list-rest` (`--band F`, the details F of the way down), with
tools/i18n-shots.py. The lab: the list view lab.

*(2026-11-12: I wanted my folders in a system kept on the shelf, with
their own look in the pixel style, and a list to switch to from MENU. Host
shots:
`--folder DIR`, `--game FILE`, `--view list|covers` and `--shelf-press
a,b,up...`.)*

### 11.40 EmulationStation's folders and media

A card, or a folder, copied from a system built on EmulationStation (ES) -
Knulli and Batocera, ROCKNIX, ArkOS, AmberELEC, ROGUE OS, RetroPie, Recalbox
- is read as it is *(2026-11-12, from a player: "All of my games had scraped
data already from previous installations of RogueOS and Knulli, the videos
and images folders don't get used by this OS ... It'd be great if it also
used or recognized the folders like they're named for ES (nds instead of
Nintendo DS for example)")*. Nothing on the card is moved or written but the
library's rows, so the card still works in the other system.

- **Folders.** Each system has ES's names for its folder beside ZyperOS's
  (config/systems.cfg, `es` lines: `nds` for Nintendo DS, `megadrive` and
  `md` for Genesis, `pcengine`, `tg16`, `pcenginecd` for TurboGrafx-16, ROGUE
  OS's as tools/from-rogue.sh copies them). A shelf reads ONE folder: its
  own while that has a game, else the ES folder with the most games, the
  first listed on a tie. Every new card has ZyperOS's folders, empty
  (mk/payload.sh), so a copied ES folder is read; a card set up for ZyperOS
  reads as it always did. The log names the folder a shelf reads and any it
  leaves, with its game count. The choice is made when the card is read (a
  rescan, the check after a start) and kept by the saved library, so a
  start reads nothing more. States, the library's rows and covers go with
  the folder read, as they always went with a shelf's folder; the libretro
  and ScreenScraper tables still know the system by ZyperOS's name.
- **Covers and video snaps.** ZyperOS's own come first (`.media/`). A game
  with none shows ES's: `gamelist.xml`'s `<thumbnail>` (the box, on
  Batocera), `<image>`, then the files ES's scrapers name after the game in
  `images/`, `media/box2dfront/`, `media/images/`, `boxart/`,
  `downloaded_images/`, and its logo (`<marquee>`) last; `<video>`, then
  `videos/` and `media/videos/` (src/esmedia.h has the whole order). Found on
  the cover worker, never on the frame: a folder's `gamelist.xml` is read
  once, the first time one of its games asks. A cover with an ES video has
  the play mark, and the video plays as a snap does. The File Transfer page
  (11.15) gives each game the same cover beside it, by the same lookup
  *(2026-11-20, from metior: "The web interface doesn't read from the
  EmulationStation folder structure for images and video like the OS itself
  does")*; a `gamelist.xml`, or a file in one of ES's media folders, sent
  from the page has the folder read again for its next listing. The page
  draws no video in 1.1.0 *(my call, 2026-11-20)*: the listing names each
  game's video (`video`), found the same way, for a later design.
- **A PICO-8 cart is its own cover**, after ZyperOS's and ES's *(2026-11-26,
  from moroboshi69: "Set the default boxart for PICO-8 games to use the
  game's png")*: a `.p8.png` of a cart's size (160 x 205) shows its label,
  the 128 x 128 at (16, 24) PICO-8 draws, drawn nearest so its pixels stay
  sharp (src/cartlabel.h). The same on the shelf, its Video and List views,
  the screensaver (which takes the shelf's lookup, ES's covers too, from
  1.1.1), the menu and Recents' Last Screen. Box Art counts it as a cover,
  as an ES cover, so neither a run nor MENU > Downloads calls a cart's game
  missing one; Cover and Video (11.34) can still fetch one, which then
  comes first *(2026-11-27, from 1.1.1-rc.1: Downloads said PICO-8's box
  art was not downloaded, though PICO-8 uses its own carts as box art)*. The File Transfer page shows the cart whole.
- **Box Art** counts an ES cover as a cover: it fetches only for games with
  neither, and **Cover and Video** (11.34) shows an ES cover as Now,
  credited "EmulationStation". A cover chosen there is ZyperOS's own, and
  comes first from then on.
- **Names and details.** After a start's first frame, with the check of the
  saved library, each folder's `gamelist.xml` is written into the card's
  library for its games with no row there yet: `<name>` as the title (not
  when it is only the file's name letter for letter, which ZyperOS tidies
  better; in other capitals it is a name, an arcade set's "Airwolf" of
  `airwolf.zip`),
  `<desc>`, `<releasedate>`'s year, `<genre>`, `<players>`, `<developer>`,
  `<publisher>` and `<rating>` out of 20; `<favorite>` makes it a favorite.
  The shelf takes the names at once, in place. A game with a row - a scrape,
  a rename, an earlier import - keeps it, and a scrape later writes over
  what came from ES. One exception: imports before 2026-11-30 took a name
  in other capitals than the file for no name and left the row without a
  title, so such a `<name>` goes into a row with no title that no Rename
  emptied. The library marks a row Rename moves (`games.renamed`, 1; 0 for
  rows written since). A row from before the mark (NULL) could be either,
  so it takes the name only where Rename never moves the file: an arcade
  set, a BIOS set, a port. Until the import has run, the details page reads
  the game's entry itself.

Host shots: an ES card is a fixture of `Roms/nds` with `gamelist.xml`,
`images/` and `videos/`; `--screen games` and `--info` draw from it.

### 11.41 Rename

A game's details (X on the shelf) have **Rename** above Delete Game
*(2026-11-12: a player asked to rename a game on the device, for a name no
scrape could find)*: a plain row, live, with no value. A opens the keyboard
(11.5) with the game's name, its file's name without the extension; START
renames. The details page stays open on the game, under its new name.

- **What follows the name**, every path built from the game's key as Delete
  Game's are (11.31, src/gamern.h): its file (the extension kept), or its
  folder for a game that is one (a disc set, a ScummVM game; the disc inside
  keeps its name); what its format keeps beside it by name (a `.ccd`'s
  `.img` and `.sub`, a `.cue`'s `.sbi`); its saves (`Saves/<name>.srm`,
  `.sav`, `.dsv`, OpenBOR's); the six slots and Auto with their pictures and
  Auto's DS language; a zipped DS game's unpacked copy in `.dsperate` and
  its tag, which then names the new zip, so it is not unpacked again (a
  copy already under the new name, a game's deleted elsewhere, does not
  refuse the rename: this one stays for DSperate to sweep); its cover,
  video snap and Before; its cached
  achievement set; the ES pictures and video named after it, and its
  `gamelist.xml` entry, so the other system still finds it; and its rows in
  the library: details, favorite, play sessions, Pak, where its covers came
  from. The title is emptied, so the shelf shows the new name, and a scrape
  can name it again. A file another game builds too (a `.gb` and a `.gbc`
  of one name share a save) is copied, and that game keeps its own.
- **In a folder of games** (11.39) the folder stays where it is: only the
  game's own part takes the name, its file or its disc folder, and what its
  format keeps beside it is looked for in that folder. Its saves, states and
  cover are by name, as at the top, so a name another game has in any
  folder of the shelf is taken.
- **Refused, with nothing moved**: a name no card takes (empty, a dot first
  or last, `/ \ : * ? " < > |`), another game's name on the shelf, or a
  name whose save, state or cover is already another file's. The message
  says which (11.8), and the keyboard opens again on what was typed. A
  change of case alone is a rename, though the card ignores case.
- **The name shown only** for an arcade set (FinalBurn Neo, MAME, a
  Flycast NAOMI or Atomiswave set), a BIOS set or a port, whose file names
  are what the core or PortMaster runs them by *(2026-11-22, reported on
  Discord: "Ports, Arcade, MAME and Neo Geo are unable to change the game's
  names")*. The same row and keyboard, opened on the name it shows, titled
  **Rename Shown Name**, its quiet line led by a few words in the hints'
  ink, "file keeps its name", before L1/R1's and MENU's as on every
  keyboard; once the field is empty, the name it would have back is in it,
  dimmed (a placeholder), so the way back needs no words. START keeps the name typed in
  the library (its own table, `user_titles`), and no file moves: its saves,
  states, cover and play time stay as they are. Any title's characters are
  taken, `:` and `/` too. The name every screen shows is the first there
  is: **the player's name**, then the downloaded title (Names and Details,
  else what a `gamelist.xml` named it), then the file's name tidied. A
  download of names writes only its title, so the player's name stays; a
  rescan shows it; Delete Game takes it with the game. **Back**: START on an
  empty field, or on the name it would show without one, clears it.

Host shots: `--info-delete` shows the row above Delete Game;
`--kb-rename-shown [empty]` the keyboard for a name shown only, on the
focused game's name, or emptied with the placeholder.

### 11.42 Display's Theme, Screen Colors and Night Mode

**Theme** (MENU > Display) is a menu panel of eight rows over the shelf:
**Accent**, **Light Background**, **Dark Background**, **Folder Color**,
**Corners**, **Highlight**, **Zyper** and **Reset to Default** (3.5). Left and Right step a
row round and apply it at once, saved; A opens a row's list (11.3), and on
Reset to Default puts them all back as they ship. Between the heading's rule and the rows, both
themes as the look has them, small, side by side, Light at the left
whatever is on: each the home (its name and count, A, the art, the dock and
its mark, as Highlight has it) with a menu over it (its heading and the tab
bar, three rows, one in focus), drawn from shapes since text is never under
37 units. The whole
screen is in the theme that is on, so a change to that theme is seen on
everything at once, and a change to the other in its picture. Before a
value, a mark of what it is: the accent's dot on Accent, the theme's chip
(its ground in its edge, the accent on it, 64 by 36) on each background's
row, and on Folder Color a folder drawn from shapes as the chips are (its
back and tab at 74% of the color, its front the color with its top edge
lit, in an edge at 42%, 38 wide): one in the color every folder takes, or
for System Colors three of the card's systems' folders stacked, the shelf's
in front. Display's own **Theme** row shows both chips and the accent's
name, Left and Right there stepping the accent round in place (11.3).
Accent's, Light Background's, Dark Background's and Folder Color's
lists show the choice under the cursor on the whole screen as it moves
(11.3's what the cursor shows): the look in memory, no setting and no theme
file, the list's own focus bar in the accent too; a ground of the theme
that is not on shows that theme while its list is open, so the choice can
be seen at all. Folder Color's list (System Colors, then the ten accents by
name) has the picture column too (src/ds/preview.h), since no folder is on
the list itself: the theme's ground and three of the shelf's small pixel
folders, the middle one at three units a cell and the two beside it at two
and faded, as the shelf's are, in the color under the cursor, or System
Colors' three systems (the shelf's in the middle). B, MENU or POWER put back
the look as it was; A keeps the one chosen. *(1.0.6 rc.2: the theme's
accent and its other options show on hover; Folder Color for rc.3: the
folders' color set in the theme, per system or one color for all.)*

**Appearance** is Light, Dark or Auto, three, so A opens their list, each
with what it does under it (Light and Dark day and night; Auto dark in Night
Mode's hours, light the rest of the day), and Left and Right step them round.
Auto is Salt & Pepper from **Night From** up to **Until**, Night Mode's own
two times below, by the handheld's clock to the minute, and Beard the rest of
the day: one schedule for both, set in one place (Night Mode's page), each
on its own setting. Auto only reads the Night Hours and never writes a
Night Mode setting; Night Mode decides the warmth on its own and is the
same under Light, Dark or Auto. At From and Until the theme turns on the
same second as the warmth, on the same pass of the launcher's loop, with
the one table load Night Mode makes and none of the theme's. It turns on
every screen and over a game (the bar's file, the in-game menu when it
opens), with no redraw while the game runs, and on the Pixel 2 the boot
screen follows it (11.21). *(1.0.6: Auto, light from 7:00 to 19:00, went,
and its hours became Night Mode's below. 1.1.0: back on those hours. A 1.0.5
player on Auto keeps Auto, the hours it had becoming the Night Hours; one
whose Auto 1.0.6 turned into Light or Dark keeps that until they pick Auto.)*
*(On 2026-11-20 a player missed Auto; I brought it back, on the Night Hours.)*

**Screen Colors** (MENU > Display, its last row; where the display has a
gamma table, `plat_screen_colors_here`: the Pixel 2's VOP, the Brick's TCON) is a page of six rows beside a color chart (the
24 patches of a camera's, a grey ramp in sixteen steps and a hue band):
**Look**, then **Temperature** (cool to warm), **Tint** (green to magenta),
**Contrast**, **Saturation** and **Gamma**, each -10 to +10 with 0 the frame
as drawn and the number signed. The Look is a ready-made set of all five:
Standard, Vivid, Intense, Warm, Cool and Muted, and Custom while a
row was moved by hand; the row in Display says it, Left and Right there
stepping it round in place, kept at once (11.3). The colors are the whole
screen's, the shelf's and every game's and port's, made by the display's
gamma table (src/panelgamma.h) over the dimming of the two bottom brightness
rungs (11.6): Temperature and Tint are gains in light, every one 1 or under
so white keeps its brightest channel (+10 warm: white 255, 230, 177; -10
cool: 230, 241, 255), Contrast an S about the middle and Gamma a power
(black, white and mid grey kept, and every table rising at every value),
and Saturation the display controller's BCSH block, 5% a step (plastron's
kernel patch 9-px2-px30-vop-bcsh-saturation; no row on a system image
without it). No Hue, which turns every color round the wheel together,
and no brightness offset, which lifts black: the backlight is the
brightness. Standard changes nothing and puts no table on the display at
all, as before: colors change only when the player asks, because the one
change ZyperOS made for everyone (1.0.4's correction) took the warmth out
of every game. A row's step is applied and kept at once, with the
one-frame blink of a table load, at most one every 120 ms while a key
repeats (Saturation never blinks). The Look's list shows the look under
its cursor on the whole screen as the cursor moves, with what it does
under the chart; A keeps it, B puts back what was set, and a look under
the cursor never reaches Diatom or portkeys. Screenshots and the pictures
of save states never show the colors, being taken before the table; nor do
the boot splash's first second and USB Drive's screen. *(Asked for on the
Discord; the first page approved 2026-11-16; the second, with more
options and finer steps, negative numbers and a preview on hover,
approved the same day.)*

**Screen Colors in a game** (1.1.0). The in-game menu's Display tab (11.28)
has a **Screen Colors** row where the display has a table, after the game's
own picture rows and right over On-Screen Stats: those are this game's, it
is the whole panel's, and like On-Screen Stats it opens a page. Its value
is the look, as MENU's row says it; Left and Right step it round in
place, kept at once, as on MENU's row (11.3); and A opens
MENU > Display's own page (the same code, `screen_colors_page`) over the
paused game, as the in-game menu's other pages are: the paused frame
behind it, the game's accent, POWER stopping the game. A step is on the
panel and kept at once, the one setting it is everywhere, so the chart and
the game round the panel show it before the game goes on, and the Look's
list shows the look under its cursor there as over the shelf. B goes back
to the menu, the game still paused. Night Mode's warmth stays on top, made
in the same table in the same order as from MENU. Over your PICO-8 the
same row in the same place on its Display tab, and the same page over the
paused cart's frame (11.55): the menu holds the display there as over a
game, and the table stays on the panel after it, PICO-8 leaving it alone.
Over any other program of its own (OpenBOR, a port, PortMaster) it is the
Display tab's one row, its picture being its own, and the page the same. *(Asked for on the Discord, for a quick fix when a game's
colors or contrast are off; mine for 1.1.0, 2026-11-20. Over PICO-8, mine
on 1.1.0-rc.8, where the row was missing.)*

**Night Mode** (MENU > Display, under Screen Colors, where the display has
a table) makes the whole screen warmer for the night, over the player's own
colors. Display has one row for it, its value the mode (**Off**, **On** or
**By Hours**); A opens its page, as Screen Colors' row does, and Left and
Right step the mode round in place (11.3). The page, headed Night Mode,
has every setting of
it, each an option row (DESIGN.md 9): **Night Mode**, the three; **Night
Warmth**, 1 to 10, 8 as it ships: the gains of Temperature +n, multiplied
into the player's, so it adds warmth to their colors, never clips against
their Temperature and changes nothing else; and **Night From** and
**Until**, each a time of day by the half hour, written as MENU > Clock
says; 9:00 PM and 7:00 AM as it ships, and a 1.0.5 player's Auto hours
carry over. They are Appearance's Auto's too: with Appearance on Auto they
are never quiet, and a change turns the theme at once where the new hours
say. A row the mode does not use is quiet, its value still read:
Night Warmth and the hours while Off, the hours while On. So the page holds
its shape as the mode changes, and says what On or By Hours would use;
the cursor passes the quiet rows, as any quiet row. Night Warmth's list
shows the warmth under the cursor on the whole screen as the Look list
does, with no picture beside it (menu_choice's `focus`), whatever the hour;
B puts back what was set. A change is on the
display at once, and By Hours turns at the hour in games and ports too:
one frame's blink, as any table load, and no fade, whose every step would
blink. Night Mode never changes the theme (Appearance's Auto does, by the
same hours), and the Look list has no Night
look. *(My move from Screen Colors' Night look and Appearance's Auto,
approved on the sheet 2026-11-16; one row and its page for 1.0.6 rc.2, all
of Night Mode's settings in Night Mode's row.)* The FN switch on Night Mode
(11.82) turns it On while the switch is on, at Night Warmth, over a game too;
the row and the page keep saying what was set, and a change there shows at
once, still On while the switch is.

### 11.43 Player 2
Who plays the game's second player, in one place: nobody (**Off**), the
handheld's own buttons (**Same Buttons**, for a game played in turns, the
players passing the handheld), or a friend in a browser, with nothing to
install: a phone or a computer on the Wi-Fi network the handheld has
joined, a phone on the handheld's own Wi-Fi (its radio makes it, as
11.16's), or a computer on the USB cable. One name for it everywhere,
**Player 2**: the row, the notices and the friend's page (never
Multiplayer). *(The phone's Player 2 was approved on 2026-11-12; Same
Buttons and the one page are my picks in the Take Turns and Player 2 Row
labs, 2026-12-10.)*

**Where it is offered.** The friend's phone on the Pixel 2 and, from 1.1.1,
the Brick, the Smart Pro and the R36S (`plat_player2`: the hotspot and the
cable link it is built on; on the cable p2d binds the device's own address
there, `plat_cable_addr`, the handheld's own on its cable, src/cableid.h),
and only for a game on a core in the system table below: the NES's FCEUmm
today. The Link Cable (11.72) has its own fact, `plat_link_wifi`. Same
Buttons needs no radio and no cable, so every handheld has it, on a game of
a system in its list (src/p2.c's `SAME_SYSTEMS`, by the system's tag, not
the core: Genesis Plus GX runs the Game Gear too, which had one
controller): NES, SNES, Genesis, Master System, SG-1000, TurboGrafx-16,
Atari 2600, 5200 and 7800, ColecoVision, Neo Geo, Arcade, MAME,
PlayStation, Saturn, Sega CD, 32X, 3DO, Neo Geo CD, MSX2, Vectrex and
TIC-80. Not the Nintendo 64 or the Dreamcast yet (each after a test of its
own), and none with one controller: the Game Boy, Game Boy Color and Game
Boy Advance play two players over the Link Cable. A core may say nothing
of its ports before a game loads, so the list is data, not a count read
from the core; tools/p2-check.c holds every system of config/systems.cfg
to one list or the other.

**The row.** The in-game menu has a **Player 2** row on its Game tab, after
Quick Slot, on a game where either is offered. Its value says who and the
state *(my pick: who and the state)*: `Off`, `Same Buttons`, `Phone ·
Waiting`, `Phone · Connected`, and `Cable · Waiting` or `Cable ·
Connected` while the USB cable is the way. The cable's word is the way's,
not a device's: on the cable the handheld is the USB device, and its port
tells a data port from a charger but not what the host on the other end is
(a computer, or a phone on a USB-C-to-A adapter), so it says only what it
knows. A phone on a USB-C to USB-C cable is never that host: it takes the
waiting side and the handheld powers it, and Player 2 does not go over its
USB tethering (File Transfer does). Left and Right on it turn
Same Buttons on and off at once, as On-Screen Stats' row turns its line,
move heard; deny while a friend's phone has player 2 (the phone wins). No
hotkey.

**The page.** A on the row opens one page over the paused game, a panel as
the in-game menu's (11.3), always at the phone's code size (944 wide, the
code's 333-unit square at the left) so it never changes size as the cursor
moves. Its top is the choice, where a heading would be *(my pick: one page,
the heading is the choice)*: **Off**, **Same Buttons** and, where the phone
is offered, **Phone** (**Cable** while the USB cable is the way), raised
slabs a row tall in **menu** type with their words, the cursor's filled
with **accent** (gliding there in **quick**), the one in force with the
option list's tick, and one that cannot be taken now in **text-dim** (Same
Buttons while the phone is on, the phone with nothing to start it over);
a language whose words are long gets less air in the slabs, then **meta**
type. A rule in **edge** under them. Left and Right move along the choices
(round at the ends on a press, the edge heard on a held one), the body
shows the one under the cursor, and A takes it; B closes the page, X is
Quit as from any row of the in-game menu the page opened from (11.28's **X
is Quit**, as on Core Settings, 11.65): the page closes and the game ends
as Quit ends it, which stops Player 2.

The body: a line of two in **meta** **text-dim** under the rule that says
what the choice is ("Nobody plays player 2.", "One handheld, two players,
in turns.", "A friend plays player 2 on a phone."), then at the left the
code or, in its place, a **raised** tile with a picture of the choice in the
theme's own tones (a handheld, "1P" and "2P" over it in **accent-ink** when
played and **text-dim** when not, a curve from one to the other for Same
Buttons, a phone beside a smaller handheld for the friend's way, or the
cable's cord, plug and USB mark on the cable, dimmed with nothing to start
it over), and beside it a sentence in
**menu** **text** with a smaller one under it in **meta** **text-dim** (Off:
"Only your buttons play, as player 1.", and with the phone on "Choosing it
stops your friend's Player 2."; Same Buttons: "Your buttons play player 1
and player 2 together." over "Pass the handheld at each turn; nothing to
press.", or with the phone on "Your friend has player 2 now: choose Off
first."; the phone before A: what it is on this way, over "A starts it; the
code shows here." or, on the cable, "the address shows here." and the
port's word about which cable). The legend: **A** Choose on a choice that
can be taken, **A** Start on the phone (it starts at once, no Turn On
after it), **A** Stop on the phone while it is on, **Y** Switch Wi-Fi under
the phone where both Wi-Fi ways are there, **B** Close.

Under the phone, once on or on its way, the page is the phone's: on the
hotspot, once it is up, laid out as 11.16 lays out its code: "Scan with
your phone's camera; the game opens." in **meta** **text-dim** under the
rule, the Wi-Fi's QR code at the left at 9 units a module (333 units with
its quiet zone, 4.1 cm on the Pixel 2), and beside it the network and its
password as 11.16's entries, with "Or open 10.42.1.1/play" under them in
**meta** **text-dim** for a phone whose sign-in sheet does not open by
itself; and a line for each player a friend can be ("Player 2" in
**text-soft**, its state at the right in **text-dim**) at the column's
foot. On the cable the line says "Open zyperos.local/play on the
computer.", in the code's place the cable's picture: its cord, its plug
and the USB mark. With neither
plugged in (a Pixel 2 with no adapter and nothing on its port) the phone
is drawn dim, its body says "Plug in a Wi-Fi adapter or a computer.", and A
there is deny; Off and Same Buttons work as ever. The page sees one
plugged in while it is open. Continue goes back to the game with it as
chosen.

**This play only.** Same Buttons is off at every start, in the launcher
(p2_game_over) and in Diatom (each RUN and each end), as the phone's Player
2 and the Link Cable are *(my pick)*, so a player who plays the game alone
next time never meets it.

**The phone wins.** Starting the phone turns Same Buttons off first
(`SETSAME on=0`, then `SETPLAYER2 on=1`, which also turns it off in Diatom,
the one owner of port 1 at both ends), and it does not come back when the
phone stops; while the phone is on, Same Buttons is deny on the row and on
the page.

**Over the game.** As the game goes on after the menu, a change is said in
the pop-up the FDS disk's and the Speed's are (11.22's kind, 11.58, 11.61:
at once, a small line over a large one) *(my pick: a pop-up at each
change)*: **Player 2** over **Same Buttons** or **Off**, and **Same
Buttons** over **Off** when the phone took player 2 from it. A phone
started from Off has no pop-up; instead, each time the menu closes with the
phone's Player 2 on and nobody joined, the notice (11.7) says **Player 2**
over **Phone · Waiting**, so a game played on after B never hides that the
handheld waits for a friend (on its own Wi-Fi, with the internet off). The
notice also says **Player 2** over **Joined the game** or **Left the game**
as a browser comes and goes, and **Player 2** over **Stopped** when it
stopped by itself. A guest is said to have left only once it has been gone
5 s (src/p2.c's LEAVE_GRACE_MS), the row saying connected until then: a
link that drops and comes back by itself is never said to go. On the
first test with an iPhone the handheld said "left" and "joined" one after
the other over a game nobody had left, most likely such a drop as the
iPhone set up its sign-in sheet; the launcher's log says "player 2: player
N back after T ms" for each one, which shows how long they last. A page
that goes quiet is let go by p2d after its own 5 s, so its "left" comes
some 10 s after it went. src/p2panel.c draws the page;
src/player2_screen.c's `player2_page` runs it.

**On the network the handheld has joined.** On a Wi-Fi network the handheld
has joined, Player 2 plays there, as File Transfer does (11.35): p2d listens
on `wlan0`'s address alone, and the radio stays as it is, the internet with
it. The page is the hotspot's page with the network's name and the game's
PIN where the network and its password are, named **Game PIN** so it never
reads as the network's password (the PIN at **title**, as 11.16's), and
"Or open 192.168.1.73/play" under them; a value wider than the column
slides, and the address, which a friend may type, takes a second line
instead ("Oder öffne" over "192.168.100.200/play"). The code's link carries the PIN after `#`
(`http://192.168.1.73/play/#4071`), so a scan plays at once: the play page
reads it, takes it out of the address bar, keeps it for the tab
(`sessionStorage`) and sends it on its socket when p2d asks, never in a
request. A typed address asks for it on the play page, four boxes as File
Transfer's gate (11.15), with the gate's words: "Wrong PIN. 4 tries left.",
and "Too many wrong PINs. Wait 30 seconds, then try again." The PIN is the
game's: four digits from the kernel's randomness, made at the first start
on a network in a game and the same until the game is over, so a friend's
page that comes back after a stop and a start plays again by itself, as on
the cable; the next game has its own. The one exception is a PIN that had
10 wrong ones (below): the next start makes a new one, and the code shows
it, so the friend scans again; the play page said "Too many wrong PINs. Ask
the host to stop Player 2 and start it again for a new code." **Y** **Switch
Wi-Fi** takes the handheld's own Wi-Fi instead, for a network that keeps
phones apart (a hotel's, a guest network: the handheld cannot tell that from
a friend who did not scan yet, so it never switches by itself), and on the
handheld's own Wi-Fi the same **Y** goes back: one word both ways, and the
page says which Wi-Fi is on (until 1.1.2 Y said "Own Wi-Fi" one way and the
network's name the other). Before A, Y only shows the other way, which A
then starts; on, it stops the one and starts the other.
The way back waits for the network's address ("Joining MyHome...", the
players' line "Starting"), 30 s at most (src/p2.c's `JOIN_MS`, as a Link
Cable game's join), then says "Player 2 had a problem and stopped." The page
opens on the way last started on that network (db_dev's `p2.way`: at most 8
networks by name, the oldest out first), on the network the first time. The
cable stays first, and the hotspot stays for when no network is joined.
Once on, the network's address is looked at once a second (getifaddrs, no
fork); gone, or another one, Player 2 stops and says so: p2d bound the old
one, and a friend's page cannot follow it to a new one.

**On the friend's screen** (res/web/play), the File Transfer page's clothes
(11.15): the same token block, Lexend from the card. The picture is the
game's own, drawn as pixels, as large as its room takes it: whole device
pixels unless that leaves it under 85% of the room, then the room itself.
Held upright, the status and **Picture off** in a bar at the top, the
picture right under it, and the pad in the rest: the d-pad left, B and A
right, SELECT and START under them, each control 48 CSS px or more, a
thumb's, **raised** on **ground** and filled with **accent** while it is
held, with a 15 ms tick under the finger as it goes down where the browser
can: Chrome on Android, not on silent. Android's sign-in sheet is a
WebView in an app without the right to vibrate, so there the call does
nothing; Safari has no Vibration API, and its one haptic, a switch
control's, comes on a finished tap, so on the lift. Nothing zooms the page
(a double tap in iOS's sign-in sheet had zoomed it with no way back): the
viewport's limits, which the sign-in sheet keeps and Safari drops;
`touch-action: none` on every element; and play.js's noZoom, which cancels
Safari's gesture events, a double tap's second tap (never on Picture off)
and two fingers moving off the pad, and where the limits hold undoes a
zoom that came anyway by putting them again. On its side, and on a
computer, the picture takes the whole height
between the pad's halves. Picture off drops the picture and the pad grows
into the room, for a friend who watches the handheld. A computer with a
mouse shows its keys in the bar: the arrows, Z for B, X for A, Shift for
SELECT, Enter for START, by the key printed on them on any layout. The
status says "Connecting", "Player 2", "The game is full", "The host stopped
Player 2" or "The game ended". "The host stopped Player 2" is the handheld
stopping Player 2 while the game goes on: the page stays on it
and keeps trying every 2 seconds, so on the cable and on the network it
plays again by itself when Player 2 is turned on again (on the network with
the PIN the tab kept; on the hotspot, once the phone is on the new network:
its password is new each time). "The game ended" is final.
Picture off switched off, or the tab shown again, the picture is back at
once: the page asks for a KEY (`'K'`, below) rather than wait for the next.
A page left for another (Back, a link) closes its socket as it goes, so its
place is free at once, and one that Back brings back from the browser's
cache connects again. A browser that cannot unpack a frame (Safari before
16.4) says it is too old, and opens no connection. The words are the
handheld's language, and the page wears the handheld's theme (below).

**The parts.**

- **Same Buttons in Diatom** (diatom/src/env.c, `SETSAME on=1|0`, answered
  `SAME on=1|0`): while on, port 1 answers exactly what port 0 answers, its
  joypad and its sticks, through the same map, turbo and SELECT's chords,
  so the game reads one pad as both controllers *(my pick: both at once)*;
  port 1 is given port 0's device the first time in a game (the PlayStation's
  DualShock too, as RUN controller= gives port 0). Refused between games,
  while a guest of `SETPLAYER2` has port 1 (which wins in `cb_input_state`
  whatever is said, and whose on=1 turns it off), and on a core that says
  it has one port. Off at every RUN and every end. Off, nothing of it
  runs; on, one more pass of port 0's answer when the core reads port 1.
- **Diatom** (diatom/src/player2.c), on `SETPLAYER2 on=1` from the launcher
  while the game runs, makes the share, one file in /tmp mapped by both
  sides (src/p2share.h): three frame slots, each seqlocked, which it fills
  after every frame it draws as XRGB8888, and a pad word for each guest's
  port, which it reads once a frame. A frame copy and a word read, no
  syscall and no lock: nothing on the game's thread waits for a guest. Off
  for every game until asked, and gone, the file removed, however the game
  ends. Off, nothing of it runs: a game without Player 2 polls and reads
  its pads as before it. The file's pages are taken as it is made
  (`posix_fallocate` on the devices), so a full /tmp is a refusal (PLAYER2
  on=0), not a crash at the first frame written into a sparse file. The
  first time Player 2 turns on in a game, each guest's port is given the
  core's joypad (`retro_set_controller_port_device`), as port 0 is at the
  load and as RetroArch does for every port, unless the core says it has no
  such port.
- **p2d** (src/p2d/), a program of its own beside the launcher on the card,
  so the network is on neither the game's thread nor the launcher's loop,
  at `nice(5)`: one thread, never blocking. It serves the page, its words
  (`/i18n.js`) and the theme (`/play/theme.css`) over plain HTTP, runs one
  WebSocket a browser on `/p2ws`, and on the hotspot answers DNS as the
  handheld's own network does (every name the handheld's), so a phone's
  internet check is sent to the page and its sign-in sheet opens it; on the
  network it asks for the game's PIN first (`--pin`, below). It ends
  by itself when the share goes, and tells its guests "ended". On SIGTERM
  with the share still there (the handheld's A stopped Player 2, the game
  goes on) it tells them "stopped" instead. With no guest and no browser on
  the way it waits in `poll()` for one, for a DNS question, or for its next
  beat or look at the share, some 20 wakeups a second for a game nobody
  joins, not a 2 ms loop: a handheld's battery. With a guest, the 2 ms loop.
- **The page** (res/web/play): plain JavaScript, no framework and no build
  step, as File Transfer's page.
- **The launcher** (src/p2.c, no SDL, every process and protocol action
  through `p2_ops` so tools/p2-check.c drives it on fakes): the row and the
  page, the start in order (any PLAYER2 answer still waiting read away
  first, then SETPLAYER2, the theme file, then the hotspot without its own
  DNS and p2d once it is up; or the cable's link, zyperos.local, and p2d
  once the cable's address is there, which comes up a moment after the
  link's bind and which p2d binds once, at its start),
  the notices, and the stop in the reverse order at every end of the game.
  Diatom answers a stop's or a failure's `on=0` too, and nothing reads its
  lines while the game is paused under the page, so that answer waits; a
  start that took it for its own answer failed once, with Diatom on. At the
  game's end the stop removes the share's file before p2d's SIGTERM, so a
  Diatom killed before it could still has its guests told "ended".
  On the network the start is the PIN (before Diatom is asked: with no
  randomness nothing starts; a PIN whose count of wrong ones reached 10
  gets a new one, and every new PIN takes the old count away first, or
  nothing starts), zyperos.local probed for on `wlan0`, as File
  Transfer's (another ZyperOS may have the name), and p2d with `--pin` and
  `--wrong /tmp/zyperos-p2-wrong` on the network's address, at once or once
  the Wi-Fi has joined again; its stop leaves the Wi-Fi as it is.

**The wire.** One WebSocket, little-endian:

- *Frames, to the page*, binary (src/p2d/codec.h): `'F'`, flags (bit 0
  KEY, bit 1 PAL), width and height (u16), the frame's number (u32), the
  palette when it changed (a u16 count up to 256, then R, G, B each), then
  the frame's palette indices, raw deflate (zlib level 1), XORed with the
  frame before unless KEY. The browser inflates with
  `DecompressionStream('deflate-raw')`, so the page ships no decoder. A
  KEY comes with a new color, a new size, a new browser, a `'K'`, and every
  120 frames.
- *Status, to the page*, text: `S` and a line of JSON,
  `{"state":"playing","player":2,"buttons":509}`, `{"state":"taken"}`,
  `{"state":"stopped"}` (Player 2 turned off, the game going on: the page
  keeps trying) or `{"state":"ended"}` (the game's end: the page stops). On
  the network, first, `{"state":"pin"}` (the PIN asked for), and after a
  PIN `{"state":"wrong","left":4}`, `{"state":"locked"}` (this address
  waits 30 s) or `{"state":"closed"}` (no PIN taken for this code), each
  closed.
- *From the page*, binary only: `'A'` and a frame's number once that frame
  is drawn (or skipped, with Picture off or the tab hidden), `'P'` and the
  RetroPad bits held, on every change and every 100 ms while any is held,
  and `'K'` alone, one byte: a KEY next, from a page that drew nothing for
  a while and has no frame to add a delta to, sent as it draws again (and
  at the first delta it cannot use). p2d resets that guest's encoder and
  sends the newest frame again, as KEY with PAL, at once, even while the
  game's frames stand still. `'N'` and the PIN's digits, 1 to 8, when p2d
  asks for it (no other message is read before; with no `--pin` it is
  nothing). Anything else closes the socket. p2d sends a
  frame only while fewer than two wait for their ack, so a slow link gets
  fewer frames, never a queue.

**No stuck buttons, and no strangers.**

- Diatom reads a guest's pad only while p2d's beat (`pad_beat`, bumped
  every 50 ms) moved in the last 500 ms, so a p2d that dies or hangs lets go
  of every button.
- p2d lets a pad go after a second with no `'P'` while buttons are held (a
  phone that locked mid-press), and when its socket closes. A guest with a
  frame waiting for its ack that has sent nothing for 5 seconds is gone (a
  phone out of range sends no FIN), so its place is free. p2d's log says
  when each player came and went and why ("player 2 left at 10953 ms (the
  pass before at 10951 ms): 5 s silent with a frame not acked"). A page
  that lost its link while it played tries again after a quarter of a
  second, not 2 s, and sends the buttons still held the moment it is back:
  a blip, or a phone so busy it was let go, costs as few presses as can
  be. GitHub's macOS runner starved Chrome long enough for p2d to let the
  page go mid-test, which is how this was found.
- The page lets go of everything when it loses the focus or is hidden, and
  of its held keys when a Mac's Cmd goes down (macOS sends no key-up under
  it).
- A guest has the system's buttons and nothing else: Diatom and p2d each
  mask the pad with them, never Diatom's hotkeys or MENU.
- Only the page's own origin may open the WebSocket (`http://` the
  handheld's address or `zyperos.local`, on p2d's port): on the cable the
  computer has the internet, and a site in another tab could otherwise take
  player 2 or watch the game.
- On the network anyone on it could open the page, so p2d asks a browser
  for the game's PIN before anything else: nothing goes to it (no frame, no
  player's place, no bit in `guests`) and nothing it sends is read until it
  sends the right one. A wrong one is told the tries left and closed. Wrong
  PINs are counted two ways (src/p2d/door.h). By address, the browser's
  without its port: the fifth wrong one in a row from an address makes that
  address wait 30 s, the right PIN then too told it is locked and not
  counted; another address plays, and has its own five. And for the PIN:
  after 10 wrong ones in all, from any addresses, p2d takes no PIN
  (`closed`), 30 s later too. A machine on the network can take as many
  addresses as it likes, so only the count for the PIN bounds a search of
  the 10,000 PINs: 10 guesses, one chance in a thousand. That count lives
  as long as the PIN, which outlives p2d (the PIN is the game's, through
  Player 2 stopped and started): p2d reads it from `--wrong`'s file at its
  start and writes it there whole (by a rename) at each wrong PIN, so a
  stop and a start gives a guesser no new count. The price is that a
  stranger who sends 10 wrong PINs keeps out a friend who has not come in
  yet, or whose link drops; a friend who plays plays on. The way out is on
  the handheld: Player 2 off and on again (A twice) makes a new PIN, as the
  count reached 10, with a new count, and the code on the screen is the new
  one; with a stranger who keeps at it, **Y** takes the handheld's own
  Wi-Fi, where only people in the room are. A restart with fewer than 10
  keeps the PIN and its count, so a friend's page comes back by itself.
  File Transfer's gate (src/hare.c) counts five wrong in a row for every
  address at once (one browser makes everyone wait 30 s) and has no bound
  in all; its PIN is new at each start of File Transfer, so a stop and a
  start costs a guesser the PIN they were after. A browser silent at the
  door for 5 s is closed, so a few sockets that never knock cannot hold
  every slot. No PIN is in a request line or in a log.
- The page is never drawn inside another site's page: every reply says
  `Content-Security-Policy: frame-ancestors 'none'` and
  `X-Frame-Options: DENY`, so a site in another tab cannot hold it in a
  hidden frame and take player 2's place.
- p2d listens on the link's address alone (`--addr`, httpd's
  `httpd_start_on`), never on every address: on the cable the handheld's
  Wi-Fi may still be on a home or public network, and a client there,
  browser or not, cannot reach it at the address the handheld has on that
  network. Its DNS binds the same address. On the network it is `wlan0`'s
  address, never the cable's or the hotspot's, and there is no DNS.

**Made to grow.** The NES is the first system, not the only shape:

- *The system table* (src/p2.c's `SYSTEMS`): a core, the RetroPad buttons a
  guest gets (within `P2S_PAD_CEILING`, the twelve from B to R), and how
  many play at once, the handheld's player included. The NES is `fceumm`,
  `0x01FD` (B, SELECT, START, the d-pad, A) and 2. SETPLAYER2 carries both
  to Diatom, which writes them into the share for p2d, which tells the page.
- *Up to four players:* the share has a pad word for each of ports 1 to 3
  and a bit for each in `guests`; p2d gives a newcomer the lowest free port
  and says "taken" only when every one is in use.
- *The page's pad* is built from a table (play.js's `PAD`): each button's
  bit, its place (the d-pad, the round face buttons, the pills), its label
  and its keys (Y, X, L and R on A, S, Q and W). A game draws, reads and
  sends only the buttons in its mask. A system with other buttons is a row
  there, and a place in play.css if it needs one.
- *The codec's 256 colors:* a frame of more colors than that is not sent
  (the encoder resets and the next frame that fits goes as a KEY), and a
  palette that fills with old colors starts fresh. An NES frame fits in
  it. A 16-bit system such as the SNES can put more than 256 colors in a
  frame (its color math does), and needs a direct-color mode: a new flag
  bit and the pixels as they are, behind the same `p2c_*` functions. Not
  built yet.

**The theme file.** The page wears the handheld's look, not the phone's:
the launcher writes the theme it shows now (light or dark by the handheld,
the accent, the background tones and the corners, 3.5) as one `:root` rule
of play.css's custom properties into /tmp/zyperos-webtheme.css
(src/webtheme.c), at the start and again on a change, and p2d serves it as
`/play/theme.css`, read afresh at each request. With no file, the page
keeps play.css's own tokens, light or dark by the browser.

**Later** (the design's Plans 2 and 3): HTTPS, with a certificate of each
Pixel's own under `play.zyperos.com`, asked for once and only when the owner
wants it; the captive portal API (RFC 8908 and 8910), so a phone opens the
page by itself on joining; and a game controller paired with the phone,
through the browser's Gamepad API, which needs HTTPS.

### 11.44 Menu music of your own
The owner's own music behind the shelf, from a folder of its own, and a
choice of whether ZyperOS's ten tracks play with it *(2026-11-13: a
folder of its own for the owner's songs, filled from Flash Drive, the card
or the File Transfer page, and a way to turn the standard tracks off)*.

**The folder.** `Menu Music`, at the top of the card beside `Music`,
`Videos` and `Audiobooks`, named as MENU calls it (my pick, 2026-11-13), and
filled the way they are: on the card in a computer, in Flash Drive, or on
File Transfer's page, where it is in the sidebar between Videos and BIOS,
in the red cassette (#116). A new card has it, and the
launcher makes it on a card that does not. Its tracks play from it and from
its folders, two deep (`Menu Music/Album/Disc 1/01 Song.mp3`):
MP3 and Ogg, as before. It is the only folder that plays: ROGUE OS's
`Roms/BGM`, which played until 1.0.5, is an ordinary folder now, and
nothing in it is moved (my pick, 2026-11-13: with Roms/BGM
gone, only Menu Music); tools/from-rogue.sh copies ROGUE's BGM
into Menu Music. Storage counts it with the media. A track copied on is heard once File Transfer closes, or
after Flash Drive, with no restart.

**ZyperOS Tracks.** A row of MENU > Menu Music, between Volume and Track:
**On**, ZyperOS's ten play in the shuffle with the owner's; **Off**, the
owner's alone. On as it ships (my pick, 2026-11-13). It is there only when
the card has music of its own: with none, ZyperOS's play whatever it says,
and the page is as it was. Track steps through what plays, the owner's
first, then ZyperOS's. The note under the rows counts them ("330 of yours,
10 ZyperOS", "330 tracks of yours"), or with none of the owner's says where
they go ("Add MP3 or OGG to Menu Music"); the panel's rows leave it in the
window once the list goes round.

### 11.46 The Achievements tab

The in-game menu's fourth tab (1.0.5), one L1 from Game, after Controls. It
shows the running game's set where it is wanted, without a screen of its own
over the menu (src/achtab.h, src/achtab_screen.h).

- **The counts**, in **meta** **text-soft**, centered under the tab row and
  pinned there while the list scrolls: "3 / 36 · 25 / 415 points"; "3 / 36 ·
  2 waiting to send" while unlocks earned offline wait; "Mastered · 415
  points" in **accent-ink** when every one is earned and sent.
- **The list**, a row an achievement, the list over the shelf's rows: its
  badge (or the plain trophy until the card has it) at the left, its title,
  its points at the right, or its count while one moves ("74 / 100"). Earned
  rows lift their label and take the earned color (**accent-ink**) on their
  value. Every row is a stop, earned or not (`visits_all`), and the list goes
  round (11.3). L1 and R1 turn the tabs, so it has no paging of its own.
- **A** on a row opens the achievement's card, as in the list over the
  shelf. X quits from here too.
- **No list**: a sentence where the list would be, **menu** **text-soft**,
  filled across the list's width onto up to six lines, A doing nothing on it:
  each line as far as it goes, to the panel's right margin, as the panel's
  other text is (found testing 1.0.6: the empty achievements text did not
  use the menu's full width; balanced, it stood in a narrow
  column at the left of a panel as wide as every tab). In the order that
  decides it: a set on the card is always the list; no hash for the system,
  or for the kind of file; nobody signed in; the set on its way (a first play
  with Wi-Fi); never played with Wi-Fi ("not checked yet"'s sentence); and
  RetroAchievements has none for this copy. The tab never hides.
- **The Game tab's Achievements row** stays, with its count or its state at a
  glance, and A on it turns to this tab in every state.

### 11.45 Button remapping

What each button does in a game, changed from the in-game menu's Controls
tab (11.28), for one game or every game of a system, kept on the card
*(2026-11-13: from the ZyperOS Discord, "change what each button does for one
system, or for one game, right from the in-game menu, and keep it on the
card", and the d-pad as the left stick Nindzusek asked for)*. The rules are pure
(src/remap.c, src/remapstore.c, `make check-remap`), Diatom's SETMAP and
SETSTICK are the way they reach a game, at once while it is paused.

**Steps.** Left and Right step a button's value through the row's own
table, in this order: the buttons the system's core names (in src/controls.c's
order for that system: faces, shoulders, Start, Select), then Turbo of each
face button, then Nothing, and last, on the four systems with D-pad as Stick,
**Stick On/Off** and **Stick While Held** (below; `ct_choices`). A
Dreamcast's list is A, B, X, Y, L trigger, R trigger, Start, Turbo A to Turbo
Y, Nothing, Stick On/Off, Stick While Held, and no more. SELECT is offered no
stick: it holds the hotkeys, and a press of it is never a turn of the stick
and a hotkey at once. A opens the same
choices as a list of their own, headed "Y: PlayStation", the handheld still
beside it, a tick on what the button does now and "default" in **text-dim**
on the scope's default; A on a choice takes it and goes back (Y too, on a
choice another button gives: below), B goes back with no change. Each Left or Right works from the table as it was when the cursor
came onto the row, so stepping through the list leaves the other buttons as
they were except for the one swap at the value it stops on.

**Swap, not copy**, unless the player asks for both. When button P is given
game button G, and another button Q already gives G, Q takes what P gave
before: Y given Cross makes B give Square, and both rows show it. Turbo and Nothing never swap (Y can be Turbo
Cross while B stays Cross), and a swap never lands on a quiet row: it keeps
what it gives. The stick's two swap as a game button does, so one button
turns the stick unless the player gives the other one to a second button.

**Two buttons on one game button** *(issue #305, moroboshi69 on the Brick:
"both A and Y on the NES's B"; my picks in the Controls lab, 2026-11-19)*.
Diatom always ORs every handheld button that targets a game button; only
the swap stopped it. Left and Right on a row still swap, so a quick look
never leaves two buttons on one game button by surprise. **In a button's
list, A swaps and Y shares**: on a choice another button already gives
(`ct_can_share`: plainly, and not the row's own value or Nothing), **A**
takes it with the swap and **Y** takes it as well, so both give it
(`rm_share`). The list's foot, under a rule and kept still (pin_foot), says
what the choice under the cursor does in two lines - "A: B takes Square." and
"Y: Y and B give Cross." - and its keys as hints, "A Swap" and "Y Both";
on any other choice one line, "Y gives Cross.", and "A Take". The list is
as tall as the page it opens over, so the panel holds still: the foot comes
out of the page's rows (three choices show, and scroll) and stands in the
bottom pad down to a note's own air (`pad / 3`). **A shared row
carries its partner's glyph after the value** (`MENU_PARTNER_MARK`, 32
units, at 70%: B, then a small Y), and the handheld lights both buttons while
the cursor is on either row. **Removing one** is giving that row anything
else (Left, Right, its list) or Nothing: the partner keeps the game button,
so no warning row. A swap from a shared row hands its old value to the other
button, which then shares it: still one rule. Reset Buttons removes every
share. A share is stored as the pair it is (`y:b`), as every change. With the
hotkeys (11.61) a chord does one action and an action has one chord, so a
clash there offers Swap or Cancel, never Both; a handheld button can give a
game button and be part of a chord, and SELECT's rule decides, as before. SELECT keeps the hotkeys' rule whatever it gives: Diatom's
chord gives a lone SELECT to the game as it is let go, or once held 400 ms,
and never under a shoulder (pressed after it, or up to 100 ms before it).

**The warning row.** A game button that no button gives now (Nothing on the
only button that gave it, and no turbo of it either) gets a quiet row,
"Cross has no button now", right under the row of the button whose change
caused it. A turbo of it counts as a button. The stick's two are no game button: none is lost when a button stops
giving one, and one given in place of a game button can leave that game
button with none. The row is not selectable, so
the cursor steps over it.

**Scope and storage.** Two tables can exist for a system, the system's
(`map.<TAG>`) and a game's (`map.<TAG>.<file>`, the file as the shelf names it,
as `pak.` does). A game uses its own if it has one, else the system's, else
ZyperOS's default (systems.cfg's `map|` line joined with `turbo.<TAG>`).
**This Game** shows the map in force for the game and its first change copies
it into the game's own table, so later changes to the system's do not reach
it; its default, for "changed" and "default", is the system's. **The
system's name** edits `map.<TAG>`, which reaches every game with no table of
its own at its next start (and this one at once), its default ZyperOS's. A
table is stored as the pairs in which it differs from its default, in SETMAP's
form (`b:y,y:b,r1:b~3`) after a version, `1;`, so a later release's default
still reaches the buttons a player never set. **No key equals its default**:
when a change leaves a table equal to its default (Left and then Right again),
its key is deleted, so undoing a change undoes "own buttons" too. "Own
buttons" is the map alone: `stick.<TAG>.<file>` ("1" or "0"; absent is the
system's default) is per game on every game and does not count, and is
deleted when it equals the default. **Reset Buttons** deletes the shown
scope's key (and in This Game puts D-pad as Stick back to the system's). A
game with buttons of its own shows Applies To in the **accent-ink**, and on
the shelf its details page gets a **Buttons | This Game** row after Favorite,
only for such a game; A on it opens the same list as a page of its own (the
game's name as heading, no tab row, the handheld beside it), Applies To fixed on
This Game, changes kept for the next start. Rename moves both keys with the
game and Delete Game deletes them (src/gamern.c). A table Diatom refuses is
logged by both sides and the game plays with ZyperOS's default.

**D-pad as Stick**, one switch per game on the systems whose pad has a left
stick the core reads: the Nintendo 64 (on to start with; SELECT, then the
d-pad, is the N64's own D-pad), the Dreamcast (off; the same SELECT rule, and
the SELECT row says "Held: D-pad"), the PlayStation (off; the plain stick, no
SELECT rule, and the d-pad stays the d-pad too, so a game that keeps its pad
digital still moves) and the PSP (off; its R2 turns it in the game, and the
row agrees). It takes effect at once through SETSTICK. The Saturn has none: its
stick is a controller type of its own.

**Stick On/Off and Stick While Held**, a button's choices on those four
systems *(2026-11-18: from the Discord, metior's "a button that turns D-pad as
Stick on and off, or does it while held", Nindzusek's "as a choice"; my
review: all good)*. **Stick On/Off**: each press turns the d-pad into the
stick and the next back, and the side it was left on is kept for the game,
as the D-pad as Stick row is, which says it; a pop-up names the side ("Stick
on"), as R2's always did on the PSP. **Stick While Held**: while the button
is held the d-pad is on its other side (the stick, or with D-pad as Stick on
the d-pad), and back when it is let go, with no pop-up and nothing kept. The
PSP's R2 is Stick On/Off by default (`map|PSP|r2:stick`), so nothing changes
for a player who does not touch it; it can go to another button, or be
Nothing. Neither reaches the game: in the map they are `stick` and
`stickhold`, and Diatom hides the button from the core and turns the d-pad
itself (diatom/src/env.c), under MENU a button being MENU's and under SELECT a
hotkey's. A stick that is off with such a button is sent on the d-pad's side
(RUN and SETSTICK `dpad-pad`, `plain-pad`), so the stick's own rules (the
SELECT rule, the PlayStation's both) hold on its stick side; with none it is
sent as before. Nothing is done in a frame but read a bit the pad already
gives.

**Face Buttons**, where the caps' letters and the system's buttons can
disagree (Dreamcast, Saturn, Neo Geo Pocket and Pocket Color): **By Letter**,
each cap gives the button it names, ZyperOS's choice, or **By Place**, each
cap gives the button in its place on the original pad. It sets all four faces
as one swap and reads **Mixed** when they match neither.

**Changed values** are drawn in the **accent-ink** (VCOL_EARNED, as an earned
achievement's value is) and **on-accent** on the focus fill, as every value.

**The handheld**, on the Controls tab and on a button's choices only, in the
tutorial's front pose (10 degrees), lights the keys of the row under the
cursor in the tutorial's lit look (accent fill, ring, halo): a button row its
button; D-pad as Stick the d-pad (and SELECT on the N64 and the Dreamcast);
Left Stick as D-pad the left stick and the d-pad (the d-pad alone on the
Smart Pro, whose drawn sticks are no keys); Face Buttons the four faces;
Reset Buttons every changed button; a swap both buttons while the cursor
stays on the row, and a shared game button both buttons that give it;
Applies To, Pak, Rumble and Hotkeys nothing. A lit shoulder stands up out of
the top edge. It **leans**
toward the side of the keys lit: the faces (A, B, X, Y) turn it 12 degrees
from the front pose to show its right side (22 degrees), the d-pad 22 the
other way (-12). A shoulder row turns it 12 toward its side (R1 and R2 to 22
degrees, L1 and L2 to -2) and **tilts it back 25 degrees**, as seen from a
little above, so the top shows with the four shoulders standing on it and
the lit one standing up out of it in the lit look; its upright edges stay
upright. SELECT, START, keys on both sides and no keys bring it back to the
front pose, level; a side key with a centre key leans to its side (the N64's
d-pad and SELECT as the d-pad), and a face with a right shoulder as the face,
level. Which side a key is on is where the device's model has it
(`ct_lean`): on the front, left or right of the middle, SELECT and START
within 8 mm of it being the centre (11 mm on the Brick, where MENU, F1 and
F2 are the middle too); on the top edge, a shoulder left or right; a key on
a side face is a centre key here. The Brick's shoulders are on its back
ledge, which no front pose shows: a row lighting any of them, alone or
with another shoulder, turns it round to its back view (160 degrees, tilted
back 20), the same for all four, so a step from one shoulder's row to the
next only moves the light. With a front key, a centre key too, it leans as
that key does and then turns round to the back view and back again, as the
tutorial's lessons do (`ct_spin`, **hold-spin** and **spin**), so both keys
show; a step to another such row with the same lean keeps the turn going. The pose's size and turn are the model's (the Pixel 2 at
3.15 units a millimetre, the Brick as tall at 2.3, both turned 10), and so
is the kept texture's box.

| What | Token and how |
|---|---|
| R1 or L1 into Controls | the handheld comes with the rows, 64 units the press's way and faded up in **move**, and turns from 40 to 10 degrees, plus the lean of its first row, in **turn**; a shoulder row's tilt is there from the start |
| Out of Controls | it leaves with the old tab's name, 96 units the press's way, gone in the first two fifths of **move** |
| Up or Down | the fill glides in **quick**; the old key's light goes out and the new key's comes in, in **quick**; the lean (the turn and the tilt together) eases to the new row's pose in **turn**, from where it is |
| Left or Right on a button | the key presses in **press** (in, then out); a swapped partner lights in **quick** |
| A shoulder row | the shoulder stands up in **quick** |
| A to a button's choices, and back | the handheld holds still while the list beside it changes |
| A on Hotkeys, and back | the handheld goes and comes with the panel |

Nothing overshoots, every motion is interruptible and tells the redraw clock
when it ends (8.2). The handheld is drawn into its kept texture when its view
changes and copied otherwise; it is drawn only in the menu, never in a frame
of the game.

**What the Hotkeys row opens** is the Hotkeys list of 11.61, and through its
All Controls row the read-only pages of 11.28: what a system adds, Hotkeys
and In a game, at their own width and with no handheld. Hotkeys, SELECT with
one more button, stay on the physical buttons whatever the map says; MENU,
the volume keys and POWER cannot be remapped.

### 11.47 The grid

**The grid** (MENU > View > Grid, src/gamegrid.h; the rule src/gridrule.h).
A shelf's covers in two rows of cells of one shape, more of them at once and
each at least as large as the cover row's near side covers: Covers shows
five, the four beside the focused one turned and smaller, the grid six to
twelve. *(2026-11-15: Bruno Jenso, Discord, on 1.0.5:
"all art ... feels a wee bit too small"; so a denser layout that looks as
good as the others, with every shape of art and a mix of them looking
meant. Picked from three mocked layouts, the shape rule, the fill, the
cut and START's order as recommended.)*

**The shape comes from the art.** Every cover's shape (its width over its
opaque height) is read when its picture arrives. A folder, a game with no
art and a cut-out (below) say nothing. Three groups: **portrait** under
0.83 (2:3 grids, the boxes of the NES, the Genesis and American cases, tall
PSP cases), **square** 0.83 to 1.2 (square thumbnails, jewel cases, Game
Boy and DS boxes), **landscape** over it (SNES and N64 boxes, screenshots,
title screens, 16:9 heroes). The group that holds at least half of a
shelf's art gives its shape, as its middle cover's (the median); kept between
1:2 and 2:1. **An even mix** - no group with half - takes square cells: a
portrait or a landscape cover fills about 70% of a square cell, where a
landscape cover in a portrait cell fills half. A shelf of cut-outs alone (an
EmulationStation wheel set) takes landscape cards of 1.4; one with no art at
all the generated card's portrait. The shape is measured from the covers in
hand, nearest the cursor first, until every cover in sight is in or 1.5 s
have passed, and kept in the device's database by the shelf
(`grid.shape.<tag>`, and `/<folder>` for a folder of it), so the next time
the shelf opens in its shape at once and nothing moves as covers arrive.

**The cells.** Two rows. The cells fill the width between the margins (64),
DS_GRID_GAP (24) apart, no taller than two rows allow in the room from the
top bar's band and a section (96) to where the band under it must start; the
columns are the fewest that show at least six covers with cells within 12%
of the shelf's shape, and the grid stands in the middle of its room. On the
1024 x 768 canvas:

| Art on the shelf | Cell | Across | Each cover | On the Pixel 2 | Covers |
|---|---|---|---|---|---|
| 2:3 grids, portrait boxes | 0.71 | 5 | 160 x 224 | 100 x 140 px | 10 |
| Tall cases (PSP) | 0.58 | 6 | 129 x 222 | 81 x 139 px | 12 |
| Square, an even mix | 1.0 | 4 | 206 x 206 | 129 x 129 px | 8 |
| DS boxes | 1.11 | 4 | 206 x 185 | 129 x 116 px | 8 |
| Landscape boxes, cut-outs alone | 1.4 | 3 | 282 x 201 | 176 x 126 px | 6 |
| 4:3 screenshots | 1.33 | 3 | 282 x 212 | 176 x 132 px | 6 |
| 16:9 heroes | 1.78 | 3 | 282 x 159 | 176 x 99 px | 6 |

A wider canvas (a screen of another shape in the 768-high design space) has
more columns by the same rule. `check-gridrule` holds the shapes and this
table.

**Each cover in its cell**, corners DS_RADIUS_CELL (14):
- A cover within 12% of its cell's shape **fills** it; the sliver over, less
  than 6% of a side, is cut from its middle.
- A cover of another shape sits **whole** in the middle, over **its own
  colors, blurred** (sampled to 48 across and blurred three passes on the
  frame as the picture arrives, src/gamegrid.c's gg_note), toned toward
  **ground** (35% in Salt & Pepper, 20% in Beard) so the art stands in front;
  the cover's own corners at half the cell's. A plain **surface** card behind
  it until its colors are in hand.
- A **cut-out** - a quarter of its edge clear, or a sixth of all of it: a
  logo, a box in 3D on nothing - sits whole on a plain **surface** card,
  12% of the cell's width round it.
- A game with **no art** gets its card (11.1) at the cell's shape: the
  card's ground, kept a quarter of its size with no name on it, and the name
  set at the cell's own size by the card's rules - hard left at 44/512 of the
  cell, its first line at 38%, on the dark band, the rule under it - in
  **chrome**, one size in every cell: a cell is 160 wide, and in **support**
  or **action** a word as plain as "Castlevania" is wider than that. So the
  names of a Grid sit on one reading line.
- A **folder** is its pixel folder (11.39), whole, on the ground.
- A cover still coming is its cell in **raised**.

**The focus**: Highlight's (3.5; my picks in the focus lab, 2026-11-19).
The focused cover grows - 4% with Bar, 3% with Border, 8% with Lift, 6% with
None - to where its edges and its marks land on whole panel pixels, on a
soft lift (Lift's deeper, one light crossing it as it lands); Bar's bar 8
under it, Border's ring round it, focus-ring past a gap of focus-gap, its
corners the cell's plus the gap plus the ring; round a folder's picture for a
folder. Every cover has its hairline, and the covers out of focus step back,
a fifth of the way to the ground. *(Until 1.0.6 a ring of 4 and a gap of 4,
2.5 pixels on the Pixel 2, and no cover dimmed.)* A cover's grow, its lift
and the step back move with its weight in the focus's glide, and the marks
glide from cell to cell, all in **ms.quick**, the window of rows in
**ms.move**, both **out**; a jump of more than a row lands with a short
glide, as the row's jumps do. A game's card with no art is made at its
cell's size and drawn at the grown one, so its name is not laid out again
as it grows. The rail at the right, 23 from the edge (11.2's, standing), when
the shelf has more rows than two.

**The band** under the grid, DS_GRID_BAND_GAP (24) under its room: the
focused entry's name in **game-title**, in a 40-unit line box, a favorite's
heart before it (not on Favorites), sliding when it is too long, and A's hint
at its right; 8 under it, the facts in **support** in a 36-unit line box, 32
apart: the heading (the system, and the folders down to the one on screen,
"Game Boy Advance / Rom Hacks"), the game's own system on Favorites, a
folder's count, PortMaster's not installed, Played, the achievements; a part
that would pass the right margin is left out with the ones after it, and a
heading wider than the line slides over the whole of it alone. The grid has
no heading line of its own: the facts carry it, so the covers have the room.
The keys on the shelf's foot (720): B, START List, Y, X, spread as the
cover row's are (11.4).

**The video snap** (11.19): after the same wait, shown as the bar along the
focused cover's foot inside its cell, the cell opens to two cells across (no
wider and no taller than the grid) over its neighbors, at the video's own
shape, growing from the cell as the cover row's turns wide, the ring and a
card's lift (UI_LIFT_FOCUS) going with it. The play mark on the focused
cover alone.

**The keys** (src/shelf_keys.c): Left and Right step along the rows, a
press going round the ends and a held one stopping at the first or the
last cover with the edge sound once, as a list's does and the home's Grid's
(11.1; my pick in the List View lab, 2026-11-23, for the shelf's list and
grid alike); Up and Down a row, stopping at the top and the
foot with the edge sound, Down from over a short last row landing on its
last cover, and held sooner the longer they are held, as a list's rows
(11.3; the window, the ring and the covers' weights gliding as much
quicker, 2026-12-13); L1 and R1 a screenful in the same column, or to the last (first)
cover where less is left, and from the last a press round to the first and
a held one stopping there, so a grid that fits on one screen gets its two
ends (`gg_page`, a list's page, 11.3). The four directions are
the grid's, so it has no letter jump. A, B, X, Y, START as on the cover row.
The covers a press can slide into sight are decoded before it comes: the two
rows in sight and two rows either side of them stay, counted round the ends
(Left from the first cover, Right from the last and L1/R1 at the ends come
round), and one more round an end the window is at, which the glide into the
other end's page shows a sliver of (`gg_row_kept`). The rows ahead are asked
for once every cover in sight is in, the nearest first, so a row, a page or
the other end slides in whole, never cover by cover *(2026-11-15: the covers
flickered while a page down scrolled)*. A row
a glide still shows stays until it ends. Held, the steps can outrun the
decoding; then the covers in sight come first. Before a game starts the grid
lets go of all but the rows in sight, so the game has that memory; the rows
ahead are asked for again when the grid is back. The row keeps eight.

## 12. Copy

- Headings and rows in Title Case; status values begun with a capital, as
  every value in a row's value column is; lines and messages in sentence
  case, ending with a full stop.
- One name for one thing: "Needs Wi-Fi" in a value column, "Connect to Wi-Fi
  first." as a message. *(The audit found three names for no network.)*
- Pairs of buttons with a slash and no spaces ("L1/R1", "Left/Right"), chords
  with a plus ("MENU+VOL").
- Counts as "3 / 12"; lists of facts separated by " · ".
- The two cards of a handheld with two slots are the **System Card** and
  the **Second Card** (11.77), names in every language (GLOSSARY.md); in
  running text "the second card" in lower case ("Second card out"), and a
  notice names the slot as the handheld prints it ("TF2", from the
  profile), never a word of its own.
- No exclamation marks, except in Zyper's bubble.
- Errors say what happened and what to do, without apology.
- In every language (11.30, `res/strings/GLOSSARY.md`): the same term for
  the same thing; button names as printed (A, START, MENU), the d-pad's
  directions translated; product names never. Title Case is English's:
  Spanish, Portuguese and French write headings and rows in sentence case,
  and every value begins with a capital as English's does; Chinese uses full-width
  punctuation with a space between Chinese and Latin letters or digits;
  French a no-break space before `! ? : ;`. Spanish says *tú*, Portuguese
  *você*, French *vous*.
- No text is cut to fit. A cut word loses its meaning *(
  2026-11-07)*: a narrow place gets a short form of its own that still says
  the thing, in every language (*Transferir USB* on the empty home's card
  and in MENU). A UI string that slides in a marquee is cut too, only
  slowly: a marquee is for names, which are data.
- A menu row is sized with a row's height of air between its label and its
  value, and may close it to half before anything is cut: the Pixel 2's
  fonts measure a little wider than the host's ("auto (alto-falante)", 3
  units to spare on the host, was cut on the device, 2026-11-10). And the
  host's check says "tight" for a row within 1% of the most it can have, so
  it is caught before a device shows it.

---

## 13. A new screen, checked

- [ ] Every color, size, radius, duration and curve is a token from
      `src/design.h`, and every place a layout token from `src/ds/layout.h`.
- [ ] It is built from the parts of section 15 by name - a page from the
      page frame, a question from the tiles, a mark from the marks - and a
      number of its own says why beside it. A part it needs that section 15
      lacks goes into `src/ds/` first.
- [ ] A style or a mark is the caller's word, never read off a label or the
      first row's mark.
- [ ] `make pixel-gate` lists only the frames it means to change.
- [ ] No word comes within 3 units of a key or a more mark (`check-i18n-shots`
      says where), in any language: a foot moved closer to a caption met it.
- [ ] It works in both themes.
- [ ] Every press on it does something visible and audible in the next frame.
- [ ] Its motion starts from where things are, can be interrupted, and tells
      the redraw clock when it ends.
- [ ] No text under **chrome**, except the letter inside a button glyph (11.9),
      which is part of the mark and is sized from the glyph; nothing
      truncated.
- [ ] A host shot of it in each theme (`--shot ... --theme light|dark`).
- [ ] Every word from `res/strings`, in all five languages, and its shot in
      `check-i18n-shots` (`--lang CODE`), the pseudo-locale's (`--lang xx`)
      looked at.
- [ ] If it adds a pattern, the pattern is added here.

---

## 14. Not yet consistent

What this document describes and the code does not do yet. Each line goes
when its change lands.

- The keyboard's focus steps from key to key; the number pad's glides in
  **quick**, as a menu's fill does (11.5, 2026-12-11).

- A page's two-line heading is laid out three ways (`DS_HEAD_BALANCED`,
  `DS_HEAD_TWO`, `DS_HEAD_SUB`).
- The keys on every screen stand on one foot since 1.0.6, `DS_FOOT_Y`
  (720: the last row's middle, 32 from the screen's foot to the glyph's),
  where a page had 704, Cover and Video and the MP4 player 724 and the
  shelves 720. Left apart: the charging screen's larger hints at 680, and
  Storage, which has no keys and its caption's last line at 720 (28 from
  the foot, for the list's room; 708 until 1.1.2-rc.1, 702 before).
- The tutorial draws its bars and more marks in its own layer, at `ds_bar`'s
  and `ds_more`'s sizes. Every other bar goes through `ds_bar` or
  `ds_bar_in` (File Transfer's load and Developer Mode's hold since 1.0.6,
  the hold in **accent-ink** as every hold is).
- Player 2's page draws its slab through `ds_panel_slab` inside
  `p2panel_draw`; its moving path lifts and opens the pass itself
  (`p2_panel`, src/player2_screen.c) rather than through `ds_panel_open`,
  which would draw the slab a second time.
- Words whose ink comes within 3 units of a key or a more mark, found when
  the host began to check it (1.0.6), none left: Storage's two-line caption
  under its sort key left with the layout by rules (its list keeps whole
  rows in the room the page's tallest caption leaves, `list_room`,
  src/storage_page.c), and the video controls' keys with the one-view
  player, which keeps them in a band that grows. `check-i18n-shots` fails on
  any screen whose words meet a key or a mark (`KNOWN_KEYS` is empty).
- Date & Time's note "Wi-Fi sets the clock when connected" is wider than
  MENU's panel in English on every handheld. On a 768-unit canvas it is
  under the six rows, seen only when the list goes round; the R36S Plus's
  taller canvas has room for it in view, and it slides there as it does on
  4:3 when seen. `check-i18n-shots` says it, not fails it (`KNOWN_SLIDES`),
  until its own change.
- A heart is drawn three ways: filled (`draw_heart`, `src/heart.c`, the
  favorites' mark), as a stroke mark (`UI_GLYPH_HEART`, the Favorites tile),
  and as a distance field for a cover badge that only its check draws
  (`AB_FAVORITE`, `src/artbadge.c`).

- Menus opening and closing; the snappy durations. Both are new with this
  document.
- The bar of 11.6 draws from the tokens in the launcher and in portkeys
  (tarikbc/ZyperOS#7) and in Diatom on the Pixel 2 (the Diatom bar PR in this
  repo: Diatom now lives here, under `diatom/`, and the PR that was
  tarikbc/diatom#1 moved with it), in the launcher's theme (11.6 says how
  each reads it). Diatom on the Brick (its `diatom/port/brick.c`) still draws
  the old bar, a 6-pixel line across the top in the cyan and warm, and does
  not read the file.
- Over a game the fallback Diatom runs, the bar keeps the theme it started
  in when Auto passes 7:00 or 19:00: the launcher waits for the fallback
  without asking the clock, so `/tmp/zyperos-theme` is not written again
  until it is back.
- The loading loop's frames (tools/genloading.py, tarikbc/ZyperOS#6) are
  drawn for a dark ground; Beard needs them with Zyper's shadow (section 10).
- The keyboard's press pop of 11.5 is not built; it comes with motion. Its
  sounds are (section 9).
- The shelf's menus draw about 849 wide in Lexend, not 5's 800: "Audio
  Output" and "auto (speaker)" are 741 of content with the row_h gap between
  them, and the panel widens rather than let a row scroll
  (`menu_std_width`). In every language at least as wide as in English: a
  language whose rows are shorter (Chinese) keeps English's width, so a
  game's or an achievement's name, the same in each, is never cut where
  English shows it whole (`menu_shelf_width`).
- The port loading screen's band (11.11) moves toward **text** where it is
  under 3:1 on the backdrop, a twentieth at a time (darker in Beard, lighter
  in Salt & Pepper): Ports' pink moves a twentieth over a dark cover in Beard,
  and Nintendo DS's silver four or five. So the band can differ slightly from
  the system's rail and wash, which do not move.
- The List view's firmware line over the media (11.39) is **warning**
  walked three twentieths toward **text** in Beard, as a picture shows
  through the ground under it and Beard's warning is only 4.53:1 on the bare
  ground; so it is a darker red there than **warning** elsewhere.
- Zyper's loop on the loading screen (11.11): the words and the cover stay
  out of his frame, but the still under it is the blurred backdrop, and
  plastron's splash has to copy the still back under his frame before it draws
  each frame of the loop, not fill it with the ground. That is pending in
  tarikbc/ZyperOS#11 and plastron; until it lands his frame may show as a box
  of flat ground on the backdrop.
- Over a paused game whose frame is white at the top right, two of the
  status corner's marks (11.12) are under 3:1 on scrim.game: **warning**
  (2.45:1, as the low-battery dot there was) and the not-connected fan's
  **text-dim** (2.7:1). A frame that bright in that corner is rare; holding
  them would take a shape behind the corner, which the lab did not pick.
- Five one-line message holds (900 to 2200 ms), where 11.8 has two.
- Your PICO-8's sound follows a USB-C DAC only from its start, and other
  ports' not at all (11.55): plugged in or out while PICO-8 plays, it goes
  on where it began, or loses its sound until it is started again. Diatom
  and MP4 follow at once.

### 11.23 File Transfer while files move
File Transfer is a session of its own, and its screen (the transfer panel,
11.3, or the hotspot screen, 11.16) is a view of it *(2026-11-06: minimize
the channel instead of closing it; my picks in the
File Transfer 2 lab)*:

- **B with nothing moving** closes it, as before. The panel's legend says
  "B: Close".
- **B while files move** asks, in three tiles as Computer Connected (11.18),
  heading **Files are still moving**, "Receiving Tobu Tobu Girl.gb" under the
  rule: **Keep going** (two arrows: the screen goes and the files keep moving
  behind the shelf), **Stop after this file** (a page with a tick: nothing
  new starts, the browser is told, and File Transfer closes once the file on
  its way is in) and **Cancel now** (a ring crossed: closed at once; the file
  that was half written is a `.part` file, deleted with its connection, and
  never shows on the shelf as a broken game). Under the tiles, what the
  focused one does; button hints (11.4) "< > Move   A Choose   B Keep Going".
  The legend over the panel says "B: keep going or stop", and "B: hide" while
  it closes after the file.
- **MENU** while files move keeps them going and goes to the shelf, as MENU
  goes there from anything.
- **Behind the shelf** it runs from every screen's loop, its mark is in the
  status corner (11.12), and MENU's row under its own name says "on",
  "receiving", "sending" or "closing"; A on it opens the screen again with the
  same PIN. The shelf reads the card again once arrived files have been still
  3 seconds. It closes by itself once the file the question let finish is in,
  when the hotspot stops or the cable has been out 10 seconds (with an upload
  paused, the link gone 10 minutes), and after half an hour with no browser
  asking anything.
- **An upload whose connection breaks** *(a Wi-Fi drop that lost a 517 MB
  disc whole, 2026-11-14)* is paused, not lost: its part stays on the card
  for the page to go on from (`GET /api/upload`, `src/hare.c`), the Now row
  says "paused: NAME" and the Download tile keeps its bar where the file
  stopped. For the 10 minutes the page waits for the handheld it counts as a
  file still moving (B asks, Auto Off waits); Cancel now drops it, and a part
  nobody goes on with goes after 30 minutes. The page says **Waiting for the
  handheld** with what is kept and **Stop sending**, then "Connection back.
  Going on from 58%.", or after 10 minutes with no answer **Try again**.
- **A game** while files move asks first, in the same tiles: **Not now**
  (back to the shelf), **Play after this file** (a wait on the news's page,
  11.35, "Finishing Tobu Tobu Girl.gb...", then the game) or **Cancel and
  play**. With nothing
  moving, File Transfer closes for the game and a one-line message says so
  (11.8): "File Transfer closed for the game." A game takes the loop that
  moves the files, and a port restarts the launcher, so the two never run
  together.

Host shots: `--xfer-ask [N] [game]`, tile N focused, and `--status '...
xfer=on'` or `xfer=62` for the corner's mark.

---

## 15. Where each part lives

A new screen is built from these parts by name and copies none of their
numbers. A part it needs that is not here goes into `src/ds/` first, with
its line in this table. `check-ds` (`tools/ds-check.py`) holds what the compiler
cannot: `src/ds/` includes nothing of `src/main.c`, and outside it no
foot is typed as a number (704, or the old 714, 720, 724), no Zyper at a page's (123, 168), and no tile's mark or
the tiles' style is read off a name.

| Part | Where | What it holds |
|---|---|---|
| Tokens | `tools/designdef.py` → `src/design.h` | color, type, space, shape, elevation, motion and sound (sections 3 to 9). Diatom and portkeys carry copies of `design.h`. |
| Layout tokens | `tools/designdef.py` → `src/ds/layout.h` | where the launcher's own parts sit (section 5, Layout): `DS_PAGE_*`, `DS_TILE_*`, `DS_LIST_*`, `DS_BADGE*`, `DS_MARK_*`, `DS_HINT*` |
| Primitives | `src/ui.c`, `src/ui.h` | text and its faces, the rounded rect, the panel's slab (`ui_panel`), lift, scrim, the rail, button glyphs (`ui_button`, 11.9), the generated cards |
| Layout engine | `src/ds/flex.c`, `flex.h` | boxes laid out by rules (section 5, The system): `ds_flex_begin`, `ds_flex_add`, `ds_flex_solve`, `ds_flex_rect`; `check-flex` holds its rules |
| Stroke marks | `src/ds/glyph.c`, `glyph.h` | the `ui_glyph` marks (33) and their cache; `check-glyphs` holds each to 32 strokes and 4 arrowheads |
| A row of tabs | `src/ds/tabs.c`, `tabs.h` | 11.3's tab row: `ds_tabs_draw` (the L1 and R1 glyphs, the tab on in **label**, the others in **meta** **text-dim**, the move between two), `ds_tabs_bar` (the **accent-ink** bar under the name on), `ds_tabs_turn`, `ds_tabs_p`. A row that goes round (MENU's, the in-game menu's) or one that ends at its first and last tab (Storage's cards, 11.32) |
| Page frame | `src/ds/page.c`, `page.h` | `ds_page_frame_of`, one column of boxes on the layout engine (the heading's band **page-body-y** tall, the body with two tiles and a line of words **page-news-drop** under them, the line of marks **page-line-over** over the keys, the keys on the foot inset); the heading (`ds_page_head`: `DS_HEAD_BALANCED`, `DS_HEAD_TWO`, `DS_HEAD_SUB`); the line of marks over the keys (`ds_page_line`, its tones `DS_TONE_*`); a line of words under the tiles (`ds_page_meta`); the foot (`ds_page_foot`). `page_top` (`src/usbdrive_screen.c`) draws the ground and Zyper and hands back the frame. |
| A question with two answers | `src/ds/confirm.c`, `confirm.h`; the questions `src/confirmq.c`, `confirmq.h` | 11.3: `ds_confirm_layout`, `ds_confirm_draw` (the heading, the question wrapped, the two slabs, the fill, B's glyph, the press). In `src/main.c`, `confirm_ask` runs one (`PANEL_CONFIRM`, its press kept in the panel's copy) and `confirm_preview` draws one for a shot. `check-confirm` |
| Tiles and the list | `src/ds/tiles.c`, `tiles.h` | `ds_tiles_draw`: `DS_TILES_ROW`, `DS_TILES_GRID`, `DS_TILES_LIST`. In `src/main.c`, `tiles_show` takes the style as the panel's kind (`PANEL_TILES`, `PANEL_TILES_GRID`, `PANEL_LIST`) and each tile's mark. |
| The grid | `src/gamegrid.c`, `gamegrid.h`; the rule `src/gridrule.c`, `gridrule.h` | 11.47: the shape from the art, the cells, the covers in them, the band; `check-gridrule` |
| The focus | `src/ds/focus.c`, `focus.h`; its pixels `src/focusgeo.c`, `focusgeo.h` | 3.5's Highlight on the home and the shelves: `ds_focus_marks_of` (what a choice draws for a cover or a still), `ds_focus_tile` (the focused item grown on whole pixels, or on its way), `ds_focus_ring`, `ds_focus_ring_in`, `ds_focus_bar`, `ds_focus_hairline`, `ds_focus_dim`, `ds_focus_sheen`, `ds_round_ring`, the glide's weights (`ds_focus_weights`); `ui_lift_focus` in `src/ui.c`. `check-focusgeo` holds the pixels to the Pixel 2's filter. |
| Panel | `src/ds/panel.c`, `panel.h` | `ds_panel_open` / `ds_panel_close` (the slab and its lift, at rest or posed through the caller's `ds_pass`), `ds_panel_slab`, `ds_panel_rule`, `ds_panel_legend`: the menus, the tiles, the list, Player 2's panel, the hotspot |
| Marks | `src/ds/mark.c`, `mark.h` | `ds_badge`, `ds_switch` (a switch as a mark), `ds_play_disc` (a cover's video snap), `ds_more` (more rows above or below, `DS_MORE_W` by `DS_MORE_H`, 24 by 12), `ds_bar` and `ds_bar_in` (a bar of any size and colors; one rule for a small fill: never shorter than its own round end) |
| Distances | `src/ds/sdf.h` | the segment, polygon and rounded-box distances the distance-field marks share: the status corner, the cover badges |
| Button hints | `src/keyhints.c`, `src/keyhints_draw.c`; `page_hint` in `src/home.c` | 11.4 |
| Menu panel | `src/menu_panel.c` (its slab `ds_panel_open`, its more marks `ds_more`) | 11.3 |
| What a list's cursor shows | `src/ds/hover.c`, `hover.h` | 11.3: a list's `ds_hover` (`menu_choice.hover`) - `show(k)` the choice in memory, `undo(kept)`, `draw(k, box)` its picture, `tick`, `end`, `rest_ms`, `own_sound` (the list's moves quiet, the show's click heard), `at` (told the cursor each pass: Rumble's level felt), `keep_header` (the page's band kept) - run by `ds_hover_run`: a show once per choice the cursor comes to, the kept one back on the cursor's return and when the list closes, before A's choice is applied. The runner tells a list its cursor after the keys and before the frame (`menu_style.at`). `check-hover` (its rules), `check-hover-sweep` (every list on five cards, nothing written). |
| A choice's picture | `src/ds/preview.c`, `preview.h` | 11.3: the column at an option list's left (`menu_pick_hover`): `ds_preview_layout` on the layout engine (the small screen a 4:3 leaf, **preview-note-gap**, the note's room in meta lines, the set's tallest), `ds_preview_screen_begin` / `ds_preview_screen_end` (the screen's ink, its **edge** frame of `DS_FRAME` and its corners `DS_RADIUS_ROW`, the focus fill's beside it), `ds_preview_note`; the column **preview-col-w**, to **preview-col-min** where the choices run long (`ds_preview_col_w`), **preview-gap** from the rows. The Display list's picture is `src/dmodepreview.c`, each mode placed as Diatom places it (`src/dmodefit.c`, `check-dmodefit`). |
| A row's scale | `src/ds/scale.c`, `scale.h` | 11.3: the graded bar a row carries as its value (`ds_scale_value`, `ds_scale_parse`), drawn by `menu_draw` in the page's scales' column (`ds_scale_draw`, `DS_SCALE_MIN_W`, `ds_scale_num_w`); `check-scale` holds the value's round trip and range and the knob's place in both themes. |
| A color chart | `src/ds/colorref.c`, `colorref.h` | 11.3: `ds_color_ref_draw`, the 24-patch chart, a grey ramp and the hues, tall in a column or wide in a list's picture. |
| Status corner | `src/status.c`; the charge's digits `src/topbar.c` (cell_digits) | 11.12. Its marks keep drawings of their own, by decision (2026-11-14, round 2 of the design system): at 30 units, 19 pixels on the panel (24 and 15 until 1.1.2-rc.1), each shows a state - a signal's lit arcs, a charge, a sweep - and is drawn for that size as a distance field, where `ui_glyph`'s are 56 to 72-unit marks for a choice. They share their distances (`src/ds/sdf.h`), not their shapes. |
| Zyper | `tools/zyperdef.py` → `src/zypermark.h`; `src/zyper.h` (`src/zyperhead.c`, `src/zyperbody.c`); `src/zyperdraw.c` | section 10 |
| Art | `res/` | the table below |

A page, as the Scraper's plan is built:

```c
ds_page_frame f = page_top(a, 1.0f);   /* the ground, Zyper, the frame */

ds_page_head(a->r, &f, DS_HEAD_SUB, title, plan_time, UI_GLYPH_CLOCK, 0);
/* the page's own content, from f.body_y between f.x0 and f.x1 */
ds_page_line(a->r, &f, items, 1);       /* marks and words over the keys */
ds_page_foot(a->r, &f, keys, words, 4, DS_PAGE_FOOT_GAP, DS_PAGE_FOOT_GAP_TIGHT);
```

A question in tiles says its style and each tile's mark; nothing reads a
name to decide either (`tile_glyph` did, and `tiles_are_list` took the
list's style from the first tile's mark, which cut "ScreenScraper"):

```c
static const int MARKS[3] = { UI_GLYPH_ARROWS, UI_GLYPH_FINISH, UI_GLYPH_CANCEL };

tiles_show(a, PANEL_TILES, heading, rows, n + 3, MARKS, 3, sel);
```

The art, where it comes from and what holds it:

| Set | Source | Made by | Read by | Held by |
|---|---|---|---|---|
| `res/system-icons` | `res/system-art/original/animations` | `make system-art` (`tools/systemart.py`, which writes `src/systemart_data.h` too) | `src/home.c`, Storage, File Transfer's page | `check-systemart` |
| Zyper's pictures | `tools/zyperdef.py` | `tools/genzyper.py`: `src/zypermark.h`, `res/readme/`, `res/web/*.svg`; `installer/tools/icons.sh`, `tools/site-art.sh` | `src/zyperhead.c`, `src/zyperdraw.c`, `src/noticeart.c` | `checkmark`, `check-zyperhead`, `check-zyper` |
| `res/fonts` | Lexend; Noto Sans SC and JP | as they come; `make cjk-font` | `ui_init`, `ui_fonts_for` (`DS_FONT_*`) | |
| `res/sounds` | `tools/designdef.py`'s voices | `make sounds` | `src/uisound_out.c` | `check-sounds` |
| `res/loading` | `tools/zyperdef.py` | `tools/genloading.py` | plastron's splash, once Zyper's loop lands (14) | `check-genloading`, by hand |
| `res/boot/first-start` | `tools/zyperdef.py`, `res/strings` | `tools/genfirststart.py` | plastron's splash | `check-genfirststart`, by hand (its text needs Pillow with Raqm) |
| `res/portmaster` pictures | `res/system-art/original/utility` | copies | PortMaster's install | `check-pmart` |
| `res/tour` | the launcher's own shots | `make tour-previews` | the tutorial | `check-tour-previews` |

Every system icon's source is in its catalogue and manifest with its
sha256 (`check-systemart`), and every one is ZyperOS's own: art that is not
ours to give never goes in, however well it would fit.

A change that moves a part and means to change nothing on the screen is
held to `make pixel-gate BASE=origin/main` (`tools/pixel-gate.py`): every
shot of `check-i18n-shots`, in every language and both themes, built at the
base and here and compared as pixels. A change meant to change the screen
shows the frames it changes in the before and after sheets it writes.

### 11.47 Power Button
*(Asked for on the Discord, 2026-11-15: "A long press on the power button
should be required to shut down. My Pixel shuts down after a momentary press,
which is too easy to do accidentally." My pick: a MENU setting.)*
**Power Button** in MENU's System tab, over Auto Off, the first of the rows
about the handheld going off: **Press**, the default on every card, POWER
pressed saves the game and turns the handheld off, as it always has; **Hold**,
POWER held for **hold-power**, one second (my pick, 2026-11-17; the
charging screen's Hold (POWER) to start is the same second,
11.25), with the pill of 11.6 filling while it is held. Two choices, so A switches it, as Left and Right do, heard as a ring.

One rule wherever POWER is read (src/powerhold.h): every screen of the
launcher, its watch over a game and over a program it waits for, and
portkeys over a port, so a hold is the same second whichever of them
reads it, and one begun in a game and ended in the in-game menu is still one
hold. What is not a turn-off stays a press: POWER starts an off handheld (the
power chip's), and during the charging screen's send-off a press starts
ZyperOS, as from off; the hold that starts ZyperOS from the charging screen
is taken by it: the turn-off's second is that screen's second too, and the
charging screen reads no turn-off, so it never turns it off. Holding
POWER about 10 s is still the power chip's own cut, for a handheld that does
not answer. With Hold on, Controls says "Hold: save and turn off" ("Hold:
turn off", "Hold: quit and turn off" over a port), and the tutorial's POWER
step says "Hold POWER to save and turn off." and lands on the hold.

**While music plays** *(asked for on the Discord, 2026-12-02: a short press
of POWER as a lock screen, to keep the music going; my pick, 2026-12-10)*,
one rule for every player, on Press or on Hold: a click of POWER locks the
handheld (11.61's one lock, as MENU+L2 on that screen) and the music goes
on; POWER held for **hold-power** fills the pill as on Hold and turns the
handheld off. So a player on Press sees the hold too, and learns it where a
click no longer turns off. Music is MP4 playing a song, a book or a **video**:
not paused, not the menu's own music (11.44). A video was left out at first
(it keeps the screen lit, and is watched); *my pick, 2026-12-11:* a click of
POWER during a video locks as it does over a song, and the video does not
pause. The lock (11.61) keeps a video in sight, so the picture stays lit and
the sound and the position go on; the panel shows as it locks and while the
pair is held, as over any video. A video paused is as a song paused: a click
turns off on Press. With none playing, the row is as above. Whether music plays is
read as POWER goes down, and that press keeps its meaning if the music ends
or starts while it is held (src/powerhold.h). On every screen of the
launcher and over a Diatom game, where the launcher reads the key: over a
game the launcher pauses it (PAUSE, and the PAUSED that answers it is the
lock's) and locks over it as MENU+L2 does. Under the lock, music playing,
POWER is no blocked key (11.14). Over your PICO-8, which MP4 plays on over
(11.55), portkeys reads the key, and MP4 heard is the equalizer's shared
file's cut that MP4's follower sets for PICO-8's quiet: a click starts the
launcher's lock over the program as MENU+L2 does, and the lock reads the same
cut. Every other program stops MP4, so POWER there keeps to the row; a game
run the slow way (no resident Diatom) has no lock, and a click there does
nothing. `make check-powerlock` walks it on the host launcher,
`check-portkeys-flow` portkeys's half, `check-powerhold` and
`check-mp4lock` the rules.

### 11.48 Home Systems and Recents
*(Asked for on the Discord, 2026-11-15: "can we have the option to hide/reveal
ROM sections on the main menu? I'd like to hide the Ports menu". My picks: a
page of switches in MENU, and a new group, Recents, beside Favorites.)*

**Recents** is a group like Favorites: the ten games played last, from the
play time's sessions (src/stats.h, `stats_recent`), newest first, from every
system with games, on the home or turned off it. It sits right after Favorites, first when there is
none, and is named **Recents** in the language that is on. Its card is a
placeholder until a real design comes: a pixel-art clock with ZyperOS's lime
rim, its minute hand stepping between twelve and one in two poses of 400 ms,
as Favorites' heart beats (res/system-art/original/placeholders/recents.py).
Its shelf's order is **Last Played** as it ships, so the game just played is
first; it is built again when a game ends, and MENU > Sort By sorts it
otherwise, kept by its tag as Favorites' is. Its MENU is Favorites': Games,
Random Game, Sort By, View, and one more, Card Picture (below). With nothing
played yet there is no Recents card, as an empty Favorites shows none: a
card should lead somewhere.

**When it was last played** *(1.1.0-rc.8: Recents shows when
each game was last played)*: under the focused game's name, its own system and
when it was last started, "PICO-8 · today 14:02", in the words the Screenshots
shelf says when a shot was taken (11.68, src/stats.h's `stats_when`): the
calendar's days as Played says them, "yesterday 21:40", "3d ago" past
yesterday, the clock for today and yesterday as MENU > Clock has it. The
start, not the end, so the line agrees with Recents' order: a game further
along the shelf never says it was played later. In every View, where the
system line already goes (11.1): on the cover row in the second line's
place, or leading the line below when it does not fit there; in the Grid's
band; in the List's panel, on two lines at its dot when the panel is too
narrow for both ("Game Boy Advance", "today 09:12"), so the time is never
the part cut; on the Video view's card, the rest of the line (Played) on a
line of its own when the card is too narrow for it all. Nothing is read for
it: the time is the session row Recents is built from.

**Every game played**, a program of its own too *(1.1.0-rc.8: Recents
left out PICO-8 games, and so did the play time)*.
Your PICO-8 and Splore (11.55), OpenBOR, the standalone Flycast and a port
run with no launcher beside them, and until 2026-11-20 no session was kept
for them: a cart played on your PICO-8 was on neither Recents nor Played nor
the play time, where fake08's was. Now the launcher hands the session over with
the program: its row in the library at once, open, and a note in `/tmp` of
when it began; launch.sh closes it the moment the program ends, Quit, POWER,
Auto Off or a flat battery, before anything powers off (`zyperos.elf
--port-played`), and the launcher's own start closes one still open. The time
is the system's monotonic clock's, which a clock set by the network does not
move. A power cut while the program runs leaves the game on Recents, its time
short by that session, as a crash is. Splore counts, since its carts are
played there; Recents' Games and Random Game leave it out, as the PICO-8
shelf's do. PortMaster itself does not: it installs games and is none.
A Diatom game run the slow way (no resident Diatom) is timed now as well.
`make check-recents-played` and `check-stats` hold it.

**Card Picture** *(NextUI's top ten, and my pick in the Library lab,
2026-11-19: covers on a new card, and the player picks between the two in
Recents' MENU)*, the fifth row of Recents' MENU,
under View: **Cover**, as it ships, or **Last Screen**. Two choices, and A
opens them as a list all the same (11.3), the Recents game under the cursor
as each one shows it in the picture beside them and a sentence under it
("The screen where you stopped, the cover small in its corner."); Left and
Right turn it over, and the shelf under the menu turns with it. Kept in the
device's database, `recents.picture` ("screen"; absent is Cover).
**Last Screen** is each card the screen the game was left on: the picture
Diatom writes beside the resume point as the game ends (Quit, POWER, Auto
Off: `<rom>.auto.bmp`, the core's own frame), scaled up whole by the
nearest pixel toward 448 units high, its pixels kept sharp, with the
game's cover in its lower left corner, 30% of the card's height, inset 4%,
over a soft shadow (40% ink, down and right), its corners round by 5% of
its height; a game with no cover file has its generated card there, as its
shelf shows it (src/screencard.h). A card is as wide as its picture is:
a Game Boy Advance's 3:2, a SNES's 8:7. A game with no resume point shows
its cover. On the cover row, the Grid and the list alike. Nothing new is
saved and nothing runs while a game plays: the picture is the resume
point's own, and the card is made once on the art workers (texload's
`texload_want_screen`), never on the frame. It is art of no theme, so a
change of theme keeps it; it has no sheen or sharpen (8.2), which are a
generated card's. Host shots: `shelf-recents-screen`,
`shelf-recents-screen-grid`, `recents-menu-picture`, `recents-picture-list`
and `recents-picture-list-cover`, each game's resume picture made up by
tools/i18n-shots.py (`scene_bmp`).

**Home Systems** in MENU's Display tab, under System Order: its value
**All**, or how many of them are on ("8 of 10"); A opens its page. The page
lists Favorites, Recents, Collections (11.56; its row once the card has
a collection, as a system has one only with games) and Screenshots (11.68;
its row once the card has a shot), a rule, then every system
the card has games for, in the home's order (a system with none is not on the home, so not on
the page either), each **On** or **Off**, Left, Right or A turning it over,
heard as a ring, as LED Lights' parts are. Under a rule, the note: "Games
stay on the card." All of them On as they ship. A system turned off leaves
the home, and with it Random Game and Search; its games stay on Favorites,
Recents and Collections (11.56), start from there on the system's own core and display, and resume
there at the next start after a power-off (on Recents, else Favorites), as
they stay on the card and in File Transfer; its shelf comes back the moment it
is on again. *(Davistoa on the Discord, 2026-11-19, hides every system and
lives in Favorites; my OK.)* The systems turned off keep their listings after
the home's shelves (`app.parked`, `sys_kept`), so Favorites, Recents and
Collections resolve against them as against the home's; `make check-homesys-groups`
holds it on the host launcher. On a handheld without GPU frames (the Brick's profile today,
`plat_gpu_frames`), a system whose cores need them (config/systems.cfg's
`needs` lines: the Dreamcast, NAOMI, Atomiswave, the N64, the PSP and
Saturn) leaves the home the same way, and is no row of this page, since it
could not be turned on; its games stay on the card, in File Transfer and on
the Storage page. The last system on cannot be turned off, since a home with no system
is the empty home's, which says the card has no games: its row is dead, and a
second note says why ("One system stays on the home."). The home is built
again once, as the page closes on a change, from the saved library, keeping
the player's place (`shelves_reload`). The setting is one word in the device
database, `home.hidden`: the tags that are off ("PRT,RECENT"; Collections' is COLL, Screenshots' SHOT),
so a new system is On without anyone saying so (src/homesys.h). Host shots:
`--homesys-page ROW`. ZyperOS Installer's **Systems** step sets it for a card
it erases, before there is a database: the tags it turned off go in
`zyperos-home.txt` on the boot partition, launch.sh copies the file beside the
database at the first start, and the launcher puts its `hidden=` line in
`home.hidden` once, when the card has no setting of its own, and takes the copy
away (`homesys_setup`; `make check-homesys-setup`). A home left with no game at
all, every system the card has games for turned off and no group with a game
of theirs (the installer's step can leave a card so, as can the one system on
whose games leave the card), shows those systems all the same, each time the
home is built, rather than the empty home, which would say the card has none;
`home.hidden` stays as it is, and from the next start a favorite or a game
played is a group with a game, which is then the home (`show_off_systems`;
my OK, 2026-12-03; `make check-homesys-setup`).


### 11.49 Achievements for offline
*(Asked for on the Discord, 2026-11-15: "being able to cache achievements in
advance vs having to load the game while on WiFi would greatly enhance RA
offline feature. Think of it like a scraper for achievements." So the page is
the Scraper's (11.19), in its look.)*

MENU > Downloads > **Achievements** (11.53; MENU > **Achievements** until
the Downloads row took its place) opens a page where A once went straight to the
sign-in keyboard; the account is now MENU > Connections' **RetroAchievements**
row (11.53), and **Y**, and **A** while nobody is signed in, close the page and
open MENU there with the cursor on it. Three states, as the Scraper's page:

**The plan.** The heading **Achievements**, under it about how long a
download takes (`about 3 min`), `Every game checked`, `Link your account`
or `needs Wi-Fi`. Each system with games RetroAchievements could know (a
console id in src/radl.c's table) is its icon over one tick, lit when every
game of it was asked about. Two tiles, Flash Drive's: **Ready Offline** (a
tick) with the games whose set is on the card and on how many systems, and
**To Download** (an arrow into a tray) with the games never asked and what
they will add to the card (`+14 MB`, 0.12 MB a game: a set and its badges for
the seven in ten RetroAchievements knows), `all checked` at none. Over the
keys the size to fetch (the card's room beside it only under 2 GB free) and
the games RetroAchievements has nothing for. Keys: A Download, Y Account, B
Close.

**The run** (src/radl.c, a step a frame). The game being asked about beside
Zyper; its system's icon and the bar, `214 / 553` games looked at. The body
is the set that came last, `Just added: Mega Man 2 · 82 achievements` (the
heading has moved on to the next game by then), its first twelve
badges in two rows of six, each landing 45 ms after the one before (420 ms,
from 80% and 24 px low). Over the keys the counts as marks (ready, new,
none) and the time left at the run's own pace; or, in **warning**, why it
waits: `Waiting for Wi-Fi`, `RetroAchievements asked for a pause · 0:42`
(a 429, counted down), `No answer · trying again in 0:12`; or
`Identifying games · 12 / 31` while a system's new files are hashed. B
is **Continue in background**: the page closes and the run goes on behind
the screens, as the Scraper's does (11.19), on a network slot of its own
beside it; Y stops, and the next download starts from what is missing.

**Done.** Titled by what happened: **All done** when the run ended on its
own; **Stopped** when B stopped it, the card filled or RetroAchievements
stopped answering, the reason under it (`Not enough room on the card`,
`RetroAchievements is not answering`); **Sign in again** when it refused the
account (`RetroAchievements refused the account`), and then A opens the
account's row, which says **Sign in again**. A wall of the first badge of each set that came, two
rows of seven; the counts as marks; over the keys `393 games ready offline ·
57 earned on your account`. A Again, B Close. The side lights' **done** at a
run that ended well.

The "not checked yet" message (A on a game's Achievements row) names it:
"...or with Download in MENU > Downloads." Host shots: `--radl-page
STATE`, 0 to 14 (src/radl_screen.c).

### 11.50 The screens' shader
*(2026-11-17 and 11-18: the Shader setting did not reach the launcher's
own screens, only games; the Shader row opened from
the home is for the menus themselves, and from a system or a game it is
for that system or game.)*

**MENU > Display > Shader**, opened from the home, is ZyperOS's own screens'
shader: the home, the shelves, the menus, the pages, the charging screen,
every screen while no game is up. Its choices are **Off** and the four old
screens the handheld draws (CRT, CRT Curved, Scanlines, LCD Grid);
Sharp-Shimmerless sizes a game's pixels, and these screens have none to
size, so it is not offered. **Strength** under it, 10% to 100%, while it is
an old screen. Off and 100% to start with, so nothing changes for anybody who
never picks one. On a handheld whose GPU draws no old screen (the Smart Pro)
both rows are gone from MENU.

**A system's menu and the in-game menu** set that system's shader, for its
games, as they did (9; shader.<TAG>). Up to 1.0.6 MENU's row set every
system's at once, kept as `shader`; that key stays what a system with no
choice of its own plays with, so every game looks as it did before the
update. The screens' own are new keys, `launcher_shader` and
`launcher_strength`, and start Off.

**What it draws** (src/screenfx.h). A game's shader redraws a few hundred
pixels as an old screen shows them; ZyperOS's screens are drawn at the
panel's own pixels, words and all, and drawn smaller they would blur. So
here the old screen is the glass: the frame as it is, times what Diatom's
own shader makes of a white 320x240 picture filling the panel (its
scanlines, its grille, its grid, its dark curved edge), and for CRT Curved
the frame bent by Diatom's curve as well. On the Pixel 2 each line of that
picture is two rows of the panel, its middle on a row (Diatom's own phase
there would light both rows alike, and the CRT would show no lines). The
words stay sharp. make check-screenfx holds the picture to Diatom's
arithmetic (tools/shaderdemo.c's port of its GLSL) at a game's size.

**What it costs.** The picture is made once a shader, strength and size,
on the CPU, into a texture of its own (writing into the one the last frame
drew with waits for the GPU): on the Pixel 2 14 to 28 ms, CRT Curved about
65 ms, 44 at the launcher's start, from tables so no pixel takes a cosine
or a root. The last six made are kept (1.2 MB each at 640x480, 7 MB at
most), so a list's cursor pays for each choice once, the first time it
lands on it, and never again while it stays among the six. Each frame shows it with one more textured pass at the panel's
size, a multiply; CRT Curved draws the frame through a 16 x 12 mesh in
place of the plain copy, its edge moved in onto the picture's (SDL 2
draws nothing for a mesh with a texture point outside it). Off is the
plain copy alone, exactly as before: no picture, no pass. Measured on the
Pixel 2 with CRT Curved, the costliest: the home in Spotlight, Gallery and
Grid and a shelf with art and with name cards all at the panel's 60, as
with Off; the GPU's clock up to 60 MHz higher while the screen moves, and
on a still screen the same 200 MHz as Off.

**While a game is up** (from its start to its end, the in-game menu and
what it opens, a port's menu) the screens' shader is off: what ZyperOS draws
then is over the game, whose own shader is its frame's. A video in the
player plays as it is.

**The list.** A on the row opens its choices, as Theme's lists (11.42): the
choice under the cursor is on the whole screen at once, the list and the
menu under it too, nothing saved until A, the kept one back when the list
closes. No picture column: the screen is the picture. One note under every
choice, what the row is for: "For the home and the menus. Each system has
its own." The Strength list the same, its step on the whole screen.

Host shots: `screens-crt-curved-home`, `screens-scanlines-shelf`,
`screens-lcd-menu`, and MENU's `menu-shader`, `menu-shader-list`,
`menu-strength` with the screens' shader on (tools/i18n-shots.py).

### 11.51 LCD No Backlight
*(Asked for on Discord, 2026-11-18: the Game Boy Color and the Game Boy
Advance had no backlight, so white was the screen itself, not a glow. An
idea from mattakins's Pixel Transparency for RetroArch; ZyperOS's shader is
its own, LCD Grid's with a step after its read.)*

**What it is.** A shader for the Game Boy's three alone (GB, GBC, GBA): their
LCD grid as the screen looked with nothing lit behind it. A light pixel let
the light through to the reflective backing, so a white background was that
backing's dull, slightly green grey (0.78, 0.80, 0.71), and the dark pixels
sat on it. Each pixel goes toward the backing by its luma squared, a soft
curve: white is the backing, black stays black, a dark grey moves a little.
The liquid crystal sits above the backing, so a dark pixel casts a shadow on
it, 0.4 of a game pixel down and to the right, 35% dark at most, with a
quarter-pixel soft edge and no blur; it shows only through light pixels.
LCD Grid's grid over all of it. Strength scales the backing's share, the
shadow and the grid together; 10% is close to Sharp-Shimmerless.

**Where it is offered.** SHADERS' `only` (src/app.h, `shader_for`): the
systems' rows (the system menu's Shader and the in-game Display tab's) list
it on those three shelves and their games, a Favorite's by its own system,
and nowhere else. Never ZyperOS's own screens (11.50): it changes what a
game's light pixels are, and the screens' white is the theme's. A card
that names it for another system, `shader.<TAG>` or the old `shader` key
(an edited database), gets that system's default instead: the old key's
where that is for it, else Off. `launcher_shader` naming it is Off. Off by
default everywhere, as every shader. Where the old screens are drawn (the
profile's `gpu_shaders`: the Pixel 2, the Brick and the Smart Pro).

**What it costs.** Diatom's `lcd-unlit` filter (diatom/port/pixel2.c): LCD
Grid's one texture read and its arithmetic, then one more read for the
shadow, a sharp-bilinear point at the texel up and left, and a few sums.
Two reads a pixel, where the others but the CRT take one; a Game Boy's
picture is small, so the GPU has room. Measured on the Pixel 2 (2026-11-18,
Metroid Fusion, a fresh start each, a minute of px2-perf, power medium):
LCD Grid 60.1 frames a second, the GPU at 300 MHz, the CPU at 790-797 MHz;
LCD No Backlight the same 60.1, 300 MHz and 772-814 MHz, no clock climbed
in either. With the GPU held at its lowest step, 200 MHz, both still show
60.1 and miss no refresh. tools/shaderdemo-device.sh puts the device's
picture within 1 level of tools/shaderdemo.c's (mean 0.27).

**Its picture.** The Shader list's picture of it (11.3, a choice with a
picture) is a Game Boy Color's 160x144 scene of ZyperOS's own on white,
at Original Shape's square pixels (tools/shaderdemo.c `draw_handheld`): the
same Zyper, score and ledge as the others' scene, which has almost no white
to change.

Host shots: `gamemenu-shader-lcd-unlit`, `gamemenu-shader-list-lcd-unlit`,
`system-menu-shader-list-gba`, and where it is not offered with a card that
names it, `system-menu-shader-list-snes` and `menu-shader-list-unlit`
(tools/i18n-shots.py).

### 11.52 On-Screen Stats: what FPS and Speed say
*(Found on 1.0.6: a Dreamcast game that runs at 30 fps showed 0.5x, at full
speed.)*

**FPS is the pictures.** The new pictures the game makes a second: the core's
video callbacks that brought one, over half a second of the game's time (the
menu's is left out), said twice a second. A repeat, a NULL frame, is not one.
A game that draws every second frame reads 30, and one that draws every third
reads 20. A frame run undrawn under `frameskip=late` is not one either: the
core (DSperate) hands over the last picture again and the panel does not get
it, so a DS game that leaves out two frames in three reads 20, where 1.1.0 said
60. In fast forward it is what the core made, not what the panel showed:
2x of a game at 60 reads 120. A core that resends the same picture, not a NULL
frame, is counted at every call, since a picture cannot be told from the last
without a compare, which a frame does not pay for.

**Speed is the emulation.** The frames the core emulated a second, against the
frame rate it announces (`retro_get_system_av_info`): 1.00x at the game's own
speed, 0.67x for a core that gets two thirds of it done, the step in fast
forward (1.5x, 2x, 3x), and at Max what the handheld reached (12.6x; 99.9x at
most, where it held 9.9x before Max). It does not move with how often the game draws, so a
game at 30 fps at full speed is 30 fps and 1.00x, and shows no speed at all
(the line says Speed only when it is off 0.98x to 1.02x, or is the only item).

**What a frame is.** A core says a game draws less than it runs in one of two
ways. Its `retro_run` is one frame and the picture is repeated: the calls are
the frames. Or its `retro_run` runs until the game shows a new picture, so at
30 fps it is two frames long, and at 20 three: PPSSPP, Flycast,
ParallelN64's `fullspeed` (`pixel2_coreopts.c`). Such a core is called 30 times
a second at full speed, and counting the calls said 0.5x. A longer call has no
sign in the API, but it brings its frames' sound, and a core's sound is its
emulated time, on whichever thread it makes it: the frames of a window are the
sound it made, as frames, when that is more than its calls (`emumeter.h`).
Never fewer than the calls, so a core that made no sound (muted; Flycast's in
fast forward) is counted by its calls as before; a core too slow for its game
makes less sound and reads under 1x. The sound is judged over the window whole,
and a little over the calls, 5%, is the sound's pieces and not a longer call.

**The same in the now file.** `frames` in Diatom's now file (`now.h`), which
px2-perf turns into the game's speed against the clock, counts the frames
emulated, so it says what the overlay says.

**What it costs.** A frame pays two adds, the sound (relaxed and atomic, since
a core's thread makes sound too) and the pictures. A turn pays one compare. A
window, twice a second, a few multiplications. Off or on, nothing else.

Checked with the stub core, which can repeat every second picture
(`STUBCORE_DUPE`) or run two or three frames in a call (`STUBCORE_SPAN`):
`make check-hudspeed` (end to end, 1.00x and 30 fps for each, below 1x for a
slow core and the step in fast forward) and `make check-emumeter` (the rule).

### 11.53 Downloads
*(My picks in the downloads lab, 2026-11-19: one place for every download of
game data, its name **Downloads**, one door - the Scraper and Achievements
rows go - a list with Download on top, everything but videos in it from the
start, side by side, one stream, continue in the background and wait in a
game, the rest goes on when ScreenScraper's day runs out. 1.1.0's first page
was a MENU panel; I saw it on the Pixel 2 and it was not the design I picked,
so this is the lab's page, screen by screen.)*

MENU > Games > **Downloads**, where Scraper was, opens a page (the Flash
Drive pages' frame, src/ds/page.h; src/dl_screen.c): Zyper beside the
heading, a second line under it in **meta** **text-soft** with its mark - a
clock and `about 12 min`, the Wi-Fi mark and `Needs Wi-Fi`, a tick and
`Everything is here`, the arrow into a tray and `Downloading · 41%` - the
body, one line over the keys, the keys. A console's menu has the same page
for that console alone where Box Art was (its row is **Downloads**, its
value the console's count), its name as the heading.

**The hub.** A list in rows DS_LINE_MENU tall on the ground, the focus fill
(**accent**, **radius-row**) gliding over **quick**: **Download**, a rule,
then each kind with its mark - **Covers** (a cover), **Videos** (a screen and
a play mark), **Names and Details** (an open book), **Achievements** (a cup),
**Cheats** (a wand) -
its name in **menu** and its value in **meta** **text-dim**: `41 missing`,
`63 to fetch`, `199 to look up`, `150 to download`, `Complete`, `Ready
offline`, `Off` (the row in **text-dim**), `Link your account` (Videos and
Names and Details with no ScreenScraper account, Achievements with no
RetroAchievements one; below), and while its lane runs how far it has got
(`37%`). Download's value
is the size and the time of every kind that is in, the lanes side by side so
the longer of the two (`186 MB · about 12 min`), `Nothing to fetch`, `Needs
Wi-Fi` or `Downloading · 41%`. Over the keys: on Download what it adds and
the card's room (`186 MB to fetch · 11.2 GB free`, in **warning** when it
would leave less than 200 MB, and then A says "Not enough room on the
card"), or `It all works offline now`; on a kind where it comes from and its
room (`150 MB on the card · libretro first`); with no network the Pixel 2's
"A Wi-Fi adapter or a phone by USB works too." or the Brick's "Connect in
MENU > Connections > Wi-Fi.". Keys: A Download (Open while a run goes on), Y
Systems, START Settings, B Close; on a kind A Open, `< >` On/Off, Y Systems,
START Settings, B Close. **LEFT** and **RIGHT** on a kind take it in or out of
Download (`dl.off.covers`, `dl.off.videos`, `dl.off.ach`; Names and Details is
the Scraper's own `scraper.names`) and its size and time change at once; in
with no system's switch on, every system's goes on (the lab's rule). The
cursor opens on Download, so A, A from MENU gets everything.

**Cheats**, the fifth kind (a wand): libretro's cheat list (src/cheatsdl.h),
on its own lane and network slot beside the other two (DLQ_CHT,
NET_SLOT_CHT). A run reads the last 64 KB of the buildbot's `cheats.zip`
(where its index is), then the 4.3 MB index once a rebuild (kept on the card
with its place and size), then only the entries that match the card's games,
by byte ranges, each inflated and checked against the index's CRC-32. A game
matches by its ROM's name, then that name with a code type after it, then
libretro's loose title rule and the same region. The files are the in-game
list's (11.66) contract: `Cheats/<Roms folder>/.libretro/<ROM base>/<the
entry's name>` written as .part and renamed, `.none` for a game libretro has
none for, your own `Cheats/<Roms folder>/<ROM base>.cht` never touched. Its
row says `640 to check` or `Ready offline`; its page Ready Offline and To
Download, `From libretro-database · CC BY-SA 4.0` or `CC BY-SA 4.0 · 19 games
have none`; Systems has its column (`dl.off.cheats.<folder>`), a game its
mark and its panel row; On the Card deletes the downloaded ones (and the
in-game list's switches: cheats that were on turn off). In Download from the
start (my pick: everything but videos). An update: Download runs the lane at
least once a day while some games have cheats, and a game's files come again
only when their checksums changed. `cheats_dl_one_begin` and `_step` get one
game's, for the in-game list's empty state.

**Loading.** The page draws at once. Its counts (src/dlcount.h) are the
Scraper's and the achievements download's own, a system at a time, at most
DL_COUNT_MS of a frame: until the first count ends the second line and every
value say `Counting…`; after it, the last count shows at once and a new one
goes behind it. The achievements count reads each system's .cheevos folder
once (radl_plan_one) instead of looking for a game's set and its .none one by
one, which on a FAT card walked the folder for every game. The switches are
read when the totals are made, so Left and Right never count again. The log
says how long a count took (`downloads: counted 12 systems in 840 ms`).

**No games yet.** A card with no games is counted too, at once, and the page
says so: the shelf mark and `No games yet` (the empty home's words) as the
second line, Download and the kinds in **text-dim** with no value and no
focus, over the keys the transfer mark and "Add games to the card first.",
and the keys START Settings and B Close;
A, Y, Up, Down, Left and Right play **deny**. MENU's row says `No games`.
*(My R36S on 1.1.1-rc.1, an empty card: the page said `Counting…` for
good. A card with no system was never counted, and the page took its turn
after a count that had already ended; `make check-dl-empty` holds it, with
one game and with PICO-8 carts alone.)*

**A kind's page** (A on Covers, Videos, Names and Details): the kind's name
as the heading, the time under it; each system's icon over a tick (lit when
it lacks nothing, the icon dim when the system's switch is off; nine at
most, or eight and `+N`); two **raised** tiles, what the card has (On the
Card, Named) and what a download adds (Missing, To Download, To Look Up) with
its size; over the keys what it adds and from where. A downloads that kind
alone, X is Videos for (Videos), Y Systems, B Back. **Achievements** opens
1.0.6's page (11.49), its B Back.

**Systems** (Y): a row per system (its icon and name), a column per kind
under the kind's mark: the count missing in **text**, a tick in
**accent-ink**, a dash in **text-dim** when it is off. A ring of
**accent-ink** on the cell; over the keys the cell in words (`NES · Names and
Details · 30 to look up`). Up and Down go round, Left and Right stop at the
ends. A switches the cell (covers `scraper.covers.<folder>`, videos
`snaps.get.<folder>`, names `dl.names.<folder>` - the covers switch until
set apart -, achievements `dl.off.ach.<folder>`); X deletes the system's
videos or achievement sets after a question; Y opens its games.

**A system's games** (Y on a row): the system's name, `96 games`, a list of
its games with a mark per kind at its right - lit (on the card), dim
(missing), struck (RetroAchievements has none) - and under it what the game
has and lacks. A opens **the game's panel** (11.3): Cover, Video, Names and
Details, Achievements, Cheats with their values (a video not on the card is
`None`), and **Get What's Missing** (no rule: six rows fill a panel). A on
Cover or Video opens its Cover and Video page (11.34); A on Names or
Achievements gets them, and Get What's Missing everything it lacks, in the
panel, each value `Getting…` until its file lands: names with the cover and
the video in one ScreenScraper request, the set by the game's hash as a
first play gets it.

**Settings** (START), a panel: **SteamGridDB** with its key, **Video
Snaps** (11.19's page), **Names and Details** (On or Off), **On the Card**
(each kind's room; A on Videos or Achievements deletes them all after a
question (11.3); Covers and Names say why they are not deleted here).

**The accounts** are not Downloads' but MENU > Connections' last two rows,
**ScreenScraper** and **RetroAchievements**, under Developer Mode, and each
row is the account's page: no page opens from it. *(My picks in the accounts
lab, 2026-12-08 and 12-09: the row carries the state and the action, at the
bottom of Connections; a kind that needs an account opens Connections at its
row; one phrase, `Link your account`, for both services. Until then they
were rows of this Settings panel, where nothing said to look, and A on a
kind that needed one was a **deny** and nothing else.)* The value says where
the account is: **Link** (ScreenScraper) or **Sign in** (RetroAchievements)
with none, `Linked as tarik` with one, **Sign in again** after the last
sign-in from the row failed or RetroAchievements refused the account in a
download (until a sign-in works or the account goes; not kept over a
power-off), and `Not in this build` for ScreenScraper in a build made
without its key. A does what the value says: with none, the sign-in, the
user name and then the password on one keyboard (11.5's; Done on the name
goes on to the password with the keyboard up, MENU leaves it), then
`Signing in...` while the service is asked, and the row says how it went
(Zyper's hop and `Linked as`, or a message why and **Sign in again**, Zyper's
shrug); linked, one question, **Unlink** ("Unlink the ScreenScraper
account?") or **Sign Out** ("Sign out of RetroAchievements?", earned
achievements stay on the account and unlocks still waiting stay in their
queue), and the row says **Link** or **Sign in** again; in a build with no
key, a message that it has none. A on either is heard as **accept**, as a
row that opens a page, not as one that goes round (they have no choices).
A handheld with no radio and no phone's way
out (a Pixel 2 with no Wi-Fi adapter) has neither row, as it has no Wi-Fi
rows: an account nobody can reach is a row that can only fail.

**A kind that needs an account sends the player to it.** A on Videos' or
Names and Details' page with no ScreenScraper account, A on a Systems cell
of such a kind, A on the Achievements page (11.49) with no RetroAchievements
account or after it was refused, and A on **Sign in again** at a run's end
play **accept**, close Downloads, and open MENU on Connections with the
cursor on the account's row, the tab row sliding to it as L1 and R1 slide it.
B closes MENU onto the shelf: the page is not kept. From a console's own
menu (its Downloads row) the ZyperOS menu is the home's, so the shelf goes up
to the systems row, as B would, and MENU opens there; B leaves the console's
card under the cursor. A device with neither row plays **deny**.
(`make check-accounts-redirect` walks the three ways in desk mode.)

**The run**, one stream for every lane (src/dlq.h): the game being asked
about as the heading (the art lane's, else the achievements lane's); under
it its system's icon, the kind's mark, the source's mark (a cloud
ScreenScraper, books on a shelf libretro, a grid SteamGridDB, the cup
RetroAchievements), the bar and `214 / 573`. What came last lands big at the
left over 520 ms while the six before it move one place along (the
Scraper's run, 11.19): each is the game's cover, or its card with no art (11.1's
one name treatment, painted on a thread of its own) when it has none, with a
lime corner mark for what came - a play mark, the
book, the cup and the set's count. Over the keys: the counts per kind as
marks and the time left beside a clock, or in **warning** why it waits -
`Waiting for Wi-Fi`, `RetroAchievements asked for a pause · 0:42`. B
Continue in background (the page closes, the corner's ring shows it, MENU's
row says `Downloading · 41%`), Y Stop. What came is the run's, not the
page's (1.1.0-rc.3 opened again on empty tiles): the launcher keeps the
newest fourteen for the session, with what lands while the page is closed
or a game waits, and the page opened again shows the stream and the wall as
they were, the pictures it showed at once and the others as they are read;
a new run starts them again, and once its end has been seen they go. Not
over a power-off: POWER stops the run. **Done**: **All done**, **Stopped**
(why under it) or **Sign in again**; the wall of what came (fourteen at
most), the counts, and over the keys `It all works offline now` or `The
next download starts from what is missing`. A Again (from what is missing,
once the card is counted), B Close. A run that ends well behind the screens
says so in Zyper's bubble on the shelf: `Downloads done`, `41 covers · 150
achievement sets`.

The top bar's download mark (11.12) is the row's whole 30: its ring and its
arrow take the battery outline's 4-unit stroke and its ring is whole in
**text-dim**, swept in **accent-ink**, so it stands as tall and as heavy as
the fan and the battery.

Host shots: `--downloads STATE`, 0 the hub, 1 a run going on, 2 everything
done, 3 no network and nobody signed in, 4 Settings, 5 counting, 6 on
Covers, 7 Covers out, 8 to 10 the kinds' pages, 11 Systems, 12 a system's
games, 13 a game's panel, 14 the run, 15 waiting for Wi-Fi, 16 paused, 17
done, 18 stopped, 19 On the Card, 21 a console's page, 22 Videos for, 23
Cheats' page.

### 11.54 Rumble
*(Asked for on the Discord after 1.0.6: turn the motor down or off. My picks
in the Sound lab, 2026-11-19: four levels, Low 35% and Medium 65% of what a
game asks, a row in MENU and in a game's Controls tab.)*

**The levels.** **Off**, **Low**, **Medium**, **Full**: none, 35% and 65% of
the strength a game asks the motor for, and all of it, as ZyperOS always ran
it. A new card is Full, so nobody who leaves the row alone feels a change.
The level multiplies a system's own share (systems.cfg's `rumble|` lines:
Doom's 35%, whose every shot rumbled), so Low on Doom is 12%; a level above
Off never rounds to nothing (src/rumble.h, `rumble_run_pct`).

**MENU > Sound > Rumble**, the Sound tab's last row, under Menu Music: the
level for every game. Left and Right step it and stop at Off and Full,
heard as Auto Off is (move when it moved, edge when it did not); A opens the
four as a list with a note under it: "No rumble at all.", "35% of what a
game asks.", "65% of what a game asks." or "As strong as each game asks."
(one sentence each: the note has two lines, and German's and French's
second sentence did not fit). **Each step is felt**: the motor buzzes
once, 160 ms, at the level it comes to, and in the list the level under the
cursor buzzes as the cursor comes onto it (Off is still). Only on a handheld
with a motor ZyperOS runs (the profile's `rumble`): the Pixel 2 and the Brick,
whose motor (GPIO 227 on the axp2202's bldo3 rail) two testers felt buzz in
November 2026. The R36S and the Smart Pro have no row.

**In a game, the Controls tab's Rumble row**, under the Pak: only for a game
whose core asked for the motor (Diatom answers PAUSED with `rumble=1`), on a
handheld with one. It is the level of what Applies To shows, This Game or
the system; a game without its own follows its system's, and a system
without its own follows MENU's. A value the scope set itself is in the
**accent-ink**, as a changed button is. A opens "Rumble: This Game" (or the
system's name): the four levels, the tick on the scope's and **Default** on
what it falls back to (MENU's, or the system's for a game that has one);
choosing that one takes the scope's own level away. Left and Right step it
as in MENU. Each change reaches the paused game at once (`SETRUMBLE`) and
buzzes once at what the game will feel, its system's share included.

**What it costs.** Nothing a frame: a level is one number Diatom multiplies
by when a core changes its motor. The port is handed what the core asks and
a 0 to 1 scale beside it (`diatom_port_rumble`): the Pixel 2's force
feedback runs at the product; a motor whose strength is a voltage, as the
Brick's, takes the scale as its step.

**Kept**: `rumble` in the device's database (MENU's; no key at Full),
`rumble.<TAG>` and `rumble.<TAG>.<file>` in the library's, each gone when it
would equal what it falls back to; Rename and Delete Game move and remove a
game's with its file. Host shots: `menu-rumble`, `menu-rumble-list` (and
`-low`, `-off`: the list opened on those levels, with their notes),
`gamemenu-rumble`, `gamemenu-rumble-list`, `gamemenu-rumble-own-list`
(tools/i18n-shots.py; `--gm-rumble` stands in for the core's asking).

### 11.55 Your PICO-8

My picks in the native PICO-8 lab (2026-11-19), from a player's ask on
Discord: Lexaloffle's own PICO-8, for every cart's full compatibility and for
Splore, its online cart browser.

**Whose it is.** PICO-8 is Lexaloffle's to sell, and its license lets no one
pass it on. ZyperOS never ships it, never downloads it and keeps no copy of it:
the player brings the PICO-8 for Raspberry Pi zip they bought
(`pico-8_0.2.7_raspi.zip`). Two of its files run here, `pico8_64` (the 64-bit
ARM program) and `pico8.dat` beside it, in `Bios/PICO-8` (src/pico8.h). Its
words never call it ZyperOS's: **Your PICO-8**.

**Adding it.** ZyperOS Installer's **Extras** step, after What to do: optional,
the zip chosen or dropped on the window. **Update card** and **Erase and
install** carry it, and **Add PICO-8** (**Add PICO-8 or PortMaster** for a
device that runs ports), on What to do for a card that has started, puts the
two files onto its ZYPEROS volume, no system written, no password asked. On a card
that never started, the files ride in the image's boot partition and its first
start moves them (installer/README.md). By hand, the zip as it comes or its two
files into `Bios/PICO-8`: the launcher takes the files out of a zip at its next
start or Rescan and says so in a one-line message (11.8): "Your PICO-8 0.2.7 is
ready.", or "… is not the PICO-8 for Raspberry Pi zip." for any other zip.

**The player.** `config/systems.cfg`'s PICO-8 row lists two cores, your PICO-8
first (`run:ZyperOS/pico8/PICO-8.sh`) and fake08 after it, and its `brings`
line names the two files: the core counts as on the card only with both there.
So once they are, carts open in it, and the shelf's **Core** row offers it
beside fake08; before, the row names fake08 alone, as today. *(2026-11-19:
adding it is the choice.)* It runs as OpenBOR does, a program of its own: the
loading screen (11.11) until it draws, **MENU** ZyperOS's in-game menu over it
with a game's tabs (below; **X** Quit from any row of any tab, 11.28), its
Controls the PICO-8 shelf's buttons (below), **START** PICO-8's own pause
menu, the player's hotkeys (below), **MENU+START** held a second home even
when it hangs, the volume keys and **MENU+VOL** over it, **POWER** its end and
the power-off. No save states: PICO-8 has none, so Save, Load, Undo Load and
Resume stay fake08's. Full clocks, as every program of its own.

**MP4 over it** *(2026-11-20: MP4 keeps playing while PICO-8
runs, and MENU and SELECT open MP4, as over every other
system)*, as over a Diatom game. What plays when a cart opens
plays on: launch.sh stops MP4 for every other program of its own (a port
such as Stardew Valley needs the 1 GB) and not for this one, whose request
says so (`port_keeps_mp4`, src/portmenu.h). Both sounds go into the same
mix, the system's default being dmix, so neither keeps the other out. The
queue goes from process to process in a file (src/mp4hand.h): the launcher
writes it as it ends for PICO-8, a follower beside PICO-8 (`zyperos.elf
--mp4-follow`, started and ended by launch.sh) plays the next track as each
ends and keeps the resume row and a book's place, and the launcher after
PICO-8 takes it on, the music going on with no gap and nothing opening by
itself. **MENU, then SELECT** opens MP4 in the in-game menu as over a game:
Now Playing of what plays, or MP4's shelf with nothing playing, the whole
of MP4 there; SELECT let go or B closes it back to the menu, and Continue
gives PICO-8 its frame and its keys as before (portkeys empties what was
pressed). portkeys stops the follower while the menu is up, so the menu's
MP4 is the one that talks to the daemon then, and the follower goes on from
the queue the menu leaves. Where MP4's sound goes (a headset, a DAC) stays
where the launcher left it until the menu opens MP4.

**Quiet while MP4 plays**, as a Diatom game is (QUIET): the equalizer's
plugin, already in every port's ALSA chain, plays silence while the shared
file it reads (`/run/zyperos/eq`) says `cut`, faded in and out over 20 ms.
MP4's follower sets and clears the cut as MP4 plays, pauses or runs out,
within a tenth of a second; the in-game menu sets it as it closes when MP4
was opened there, before PICO-8 goes on, as Continue says QUIET over a
game; the launcher sets it as it hands over and clears it as it starts and
for any other program. Nothing is added to PICO-8's chain for it: rc.4 put
a softvol stage there and PICO-8 could not open its sound at its own
period, so the chain stays the one every port has. A plugin
from before (an older system image) reads no cut, and PICO-8 is heard.

**A USB-C DAC** takes your PICO-8's sound while it is in, as it takes
Diatom's and MP4's (a cable wins in every Audio Output policy): its chain
goes into the system's own `usb` PCM, its volume the "USB Playback Volume"
that portkeys writes. That PCM has a softvol stage, so launch.sh first opens
the chain as PICO-8 opens it (`zyperos.elf --alsa-try`: SDL 2's calls for
22050 Hz, 16-bit mono, 1024 frames a period) and leaves PICO-8 in the mix,
as before, when that fails, or when the system's ALSA config has no `usb`
PCM. Other ports stay in the mix: what they ask of ALSA is not known. It is
chosen as PICO-8 starts; a DAC plugged in or out while it plays is heard at
its next start. A Bluetooth headset stays MP4's: bluealsa gives a headset
to one program at a time.

**The picture** follows the shelf's **Display** row (launch.sh hands the
row's name to the script), each mode where Diatom puts a 128 x 128 picture,
so a mode means over your PICO-8 what it means over fake08 *(2026-11-20:
all of the gap map's Display rows)*: PICO-8's own `-draw_rect`
for every mode (src/p8draw.h). On the Pixel 2's 640 x 480: **Full Screen**
the whole panel, 640 x 480, its shape changed; **Original Shape** and
**Square Pixels** the full height, 480 x 480; **Sharp Pixels** and its
**Tall** 3x, 384 x 384; **Sharp Pixels, Zoomed** 5x, 640 x 640, and **Fill,
Edges Cut** the full width, 640 x 640, both cut 80 rows at the top and the
bottom; **Actual Size** 1x, 128 x 128 in the middle. Unfiltered where PICO-8's
pixels are whole ones of the panel's, filtered where they are not (Full
Screen, the full height). A shelf whose Display was never set plays your
PICO-8 at **Original Shape**, the 480 x 480 it drew before its Display modes
came, and only a pick of Full Screen stretches it *(2026-11-20: the default
must not change under a player)*; fake08 on the same shelf keeps Full Screen,
every system's default. So the default follows the core (`dmode_default`),
the shelf's row says it, and a system's row is written only for a pick: any
change of any shelf's Display wrote every system's row before, and a
"stretch" your PICO-8's row holds from then is let go of once. Zoomed and
Edges Cut start above the panel's
top, which no device has shown 0.2.7 taking: if it does not, one constant
(`NEG_OK` in PICO-8.sh, `P8_NEG_OK` beside it) draws them as Sharp Pixels and
Original Shape. On the Brick 6x is its full height (768 x 768).

**The menu over it** is the in-game menu a game has (11.28), the same
component, tabs and places *(1.1.0-rc.8, mine: PICO-8's menu had no
tabs, so it took the component every other system has)*, with only
what a stopped PICO-8 answers to; what it cannot do is not there at all,
never greyed:

| Tab | Rows |
|---|---|
| **Game** | Continue (Keep Waiting while it starts), Reset (once it has drawn, below), Quit |
| **Display** | Display, Border (where the mode leaves room), Shader, Strength (under an old screen), Screen Colors (a display with a table, 11.42), On-Screen Stats |
| **Controls** | the Controls tab, a game's (below) |

No Achievements tab: PICO-8 earns none, and no Save, Load, Undo Load, Quick
Slot, Disc, Player 2 or Cheats row. MENU, then SELECT opens MP4 from any tab
(above). Each MENU over it is a launcher of its own, so where it was left
(the tab, the row each tab was on, Applies To) goes in a file for the next
(`PORT_MENU_MEM`, src/portmenu.h), which the launcher removes as it hands a
cart over: a cart's first MENU opens on Game, on Continue, as a game's.

**Display in the game.** The Display tab's **Display** row, its value the
mode on, and **On-Screen Stats** its last row, as over a game, the
picture's other rows between them (below). PICO-8 draws its
picture where it was told as it started and cannot move it, so a mode is one
it starts again in. A opens the Display list, each mode's picture beside it
(PICO-8's own screen, cut out of the frame the menu is over, drawn in that
mode); Left and Right step nothing, as a step would start it again. A mode
other than the one on asks first, as Reset Game's hotkey asks, the cursor on
Cancel: **Start Cart Again**, "Start the cart again? PICO-8 starts again in
Actual Size. Play since the cart last saved is lost.", Cancel and **Start
Again** (11.3). Start Again
keeps the mode as the shelf's row keeps it (`display.PICO8`), and PICO-8 ends
(saving its settings) and starts again in it, behind the cart's loading
screen, MP4 playing on; Cancel, B or the mode on change nothing. The **Next
Display** hotkey over it asks the same for the next mode, with no menu
(`--display`). launch.sh does the start again (`port_quit`, src/portmenu.h).

**Hotkeys over it** *(2026-11-20: all of the gap map's hotkey
rows)* are the player's own, SELECT held and one more button as over a
Diatom game (11.61), the table in force for the cart (This Game's, PICO-8's,
Every Game's, ZyperOS's own), judged by Diatom's own chord rule
(diatom/src/chord.c) in portkeys, which reads the joypad already for MENU.
A chord never reaches the cart, as over a Diatom game *(device test, rc.5:
SELECT+A for a screenshot was A, New Game, too)*: while a hotkey has a key,
portkeys holds the joypad (EVIOCGRAB) and gives PICO-8 a pad of its own
(uinput, tools/pkvpad.h), fed every other press at once, in its order, and
SELECT alone as Diatom gives it, as it is let go or held past 400 ms. PICO-8
merges the two into its player 1 (`merge_joysticks 2`, which PICO-8.sh sets),
and the joypad is held only once PICO-8 has the pad open and nothing is down,
let go of before the menu and as portkeys ends; a crash lets go of it too,
so PICO-8 is never left with no pad. MENU+START held is portkeys's while it
holds the joypad (zyhome hears nothing then). **Screenshot** is PICO-8's own 128 x 128 picture,
as fake08's is, read out of the panel where the Display mode in force draws
it (src/p8draw.h), to `Screenshots/PICO-8/<the cart> 2026-11-20 14.05.31.png`
(`PICO-8` for Splore), and the same pop-up as over a game, "Screenshot saved"
and the folder with the shot small beside them: the launcher renders the slab
as it hands over with an empty square (`NOTICE_SLOT`), and portkeys lays the
shot in it on the cursor window. **Reset Game** asks first, as over a game
(below). **Quit** ends PICO-8 as the menu's Quit. **Next Shader** steps the
Shader row and shows it at once (PICO-8's shader library reads its file), with
"Shader / CRT" over the cart; **Next Display** asks to start again in the next
mode (above). Quick Save, Quick Load, Faster and Slower do nothing over it:
PICO-8 has no states and no speed, so their keys stay PICO-8's under SELECT.

**Reset** is a row of the Game tab over it, before Quit as in a game's, once
PICO-8 has drawn, and the Reset Game hotkey's: both ask first, over the frame,
as Reset Game's hotkey asks over a game, the cursor on Cancel: **Reset
Game**, "Reset the game? Play since the last save is lost.", Cancel and
**Reset**. Reset is
PICO-8's own CTRL-R ("Reload / Run / Restart cartridge", its manual): portkeys
keeps a keyboard of its own for the run (uinput, which plastron's kernel has
built in, as gptokeyb's keyboard is made) and presses CTRL and R on it once
PICO-8 has its display and keys back. Cancel or B goes back to the menu, or
with the hotkey to the cart.

**Its buttons** are the PICO-8 shelf's, as fake08's are (11.45): the menu
over it has a game's Controls tab, the handheld beside it: Applies To (This
Game, or every PICO-8 cart), the buttons with what each gives (O, X, the
pause menu), Reset Buttons and Hotkeys. PICO-8
reads its pad through SDL's mapping, which SDL takes as it starts, so the
table in force becomes the pad's mapping line (src/p8pad.h: O on SDL's a, X
on its b), which PICO-8.sh exports, the line that shipped when nothing is
changed. A change cannot reach a PICO-8 that is running, so the menu closing
back to the cart with new buttons (Continue, B, MENU) asks the Display row's
question, "Start the cart again? PICO-8 takes the new buttons as it starts
again. Play since the cart last saved is lost.": **Start Again** starts it
again with them, in the mode on; **Later**, where the cursor starts, keeps
them for its next start and the cart goes on; B goes back to the menu with
nothing done, and MENU closes it as Later does. *(Until 1.1.0 the left
answer was Cancel and B was it, going on without a start again: B never
takes an answer that stays, 11.3.)* A Display mode's start again takes them as it starts, and Reset, Quit
and POWER ask nothing, keeping them for the next start. *(Up to 1.1.0-rc.8
a Controls row opened the list as a page, and leaving it asked.)* A turbo
is the plain button over it, and the N64's layer is no PICO-8's.

**Auto Off** runs over it as over a game, MENU > Auto Off's time with no key
pressed, the charger holding the clock: portkeys counts it (the launcher's own
src/idle.c) and ends PICO-8 and powers off as POWER does. A game resumes
after Diatom's Auto Off; PICO-8 has no state, so play since the cart last
saved is lost, as with POWER. No other program of its own gets it: an install
or a cutscene is no player gone.

**Shader and Border** *(2026-11-20: all of the gap map's Shader
and Border rows)*. The PICO-8 shelf's own **Shader**, **Strength** and
**Border** rows (`shader.PICO8`, `shader_strength.PICO8`, `border.PICO8`, the
rows fake08 plays with) draw over your PICO-8 as over a game in Diatom, and
the menu over it has them on its Display tab, where a game's has them:
Border (where the mode leaves room) under Display, Shader, Strength (under
an old screen). These change the picture from
PICO-8's next frame after Continue, with no start again. The shaders are
fake08's on the Pixel 2: Off, Sharp-Shimmerless, CRT, CRT Curved, Scanlines
and LCD Grid, Diatom's own (diatom/port/gles_shaders.h), so a cart looks the
same on either player at the same size. Border is Off, Blur and Your Own
(`Borders/PICO-8/`, or NextUI's `Overlays/PICO8/`); PICO-8 has no handheld
to frame. **Next Shader** steps the shelf's shader live (portkeys,
`p8fx_next_shader`).

*How it is drawn* (src/p8fx.h). pico8_64 draws through the system's SDL2:
its screen as a texture, copied each frame to where its mode puts it.
PICO-8.sh loads ZyperOS's `ZyperOS/pico8/p8fx.so` before SDL (`LD_PRELOAD`),
and it takes that one copy: the Border over SDL's black, then the picture
through the shader in SDL's own GL context, with SDL's GL state put back
after. With Off, SDL still draws the picture, to the pixel as without it.
What it draws is `/tmp/zyperos-pico8fx`, which the launcher writes as it
hands over to PICO-8 and the menu writes again; the library reads it again
within a quarter of a second of a change. No change to the system image.
Wherever the library cannot draw (no file, a GPU below OpenGL ES 3, a
renderer that is not SDL's OpenGL ES one, anything it does not know), PICO-8
draws as it always did, never a black screen. PICO-8's own screenshots and
GIFs are of its 128 x 128, with no shader. `make check-p8fx` and
`check-p8fx-gl` hold it.

**Over the picture**, as over a Diatom game: the **low-battery disc**
(11.24's red disc, 34 px in from the top right, blinking at critical) at
each battery reading, and **On-Screen Stats** (11.52) while the player has it
on, the line in their corner and style: FPS the frames PICO-8 puts on the
panel, counted at each vertical blank as `px2-shot --fps` counts them, and
Speed left out, as PICO-8 says nothing of it. portkeys draws both on the
panel's cursor window with the volume bar and "Getting hot", in one frame
(tools/pkover.h), and keeps PICO-8's display borrowed while they show (only
over your PICO-8, whose script opens its display once). On the display
engine's layer (11.6) nothing is borrowed, and the line leaves FPS out for
now: that display gives a program no vertical blank to count frames at. On-Screen Stats is
turned on in the menu over it (its row: On or Off on Left and Right, A its
page, the same one as over a game) or over a Diatom game; portkeys reads it as
the menu closes.

**Its play time** is a cart's as fake08's is: the cart lands on Recents and its
Played counts the session, Splore's too (11.48, "Every game played").

**A cart's own saves** are one set for both players: fake08's `Saves/cdata`,
bound over PICO-8's `cdata` for the run. PICO-8's settings, Splore's downloads
and its favourites stay in `Saves/PICO-8`. *(Favourites stay in Splore.)*

**Splore** is the PICO-8 shelf's first entry, pinned whatever the sort, as
PortMaster's is on the Ports shelf (11.33): its own art, ZyperOS's, a lens over
a row of carts on a desk in PICO-8's colors, the band of PICO-8's color across
the top, the sun in Beard and the moon in Salt & Pepper (`res/pico8`,
`tools/genpico8-art.py`). It is never a game: not counted in the shelf's
**Games**, never a Random Game, and A says **Open**, not Play. Before your
PICO-8 is on the card it is there all the same (*my pick: the entry says how,
where a player looks*), its line **Not installed** and A **How to Add**, which
opens a page in System Update's form (11.17): heading **Your PICO-8**, "PICO-8"
where the versions go, "By Lexaloffle · not on this card" under it, three
points (what it adds, whose it is, how to add it), and **Back**. With no way
out to the internet and a radio to turn on, A asks first (11.3): **Open
Splore**, "Wi-Fi is off. Offline, Splore has only the carts it downloaded
before.", **Turn On Wi-Fi** (on, and the saved network joined, up to 15 s) or
**Open Offline**, both going on and neither marked; B leaves it.

**Splore's downloads.** PICO-8 for Raspberry Pi has no HTTP of its own: it
runs `wget` for every list and cart. The system's wget is busybox's, which has
no HTTPS, and every cart is HTTPS, so the lists came (plain HTTP) and no cart
did: "could not connect to bbs" (device test, 2026-11-19). The script puts
ZyperOS's own `wget` first on PICO-8's PATH (`ZyperOS/pico8/bin/wget`,
`sd/zyperos/PICO-8-wget.sh`), which hands Splore's calls to the launcher's curl,
the certificates checked against ZyperOS's bundle, a file there whole or not at
all. No change to the system image.

**The Brick** gets your PICO-8 with its ports (the parity plan's item 8):
until then its script is not in the Brick's payload, so the Brick's PICO-8
shelf has no Splore and plays on fake08.

Host shots: `make pico8-shots` (the shelf before and after, the Core row, the
page, and the menu's three tabs beside a game's in both themes), and
tools/i18n-shots.py's `pico8-menu-game` and `pico8-menu-reset` (the Game
tab), `pico8-menu-display`, `pico8-display-list` and `pico8-restart-<mode>`
(the Display tab's Display row, its list, the question for each mode),
`pico8-menu-shader` and `pico8-border-list` (Border, Shader and Strength,
and Border's list), `pico8-menu-colors` and `pico8-colors-page` (Screen
Colors and its page over the cart), `pico8-menu-hud`, `pico8-controls`
(the Controls tab) and `pico8-restart-buttons`. The rules: `make check-pico8`,
`check-config`, `check-controls`, `check-pico8-display`, `check-pico8-keys`,
`check-pkover`, `check-p8fx`, `check-p8fx-gl`, `check-menus`,
`check-ingame-colors`.

### 11.56 Collections
*(NextUI's top ten, and my picks in the Library lab, 2026-11-19: "Add to
Collection" on a game, a group on the home after Favorites and Recents once
there is one collection, Home Systems can hide it, and Delete Collection
asks first.)*

**On the card.** A collection is a list of games of your own, from every
system: `Collections/<name>.txt` at the card's root, one game a line, its
path from the card's root ("/Roms/SNES/Chrono Trigger (USA).sfc"), the plain
format MinUI and NextUI write. A list written by hand, or on another
handheld, shows up too: a line is read as "/Roms/...", "Roms/...", "GBA/..."
(from Roms/ itself), with a card's mount before /Roms/ or \ for /; a line
starting with # and an empty line are kept and are no game. A line is kept
as it was written: a game off the card today keeps its line, and a list is
rewritten only when ZyperOS changes it (src/collect.h). The lists are read
at each scan, so one copied onto the card shows after a rescan as a game
does. 36 collections at most, A to Z by name; 2000 lines in one.

**Add to Collection**, a row of a game's details page (X on the shelf), right
after Favorite, on every game a favorite can be: its value how many
collections the game is in ("In 2"), none when it is in none. A opens its
list under the heading Add to Collection: a row for each collection, A to
Z, the ones the game is in ticked (11.3's tick); A puts it in, heard as the
**reward**, or takes it out, heard as **back**, written through at once.
Under a rule, **New Collection** opens the keyboard (11.5) for a name, the
game its first; the cursor lands on it, ticked. The keyboard opens with
Shift on for the name's first letter, as a phone's does, and goes back to
the small letters once one is typed (a Shift chosen with X stays, as
always; 2026-11-19: a name's keyboard starts with Shift on). A name a card's file cannot
have, one too long or one another collection has (in any case) is said, and
the keyboard comes back on what was typed, as Rename's (11.41).

**Collections on the home**, a group like Favorites and Recents, after them
(first when there are neither), once a collection has a game on the
shelves: a collection whose games are all off the card is not there, as a
folder with no game is left out (11.39). A game of a system turned off the
home stays in its collections, as it stays on Favorites and Recents (11.48). Its card is a placeholder until a real design comes: a stack of
three cartridges, the top one's label lime, lifted off the stack and put
back in two poses of 400 ms each, as Favorites' heart beats
(`res/system-art/original/placeholders/collections-card.py`). Under its
name, its games, each once however many lists name it. Home Systems (11.48)
can hide it, its row there once the card has a collection; it is On as it
ships.

**Its shelf** is one folder deep. At its top, each collection is a folder
(11.39's card, in the group's lime, or Folder Color's, 3.5), its count on its
label, A to Z; under the row its name and "3 games". A opens one, on its
first game; the heading names the way down, "Collections / Couch Co-op",
and B goes back to the top, on the collection it left. In a collection its
games are of every system, each with its system under its name as on
Favorites, launched by its own system's core; the cover row, the Grid and
the List all show it (View is the shelf's, kept by its tag, COLL). X and Y
on a collection have nothing to do and play **deny**.

**Its menu** is headed by the collection's name: on the top, the one under
the cursor's; in one, its own. On the top: **Sort By**, **View**,
**Rename** and **Delete Collection**. In one: **Games** (its count),
**Random Game** (one of its games), Sort By, View, Rename, **Remove from
Collection** (the game under the cursor out of it; it stays on the card)
and Delete Collection. Sort By is the shelf's, one for every collection,
kept by its tag: **Added** (the list's order, the order its games went in;
as it ships), **Name**, **Last Played** and **System** (the home's order of
the systems, A to Z in each). Rename opens the keyboard on its name and
renames its file. Delete Collection asks first, as Delete Game does (11.31):
"Delete Couch Co-op? Its games stay on the card.", **Cancel** and Delete,
the cursor on Cancel; the list goes, never a game. After Rename, Remove and
Delete the menu closes onto the shelf as it is now: on the collection under
its new name, on the next game, or on the collection after the one that went.

**A game renamed or deleted** (11.41, 11.31) has its lines follow it in every
list: its new name in each, or its lines gone.

**What it costs.** Nothing per frame: the lists are read once a scan (a
folder read and a line each), and a collection is resolved against the
shelves already in memory when it opens. The shelf is a group's
(src/shelfbuild.c), its folders made by the code, not read from the card.

Host shots: `home-collections`, `shelf-collections`, `shelf-collection-in`,
`shelf-collection-list`, `collect-menu-top`, `collect-menu-in`,
`collect-menu-sort`, `collect-delete`, `info-collect`, `collect-page` and
`collect-page-none` (tools/i18n-shots.py), with `--info-collect`,
`--collect-page K` and `--collect-delete`.

### 11.57 The Video view
*(metior on the Discord asked for a video-centered layout. My pick in the
Library lab, 2026-11-19: the snap starts at once, and after 2 s at rest the
bottom bar goes down into a compact mode, so the whole preview shows.)*

The fourth **View** (11.39), after Covers, Grid and List, kept by the
shelf's tag as the others are (`view.<tag>` = `video`); START steps to it
from the list and on to the covers. The launcher only: nothing in a game
changes. src/videoview.h.

**The snap on the whole screen.** The focused game's video snap (11.19),
whole at its own shape, as large as the screen holds it, on **ink**: a 4:3
snap is the whole screen. It is asked for the frame the focus comes, not
after **hold-snap**: no bar, no hold, and its sound, when Video Snaps has
sound, with it (snapshelf's `at_once`). Not while a direction is held: a
scroll opens no file, and the snap is asked when the press lets go. Until
its first picture the game's card shows whole above the band, at its own
shape; then the card turns into the snap over **turn**, as on the cover
row. A game with no snap keeps its card. Over the snap the screen's
**ground** fades down from the top, 80% to none over 150 units, so the
header row (11.12) reads on any picture.

**The name's card**, at the top left (24, 96), on **surface** at 92% in a
3-unit **edge** frame, corners **radius.card**, padded 28 by 18: the shelf's
mark color as a dot 14 across, then the heading and the place in **meta**,
**text-soft** ("PlayStation · 3 / 6", the folder path in it as the heading
has it); under it the game's name in **game-title**, **text**, a favorite's
heart before it as the cover row has (11.1; 11.70, where it shows the
favorites' end); under that,
when there are any, its facts in **chrome**, **text-dim**: its own system on
a shelf of many (Favorites, Recents, Collections; on Recents with when it was
last played, 11.48), Played, achievements, apart by " · ". Facts wider than
640 put the rest after the system's on a line of their own, so the time is
read whole; a name or a line still wider than 640 slides (8 Principles).

**The band** at the foot, from y 524, on **surface** at 92% so the snap
shows through a little: the covers in a row, a step of 108 apart, the
focused one's in a box of 108 x 144 and the others' 90 x 120, each whole at
its own shape, their feet on one line at 692, the others at 80%; the
focused cover ringed as the shelf grid's is (11.47: **accent-ink**, a focus
gap of the band's ground). They glide as the cover row does, in **move**
(the same motion, games_row). Under them, every shelf's foot (11.4): B
Systems (Back in a folder), A Play, Resume, Open or Install, START Covers,
Y From the Start when there is a resume point, X Details, spread from B to
X. Left and Right step, Up and Down jump a letter, L1 and R1 a screenful,
as on the cover row.

**At rest.** After **hold-band** (2 s) with no press on a game whose snap
plays, counted from the later of the last press and the snap's start (so a
shelf come back to from a game keeps its band up as long), nothing covers
the snap, as in the Screenshots viewer (11.68): the band goes down off the
screen in **move** (out), its covers and keys fading out as it goes, the
name's card goes up off the top with it, and the ground's fade under the
header goes with them *(2026-11-22: the title goes in Video as on
Screenshots, and the bottom bar too; until then the band went down to
a strip 48 high that held the rail, and the card stayed)*. Any press brings
them back in **quick** and does what it does: Right steps on as the band
comes up.
A game with no snap never goes down; the band comes back up by itself when
the snap stops (the dark screen). The covers glide to their places drawn
frame by frame to the end, as the cover row's do, whether or not the snap
has a new picture.

**Over it.** A page or a menu over the view (X's details, MENU) holds the
snap on its picture, its daemon waiting, and brings the band up as a press
does; it plays on from there when the shelf is in front again, so the
game's card never shows through as the page comes. While the snap plays,
the screensaver's countdown does not run (11.37).

**What it costs.** The snap is MP4's daemon's, as on every view: one
decoder thread, at most 640 x 480, its frames drawn only when a newer
picture is out (snap_new_picture), so a still snap draws nothing. The band
draws nothing of its own while it waits: the shelf asks for one frame at
the end of hold-band (redraw_at), and draws while the band slides. What
the view adds is a snap asked at every stop instead of after a second's
rest; to measure on the Pixel 2 before it ships (a shelf of games with
snaps, Left held then let go, Right pressed once a second).

Host shots: `shelf-video` (no snap), `shelf-video-snap` (the test picture),
`shelf-video-half` and `shelf-video-rest` (`--band F`, the band F of the
way down), `system-menu-view-video` and `system-menu-view-video-list`
(tools/i18n-shots.py).

### 11.58 The Famicom Disk System and the Super Game Boy

*(My picks in the Display lab, 2026-11-19: the FDS fix, a pop-up for
the disk's side, and a Super Game Boy row of three: Off, Its Games, Every
Game. Every Game dropped the same day: see below.)*

**A Famicom Disk System game** (an `.fds` image on the NES shelf, FCEUmm)
needs `disksys.rom` in `Bios/`; a cartridge beside it needs nothing. The
firmware a type of file needs is a `bios` line with the types after the names
(`bios|NES|disksys.rom|fds`, config/systems.cfg), held to its size as every
firmware is (8 KB: a copy with a 16-byte header is refused, since FCEUmm
reads its first 8192 bytes as they are). Without it:

- the shelf says **Needs disksys.rom in Bios** under the name, in
  **warning**, on the line of facts (first, before Played), in Covers, Grid
  and List alike: read as the row stops, with the other facts, never in a
  frame. Only a file that is not there; a file of the wrong size is said
  when A is pressed, in full (11.3's message under the name).
- A says it again (the same words, with the deny sound) instead of starting a
  game that cannot run. The disc and ColecoVision firmware say it the same
  way now ("Needs coleco.rom in Bios").

In the game, L1 turns the disk to its next side while it is out of the drive,
and R1 puts it in or takes it out, as FCEUmm has them (11.28). Each press is
said in a pop-up (11.22's kind, at once, 1.5 s), a small line over a large
one: **Disk side** over **Disk 1 · Side B** (L1), **Disk in** or **Disk
out** over the side (R1), and **Disk side** over **Eject it first with R1**
when L1 is pressed with the disk in, which turns nothing. The words are the
core's (it says them in its own English, which Diatom reads, then sends as a
DISK line: diatom/src/fdsdisk.h); the pop-up says them in the player's
language. Nothing is done in a frame but what the core already did.

**Super Game Boy**, a row of the Game Boy's and the Game Boy Color's system
menus under Core, while mGBA runs them (Gambatte has no Super Game Boy). Its
two, kept per system (`sgb.TAG`):

- **Off**, the default: as before, the game in the shelf's colors with no
  border. Nothing is sent, so a player who never turns it on starts every
  game as before.
- **Its Games**: a game made for the Super Game Boy (its header says so)
  starts as one, in its own colors and its own border, which the game sends
  itself: no BIOS needed. Others start as with Off.
  A Game Boy Color only cartridge cannot run on one and starts as with Off.

**No Every Game** (every game in the Super Game Boy's frame), though the lab
had it: for a game made for none, the Super Game Boy's own frame and colors
come from its SNES side (the cartridge ROM on the SNES), which mGBA does not
run. `sgb_bios.bin` is the 256-byte boot ROM of its Game Boy side, the
start-up logo and the header sent to the SNES, no frame; so with or without
it mGBA would draw a plain frame in the game's lightest shade, which reads
as a fault. The Border row is the place to frame every game. It can come
back with a core that runs the SNES side.

The picture with its border is 256x224: exactly 2x on the Pixel 2's 640x480
(512x448) and 3x on the Brick's 1024x768 (768x672) at Sharp Pixels. A opens
the two as a list, as Timing's (11.3): beside it the shelf's display mode
with each choice, a Game Boy picture of our own in four greens, alone (Off)
or in a border of our own of the kind a game sends (Its Games); under it
what each does. The launcher sends `sgb=games` with RUN, and Diatom reads
the game's header and sets mGBA's model and border for that game alone
(diatom/src/sgb.h), since mGBA's own Autodetect would start a game that also
has Game Boy Color colors as a Color.

Host shots: `system-menu-sgb`, `system-menu-sgb-list-off|games`,
`shelf-fds-needs-bios` (and `-list`, `-grid`), `popup-disk_side|in|out|first`.

### 11.59 Border

*(My picks in the Display lab, 2026-11-19: the row is called Border,
its folder Borders/<System>/, NextUI's Overlays/<system>/ read too; the
handheld frames come after, the three Game Boys first.)*

**Border**, a row of a game's Display tab and of a system's menu, right under
Display, kept per system (`border.TAG`): what fills the screen around the
game where its display mode leaves room. The row shows only while the mode
does: the GKD Pixel 2's panel is 4:3, so a 4:3 game at Full Screen or at
Sharp Pixels 2x fills it, and the room is around the handhelds and a Sharp
Pixels picture smaller than the panel. In a game Diatom's own size says so;
on a system's menu the size its games last said (`display_source.TAG`), and
for a system never played the mode alone (Full Screen, Fill and Sharp
Pixels, Zoomed always cover). Not over a Super Game Boy game, whose own border fills the room
(11.58), nor a DS game's two screens. A system with a handheld frame (the
Game Boys, below) has the row in every mode, though, since its frames are
offered in every mode.

- **Off**, the default: black, as before.
- **Blur**: the game's own picture, small, blurred and darker, made again ten
  times a second as the game moves (Diatom makes a 32x24 from the frame it
  keeps anyway, cut to the screen's shape, blurred twice, its colors a little
  stronger, then 0.55 as bright, and the GPU stretches it smoothly). Only
  where the GPU draws every frame, as the device profile's `gpu_shaders` says:
  the Pixel 2, and the Brick, whose GPU path draws every frame with a Border
  around it.
- **Your Own**: the first PNG by name in `Borders/<the system's folder>/`
  on the card (`Borders/Game Boy/`), else in NextUI's `Overlays/<its tag>/`
  (`Overlays/GB/`; FC for the NES and PS for the PlayStation, as NextUI names
  them), so a NextUI card's overlays work as they are. Shown only when there
  is one. Made the screen's shape from its middle, never stretched out of its
  own shape, and drawn under the game: a transparent window where a game was
  meant to show is where the game is. ZyperOS ships none.

A opens the list: beside it the game's picture where the mode puts it, each
kind around it (the paused frame in a game; the game under the cursor's last
picture on a system's menu, or a stand-in at its system's size), and under
it what each does. Left and Right step it, and in a game it is around the
game the moment the menu closes.

**What it costs.** Drawn once: the launcher makes the picture the panel's
size and writes it as Diatom's overlay file (DTOV), and Diatom uploads it
once (`SETBORDER path=`); Blur sends `SETBORDER blur=1`. On the GPU it is one
quad where the clear was, under the game, and none while the picture covers
the panel. The Blur's new picture every sixth frame is one 32x24 upload. On
the Brick a frame with a Border around it is the GPU path's for that reason:
its CPU path would paint all three of fb0's pages again at each blur, and in
1.1.1, which did, the games with room around them ran at 40 to 54 fps of 60
with the sound broken up. Only with the GPU path off does the CPU path paint
it, into the pages when they are painted, and put it back wherever a notice,
the level bar or the low battery's dot comes down off the bars. The volume
bar, On-Screen Stats, the low battery's dot and every notice stay on top of
it.

#### The handheld frames

*(My picks in the Display lab, 2026-11-19: two frames, Handheld and
Handheld, Whole; the three Game Boys first; Handheld Color for the Game Boy
Color in its six.)*

Two more kinds in Border's list, for a system with a frame (the Game Boy,
the Game Boy Color, the Game Boy Advance): ZyperOS's own drawing of the real
handheld's face around its game, at the game's own scale.

*(1.1.0's test run, 2026-11-20: I saw no Border row and no frame. A
system starts at Full Screen, which covers the screen, and the row hid with
the mode, so on a card that never chose Sharp Pixels the frames could not be
found.)* So the frames are offered in every display mode, and choosing one
turns the system's Display to Sharp Pixels (kept, and told to a game
running before its frame), the size a frame is drawn for; its note says so
("Turns on Sharp Pixels"). At another mode a kept frame reads Off and is not
drawn, and it comes back with Sharp Pixels. Blur and Your Own still need a
mode that leaves room, where they show at all. `check-border` holds those
rules, and the shot `system-menu-border-fullscreen` (a Game Boy at Full
Screen, never played) fails if the row is gone. One game pixel is one dot of the handheld's LCD, so a millimetre of
the face is (panel pixels a game pixel) / (the LCD's dot pitch), across and
down each by its own pitch, never stretched. Nothing in them is a photo, a
logo, a maker's name or printed text: where the real face has a logo or
words, the plastic is plain.

- **Handheld**: the game at its full Sharp Pixels size, where Sharp Pixels
  puts it, the frame cut where the panel ends. **The light is drawn nearer
  the screen where the panel would cut it** *(Reported on Discord,
  2026-11-22: "the Gameboy red light awkwardly off screen"; my pick of two
  ways, 2026-11-23: the game stays in the middle, and only the light moves,
  as the bezels made for 4:3 handhelds draw it)*: a light in the lens, beside
  the screen (the Game Boy's and the Color's), whose ring and 1 mm round it
  are not on the panel moves across toward the game the least it takes for
  them to be, its ring 1 mm clear of the game too (`hf_light_dx`). The rest
  of the face stays true to scale. A Game Boy's light is 8.3 mm left of its
  screen: at 3x on the Pixel 2 a third of it showed at the edge, and at 5x
  on the Brick none; now its ring's left edge is 10 px in on the Pixel 2 and
  17 on the Brick, and a Color's the same 1 mm. Where the panel shows the
  light whole (the Smart Pro's 1280x720, Handheld, Whole) it stays where the
  face has it. The Advance's light is on the body past the lens's right end,
  off the panel whole, and is not moved: the face there is body, not lens.
- **Handheld, Whole**: the game smaller by whole steps until the whole lens
  and 1.5 mm of body round it are on the panel, the lens in the middle: 2x
  on the Pixel 2, 3x on the Brick (one step smaller, 4x, still cuts a Game
  Boy's lens there). Never under 2x, so the Advance on the Pixel 2, whose
  full size is 2x, has Handheld only.
- **Handheld Color**, a row under Border while it is a frame of a handheld
  that came in more than one color (`border_color.TAG`): the Game Boy
  Color's Yellow, Red, Purple, Green, Teal and Clear Purple. Its list
  pictures each in the Whole frame, where the body shows.

The game's window is the frame's: Diatom puts the game where the frame has
it (`SETBORDER path= rect=WxH+X+Y`), so Whole's smaller game sits in its
lens. Drawn once, as Your Own is, at the panel's size: 640x480 and
1024x768. Every straight edge is on whole pixels (each edge's millimetre
place rounded once, so two parts that share an edge share it in pixels and
a line is one crisp pixel row); only a corner's or an arc's curve is
smoothed, by how much of each pixel it covers (`src/handframe.c`). The
colors are the plastic's own and do not follow the theme; Screen Colors at
Standard leaves them as drawn.

**Where each number comes from** (`src/handframe_models.c`, the face in
millimetres from the LCD's active area's top left). Published sizes are
used as published; the rest is measured from straight-on pictures, viewed in
a browser and scaled by a published size, nothing saved:

| | Published | Measured |
|---|---|---|
| Game Boy | body 90 x 148 mm ([Nintendo Japan](https://www.nintendo.co.jp/n02/dmg/hardware/gbtaihi/index.html), [Nintendo UK](https://www.nintendo.com/en-gb/Game-Boy/Game-Boy-627031.html)); LCD 47 x 43 mm, 160 x 144 (Nintendo UK's technical data; the 1989 manual) | from [DMG-01.jpg](https://commons.wikimedia.org/wiki/File:DMG-01.jpg), a flatbed scan, at 148 mm tall, about ±0.5 mm: the window 47.6 x 43.8; the lens 75.0 x 57.2 (a seller lists 75 x 57), its corners 2.55, 2.3, 11.5 (bottom right) and 2.6; the two lines 0.47 mm each, 1.5 mm apart; the light 2.26 across at 8.3 left of the active area and 14.7 down; the groove across the top 12.3 and 10.9 above it |
| Game Boy Color | body 78 x 133.5 mm (Nintendo Japan's spec table; Nintendo UK says 75 x 133); screen 44 x 40 mm with its black mask (Nintendo UK) | from [Game Boy Color (green).png](https://commons.wikimedia.org/wiki/File:Game_Boy_Color_(green).png), a flatbed scan, at 133.5 mm tall, about ±0.5 mm: the dots 42.4 x 39.1 (RetroRGB measured 43 x 39) with 1.0 mm of mask; the lens 67.6 x 61.5 at its middle, top corners 2.2, its bottom an arc 1.34 mm below its ends with a 4 mm fillet each side; the light 1.3 across at 9.1 left of the dots and 12.2 down |
| Game Boy Advance | body 144.5 x 82 mm, LCD 61.2 x 40.8 mm, 240 x 160 ([Nintendo Japan](https://www.nintendo.co.jp/n08/hardware/spec/index.html)) | from Nintendo Japan's [front drawing](https://www.nintendo.co.jp/n08/hardware/gba/zu.gif) and [Game Boy Advance front.jpg](https://commons.wikimedia.org/wiki/File:Game_Boy_Advance_front.jpg) corrected for its perspective on the LCD's published size, about ±1.5 mm (the photo's heights carry the LCD's depth under the lens, so its widths are used and the drawing's heights): the lens 75.2 wide, 6.4 over the dots and 13.6 under them at its middle, its top and bottom gently arched (1.5 and 2.0 mm), corners 3.7 at the top and 8 at the bottom; the light 2 across, 76.5 right of the dots' left edge and 2.5 over their top |

Colors are sampled from the same pictures and from Nintendo's own
(nintendo.co.jp's [Color](https://www.nintendo.co.jp/n02/dmg/hardware/color/index.html)
and Advance pages), Yellow from
[Game-Boy-Color-Yellow.jpg](https://commons.wikimedia.org/wiki/File:Game-Boy-Color-Yellow.jpg),
Clear Purple from
[Game-Boy-Color-Purple.jpg](https://commons.wikimedia.org/wiki/File:Game-Boy-Color-Purple.jpg),
none under a grey card, so near and not exact. **Red** (Berry) is not
measured: no straight-on picture was found, and its color is Nintendo's name
only. The check sheet (`python3 tools/handframe-sheet.py OUT`) draws every
frame at both sizes under its model's outlines, one pixel wide, so an edge
off its line shows; `check-handframe` holds the placements, the pixel edges,
the arc and the parts.

Host shots: `system-menu-border`, `system-menu-border-list-off|blur|handheld|whole|own`,
`gamemenu-border`, `gamemenu-border-list-off|blur|handheld|whole|own`,
`system-menu-border-gbc|gba`, `system-menu-border-gbc|gba-list-handheld|whole`,
`gamemenu-border-gbc|gba-list-handheld|whole`, `system-menu-border-color`,
`system-menu-border-color-list-yellow|red|purple|green|teal|clear-purple`,
`gamemenu-border-color-list`, and at Full Screen `system-menu-border-fullscreen`
(and `-list`, `-chosen`: Right on it, Handheld and Sharp Pixels), `gamemenu-border-fullscreen-list`.

### 11.60 Equalizer
*(Asked for on the Discord after 1.0.6: more bass, and a system-wide
equalizer. My picks in the Sound lab, 2026-11-19: one preset for the speaker
and one for headphones, presets and five bands of your own, everything that
makes sound, each step heard while it is made.)*

**Where it is.** **MENU > Sound > Equalizer**, under Audio Channels, and the
same row in **MP4's MENU**, over Lock Screen, on every kind it shows. Its
value is the preset of the output in use; Left and Right step the presets
round (heard on the press, as Audio Channels); A opens the page. Off on a
new card, and Off is no filter at all.

**The page.** Its first row is the output the sound goes to now, **Speaker**
or **Headphones** (on the jack, a USB-C adapter or a Bluetooth headset),
and that output's preset: **Off**, **Bass**, **Voice**, **Treble** or
**Custom**. Each output keeps its own, so Bass on headphones does not make
the small speaker strain, and the page follows a cable plugged in while it
is open. A opens the presets as a list with a picture (11.3): the preset's
five gains joined by a line in the **accent** over the 0 dB line, on the
small screen's **ink**, and a note: "No filter at all.", "More low notes.
The small speaker cannot play them all.", "Words and singing come
forward.", "More of the high notes.", "Your own five bands." The preset
under the cursor is **heard** at once; B puts back what was set. Under it,
the five bands, **120 Hz**, **250 Hz**, **1 kHz**, **4 kHz** and **7 kHz**,
each a scale from -6 to +6 dB (11.3's row with a scale, kind
`DS_SCALE_GAIN`: a grey, darker to lighter, since no color is the sound's),
stopping at its ends. A step on a preset's band makes the curve Custom's,
with the step; choosing a preset leaves Custom's own bands as they were.
What plays goes on behind the panel: MP4's Now Playing from its menu, the
menu music from MENU. Six rows fill the panel, so the page has no strip of
its own under them (the lab's strip, with its bars, waits for the 32-band
meter the Player Looks bring).

**The curves** (the lab's, made plain to hear on 2026-11-24): Bass +6, +3,
0, 0, 0; Voice -2, 0, +3, +3, 0; Treble 0, 0, 0, +3, +6.

**Heard live.** A step reaches MP4 at once (`EQ bands= live=`), and while
the page is open MP4 keeps only about 60 ms of sound queued, where it keeps
200 ms otherwise, so each step is heard in under a tenth of a second; no
game runs while the page is up, so nothing starves. Every gain moves to its
new value over 20 ms, its filter worked out again each millisecond, so a
step is a turn, never a click. Nothing restarts.

**What it shapes.** Everything that makes sound, by the output its own sound
goes to: MP4, the menu music, games (Diatom, `SETEQ`, before each RUN and
on a change, as the channels) and ports (below). Interface sounds are not
shaped.

**How.** Five filters of ZyperOS's own (`src/eqdsp.h`, header-only C, the
same file in MP4, the menu music, Diatom's copy and the ports' plugin):
RBJ's cookbook biquads, a low shelf at 120 Hz, peaks at 250 Hz, 1 kHz and 4
kHz (Q 1.1) and a high shelf at 7 kHz (from 60 Hz and 12 kHz on 2026-11-24:
what a small speaker can play), in direct form I, whose
coefficients can move under a playing signal. *(This document's call: the
plan named FFmpeg's `equalizer` filters in MP4's graph. One filter for
every place the sound plays sounds the same everywhere, moves each gain
sample by sample where a graph takes a command only between its frames of
about 21 ms, and turns on from Off without rebuilding a graph.)* A boost
can take a loud song over full scale: past 90% of it the samples bend
smoothly toward full scale (a soft knee) rather than being cut flat, and
only while a band is boosted. The level is not pulled down for a boost, so
Bass is more bass, not less of the rest.

**What it costs.** Off and flat: nothing, the samples untouched (checked:
`check-eqdsp`'s flat_touches_nothing). On: five filters on 48 kHz stereo,
0.53 ms for a second of sound on the computer that builds it (0.053% of
one core, `check-eqdsp`); on the Pixel 2's Cortex-A35 an estimate of about
0.3% of one core, 0.05 ms in a game's 16.7 ms frame, on the thread that
hands the game's sound out (after the resampler, at the device's rate).
The device's own number, a CPU-heavy game and a port with it On and Off,
is measured on the test card before it ships.

**Ports.** No sound server runs: every program, ports included, opens
ALSA's `default`. While the bands are not flat and the image has ZyperOS's
plugin (plastron's `zyperos-eq`, `/usr/lib/ladspa/zyperos_eq.so`),
launch.sh starts a port with an ALSA config of its own
(`sd/zyperos/eq-port.sh`): `default` is plug, then alsa-lib's ladspa PCM
running the plugin, then plug into `EQ_SLAVE`, the dmix every program mixes
into (`mixed` on the Pixel 2, the same `ipc_key`), so the port still plays
over MP4 and under the volume bar. The first plug makes whatever the program
asks the mix's 48 kHz stereo, so the plugin always runs at the mix's rate:
left to the program's rate, the chain refused your PICO-8's 22050 Hz at its
hardware parameters, and PICO-8 had no sound on 1.1.0-rc.5
(`tools/eqchain-check.sh`, in check-eqplugin on Linux). alsa-lib reads the files in
`ALSA_CONFIG_PATH` first and runs the hooks after, and `alsa.conf`'s own
hook (0) loads `/etc/asound.conf`, whose `pcm.!default` would replace the
port's: the image check found the port playing straight into the mix. So
the file added to the port's `ALSA_CONFIG_PATH` only adds hook 1, which
loads the port's PCMs after `/etc/asound.conf` (`errors false`: a file that
cannot be read leaves the port on the system's default). Flat, or no plugin, and the port starts with
none of it, as before. The launcher is not running during a port, so the
plugin reads the bands from `/run/zyperos/eq` at the start of every period
(a mapped file, no system call), which the port's in-game menu can change;
a cable plugged in during a port reaches its bands at the port's next start.
A port that opens the hardware itself (`hw:0`) keeps its own sound. The
Brick runs no ports yet; its device.sh names no `EQ_SLAVE`.
*Measured:* the plugin through the Pixel 2's own alsa-lib (its SDK's
sysroot, tools/eqplugin-alsa.sh, with a system default that goes to the mix
as `/etc/asound.conf`'s does): a 1 kHz tone flat at 0.000 dB, through Voice
at +3.162 dB (with the PCMs added straight to the path instead, 0.000 dB:
the system's default won); a port started by the Pixel 2 image's own
run_port, in its root file system, the same; on the computer that builds it, 0.84 ms for a second of
48 kHz stereo in the dmix's 512-frame periods (`check-eqplugin`). It runs in
the port's own sound thread, not its drawing.

**Kept** in the device's database: `eq.speaker` and `eq.phones`, the
preset's word (no key at Off), and `eq.speaker.bands`, `eq.phones.bands`,
Custom's five bands (no key when flat). Host shots: `menu-eq`, `eq-page`,
`eq-page-custom`, `eq-presets` (and `eq-presets-off`, `-voice`, `-treble`,
`-custom`: the cursor on each), `eq-page-phones` (`--eq-phones` stands in
for a cable), `mp4-menu-eq` (tools/i18n-shots.py).

### 11.61 Hotkeys

The hotkeys a player sets *(2026-11-18: my review of the Controls ideas:
a way to change ZyperOS's hotkeys; and NextUI's top ten, "a user can
set a hotkey that takes a screenshot", "same as #1" for the next shader and
display, reset and quit. Picked in the Controls lab, 2026-11-19)*. The rules
are pure (src/hotkeys.c, what is kept src/hkstore.c, `make check-hotkeys`);
Diatom's chord.h judges them, its keys from RUN `hotkeys=` and SETHOTKEYS.

**Every hotkey is SELECT held and one more button** *(my pick: MENU is never
a holder, so MENU stays one press that opens the menu, everywhere)*: A, B,
X, Y, L1, R1, L2, R2 or START, never the d-pad (the game's, and the stick's
SELECT rule) nor MENU. SELECT alone stays the game's, by chord.h's rule as
before. An action has one chord and a chord does one action.

| Action | From the start | What it does |
|---|---|---|
| Quick Save, Quick Load | SELECT+R1, SELECT+L1 | the quick slot, as they always did |
| Faster, Slower | SELECT+R2, SELECT+L2 | the speed's steps: 1x, 1.5x, 2x, 3x, Max |
| Fast Forward | None | one press from 1x to its speed, one from any fast step back to 1x (below) |
| Next Shader, Next Display | None | the system's next shader or display mode, kept as the menu's rows keep them; a pop-up names it ("Shader / CRT Curved") |
| Reset Game | None | asks first (below) |
| Quit | None | leaves at once, as MENU then X; the resume point is kept |
| Microphone | SELECT+Y | held, not pressed: a DS game hears a blow into its microphone while the keys are held, silence after (below) |

A player who sets none sends what was always sent: RUN carries `hotkeys=`
only when the hotkeys in force differ from ZyperOS's own. Home (MENU+START
held a second) and POWER are no hotkeys and never change.

**Fast Forward and Max** *(2026-11-23, both asked for on the Discord: a
toggle "like RetroArch does it by default", for Pokemon fast in battles and
at 1x between them; and a speed past 3x, as a Game Boy Pokemon game ran faster
under RetroArch on an RK3326)*. **Max** is a fifth step past 3x: no step to
hold to, so a turn runs frames until the next would not fit its two
refreshes, the panel still drawn 30 times a second, and the loop never
sleeps; as fast as the handheld can run the game (12.6x for the stub's 1 ms
frames), with 32x as a turn's ceiling that no handheld game comes near.
Muted, as every fast step is. SELECT+R2 reaches it after 3x, SELECT+L2 steps
back to 3x, and the pop-up says **Max**; On-Screen Stats' Speed says what
it reached. **Fast Forward** is one press each way: from 1x to **Fast
Forward Speed**, from any fast step, one SELECT+R2 reached too, to 1x; the
same Speed pop-up says each. Its speed is the row under it in the list,
round on Left and Right, **1.5x, 2x, 3x, Max**, 2x from the start *(my pick:
a fixed speed is the same every press and every game, where "the last one
used" would change with each SELECT+R2 and start over with every game, as
the speed does; 2x is the middle step)*, kept with the keys in each scope
(`ffspeed:max`) and sent as RUN and SETHOTKEYS `ffspeed=`. Nothing else
changes with the speed: achievements count every frame at any speed
(softcore only), there is no rewind, MP4 over a game plays on in its own
player, and a core that asks (GET_FASTFORWARDING) is told it is fast.

**Microphone** *(1.1.2: a DS game that asks the player to blow or shout,
Nintendogs or Phantom Hourglass's candles, could not be finished on a
handheld with no microphone; asked for as a hotkey)*. The one hotkey that
is held: from its chord until its key is let go, SELECT let go first or
not, the DS game hears a blow, and silence again from the frame it is let
go. The blow is white noise at 80% of full scale, the fake microphone
DSperate's own frontend gives a device with none: loud for a game that
checks the level, never the same twice for one that checks that the sound
moves. It reaches the game the way a real microphone would: DSperate's
libretro wrapper takes samples through libretro's microphone
(RETRO_ENVIRONMENT_GET_MICROPHONE_INTERFACE), opened the first time the
game reads its own, and Diatom answers with this one (diatom/src/mic.h).
**SELECT+Y from the start** *(no other hotkey and no MENU chord has Y from
the start, and every handheld has a Y)*, last in the list. SELECT+Y is a
hotkey only while a game listens: in every other system's games, and in a
DS game until it first reads its microphone, it is the game's as it always
was, and a player who never presses it plays as before; while it is let go
the game reads the same silence as with no microphone at all, and no frame
costs more. A player's table from before that gave Y to another action
keeps it there, and the Microphone is None for that player until set. Its
footer says "Held: a DS game hears a blow.", and of the read-only pages
(All Controls) a DS game's Hotkeys page lists it, no other system's.

**A quick press counts in a slow game** *(the 1.1.0-rc.8 device test,
2026-11-20: an 80 ms MENU in a Saturn game at 10 fps never opened the menu)*.
Diatom reads the pad once a frame, and a press that goes down and up between
two reads is still one press of MENU, of a hotkey's button under a held
SELECT, of the stick's Stick On/Off button and of a DS game's L2 and R2, as
the volume keys' presses always were: Diatom holds it for the frame of the
read and lets it go at the next, so the menu opens one frame after the tap.
The game's own buttons stay as the core reads them, SELECT alone too
(`diatom_port_input_pressed`, `chord_view`, `make check-menu-tap`).

**The list** is **MENU > System > Hotkeys** (Every Game's, over the shelf)
and a game's **Controls tab > Hotkeys** (over the paused game), in the widest
panel (menu_most_w): a row an action, its keys at its right drawn as this
handheld's glyphs (11.9, `MENU_KEYS_MARK` as a value), "+" between them, or
**None**; a key that differs from what the scope falls back to in the
**accent-ink**. Then **Home** with MENU+START's glyphs (a handheld with that
chord: the Pixel 2, the Brick, the R36S, the Smart Pro), a quiet row the cursor passes, its glyphs
faded to half as its words are dimmed; then **Reset Hotkeys**, live when the
scope shown has keys of its own, which asks first, as Reset Buttons does.
**What the row under the cursor is goes under the list**, never between
the rows *(the Pixel 2 test of 1.1.1-test.2, 2026-11-26: notes
between the rows were bad UX)*: a footer, a rule and one line in **menu**
**text-dim**, pinned under the rows as an option list's note is
(`pin_foot`), says it for the row the cursor is on, or nothing where the row
says it itself *(the test of 1.1.1-test.3: "Home Screen is fixed" showed on
every row; Home is a quiet row the cursor never lands on, so its line went)*.
On the game's hotkeys "In a game, with SELECT held.", on the Microphone
"Held: a DS game hears a blow."; on MENU's chords
(below) "On every screen, in a game too."; on Hold to Unlock "How long to
hold SELECT+START."; on Applies To, Reset Hotkeys and All Controls nothing.
It follows the cursor in the frame it lands (`menu_style.at`), and is
always one line, an empty one too, so the panel holds still. In
a game **Applies To** comes first, round on Left and Right: **This Game** (as
the Controls tab opens), the system by its home label, or **Every Game**, its
value in the accent-ink where that scope has keys of its own; and last **All
Controls**, the read-only pages of 11.28 that the Hotkeys row opened before
the list. A change there reaches the paused game at once (SETHOTKEYS).

**Scope and storage** are the buttons' (11.45): `hotkeys` for Every Game,
`hotkeys.<TAG>` for a system, `hotkeys.<TAG>.<file>` for This Game, the
whole table copied at its first change; a game plays with its own, else its
system's, else Every Game's, else ZyperOS's own. Stored as `1;` and the
actions that differ from ZyperOS's own (`shot:y,save:none`); no key equals
what its scope falls back to. Rename and Delete Game take a game's key with
them.

**The capture screen** (A on an action's row), in the widest panel: the
action's name as heading, then where the keys go, "Waiting for the keys",
and under the rule "Hold SELECT, then press a button." and "B with nothing
held goes back.". Every button is read as a key until SELECT is let go, A
and B too: SELECT down lights its glyph at 112 (the tutorial's pressed look),
a button with it lights beside it with "+", and the second line says "Let go
to keep them.". The glyphs are whole however long the handheld has been on:
the shoulders' words are Regular at 112, and with the button faces' table at
8 a session filled it with SemiBold sizes and L1 to R2 drew as empty rings
(the Pixel 2 test of 1.1.1-test.2); the table is 32 now and never stands in
nothing (`check-capture-glyphs`). SELECT let go alone waits again; MENU, or B with nothing
held, leaves with no change. The keys stay as they were caught while the
screen leaves: the panel's copy draws its header again as it goes, and a
MENU chord's glyph turned into SELECT's there (the test of 1.1.1-test.3). **A clash says so, and offers a swap**: the
keys are another action's, so a question with two answers (11.3),
**Swap Hotkeys**, asks "Give SELECT+R2 to Quick Save? Faster has it now and
moves to None." (or to the keys the row had), Cancel and **Swap**, the
cursor on Cancel, so no hotkey
is lost by accident (2026-11-19: a hotkey already taken is said in a
message; it read "SELECT+R2 is Faster now", which did not
say it was taken). There is no Both: a chord does one
action.

**Reset Game asks first** *(my pick: a reset loses play, so one press is not
enough)*. The chord pauses the game as MENU does (Diatom's PAUSED
`for=reset`), and over the paused frame a question with two answers (11.3),
**Reset Game**, asks "Reset the game? Play since the last save is lost.",
Cancel and **Reset**, the cursor on Cancel. Reset resets and the game goes on; Cancel or B
goes back to it where it was. **Quit** pauses the same way (`for=quit`) and
stops the game as the menu's Quit does.

**Over your PICO-8** the same hotkeys, judged in portkeys by the same chord
rule (11.55): Reset Game (asked first), Quit, Next Shader and Next Display,
the first four, Fast Forward and the Microphone doing nothing, as PICO-8 has
no states, no speed and no microphone (their keys are the cart's under
SELECT). The Screenshot is MENU's chord (below), as everywhere.

**MENU's chords over a port** *(2026-11-28: one Screenshot that works
anywhere)*. Over every port portkeys judges MENU's two chords as the
launcher and Diatom do, by the same table of the handheld's codes
(src/device/<id>_input.h, tools/pkkeys.c): the button pressed while MENU is
held is the chord, and MENU then opens nothing as it is let go; MENU alone
still opens the in-game menu on its release. The keys and Hold to Unlock are
the launcher's (`menukeys` in its database). **The screenshot**: over your
PICO-8 its own 128 x 128 picture as before, over any other port the whole
frame on the panel, turned back to landscape, to `Screenshots/<System>/<the
game> <time>.png` (the launcher hands the folder over to every port), with
the shutter, the buzz and the pop-up with the shot in it. On the Brick, the
Brick Pro and the Smart Pro the frame is the page of fb0 its pan shows, as
the in-game menu keeps it, read and nothing written: the port's own frame,
landscape before the Smart Pro's kernel turns it. **The lock** is
the launcher's own, as on every screen and in a game *(on my R36S,
2026-12-03: it behaves like the other locks, the screen dark and the
pop-up for holding START+SELECT; until then portkeys
held the keys and a pop-up over the running port, the screen lit)*: the
program stops where it is as for the in-game menu, its sound with it, and
portkeys starts the launcher for the lock alone (`--port-menu TAG GAME
--lock`). The panel and how to open it as it locks, for **hold-lock-lit**,
and again at each press, the screen dark between, the volume keys through,
POWER blocked, and SELECT and START held for Hold to Unlock with the pill
filling (11.6; 11.61's one lock, the same code), over the frame the program
stopped on, blurred as every still under the lock is (11.61): under
**scrim.game**, the corner's clock and marks over it, as the
in-game menu over it has it (`paused_backdrop`) and as the lock over a game
has it (below), not on the theme's ground *(2026-12-04, my R36S on
1.1.1-rc.10: over a port and over PICO-8 the lock was a blank page, where
the in-game menu over them shows the game)*.
portkeys keeps that frame as it stops the program, for the lock as for the
menu (`PORT_MENU_STILL`), so nothing more is spent while it plays and the
launcher reads it once as the lock opens; with none kept (a frame not in
plain 32-bit rows), the ground. Then the program goes on where it
was, nothing pressed for the lock reaching it. Over a program still
starting too, over its loading screen as the menu is. Auto Off while it
is locked (MENU > Auto Off's time; while it
plays only your PICO-8 has it) and the battery run flat end the program and turn
the handheld off as POWER over its menu does: a locked handheld left alone
is nobody playing. The backlight is the launcher's, each handheld's own, so
every handheld with portkeys has it as soon as its in-game menu over a port
works. A port sees the chord's button itself (portkeys holds no pad over it,
but over your PICO-8, whose pad it gives).

**The screenshot** is the game's own frame at its own size, as a save's
picture is, not the screen with its shader and border: Diatom keeps that
frame already (a GPU core's read back once, between frames, as a pause's
preview is), copies it and writes the PNG on a thread of its own, so no
frame waits on the card or the encoding; a press while one is being written
is dropped. A DS game's is the two screens as laid out. The launcher says
where (RUN `shots=`, with every game, so a key set in the game works at
once); Diatom adds the time. **The pop-up** *(my pick: the picture, small)*
carries the shot itself beside "Screenshot saved", the folder under it,
kept in its shape at the two lines' height (`NOTICE_PICTURE`), for
**hold-short**, as every pop-up over a game. The shots are on the home's
Screenshots group (11.68), the first one making it as the game ends.

**A shot is felt and heard** *(2026-11-20, on the PICO-8 hotkeys test: a
screenshot makes a camera sound and a buzz)*, everywhere the
hotkey works, in a Diatom game and over your PICO-8, as the frame is taken
and never after the file: the writing waits for neither, and neither waits
for it. A press that takes no shot (one while the last is being written, or
with no folder) is neither felt nor heard.

- **The buzz**: one short pulse of the motor, 40 ms, off on the first frame
  after, the boost's buzz (11.6), never felt as a rumble. At the Rumble level
  (11.54): Off none, Low 35%, Medium 65%, Full all of it; in a game the
  level the game's own rumble runs at, its system's share in it (Diatom's
  `diatom_levels_buzz`); over your PICO-8 MENU's (portkeys's `buzz`). Only on
  a handheld with a motor ZyperOS runs: the Pixel 2 and the Brick.
- **The shutter**: the **shutter** sound (9), at its own level, under the
  volume and the mute switch as every sound is; none under UI Sounds Off. In
  a game with a Bluetooth headset as its output none: the headset is the
  game's there, and no UI sound is heard on it over a game (9);
  your PICO-8 never plays on one, so over it the shutter is heard where
  PICO-8 is. Both follow Audio Channels as every UI sound does. It is a
  player of its own on the mix the game plays into (the system's `default`, a
  dmix on both handhelds, or the DAC's `usb`), beside the game: the game's
  sound is never cut, paused, ducked or mixed into, and the volume boost and
  the Equalizer, which are the game's, do not shape it. It is not in the
  picture: the shot is the game's own frame. In a game Diatom says HOTKEY
  key=shot as it takes the frame and the launcher plays it; over your PICO-8
  portkeys plays it itself, on a thread of its own, the launcher being gone
  (tools/pkshutter.h). `check-shotfeel` holds both.

**One Screenshot** *(2026-11-28: the Hotkeys page showed two
Screenshot rows, one in a game and one on every screen; now one
Screenshot hotkey works anywhere)*. The Screenshot is MENU's
chord alone (below, MENU+L1 from the start): on every screen of the
launcher, and in a game, where Diatom takes the game's own frame
(`Screenshots/<System>/<Game> 2026-11-18 21.40.05.png`). It is one row of
MENU > System > Hotkeys, under the rule with Lock Screen; a game's Hotkeys
list has no Screenshot of its own. Kept from before, once (`mk_merge_shot`,
the device database's `menukeys.shot_merged`): a MENU chord the player set
stays; else Every Game's Screenshot of before, SELECT and a key, becomes
MENU and that key where MENU can take it (not START, which is Home with it,
nor the lock's key); with both set and different the every-screen one stays,
and the log says what was done. A Screenshot a system or a game kept of its
own is passed over as its table is read.

**MENU and a button, on every screen** *(2026-11-22: a screenshot
on every screen with MENU+L1 and a lock with MENU+L2, both in the
tutorial)*. On every screen, MENU
held and L1 pressed saves the screen; MENU held and L2 pressed locks the
handheld (src/menukeys.h). MENU opens on its release on both handhelds, as
the Pixel 2's FUNCTION always has (it is the brightness chord's too) and as
MENU does in a game, so a button pressed under it is MENU's chord and MENU
then opens nothing; only the two chords' buttons are taken, every other
press under MENU goes through as it did. Never START (MENU+START held is
Home), SELECT, the d-pad or a volume key. START under MENU goes through too,
but it ends MENU's hold as Home's chord: MENU then opens nothing, let go
early or not (11.6, MENU+START held). *(2026-11-27, moroboshi69 on
1.1.1-rc.1: on the Brick MENU+L1 took a screenshot in a game but not on the
home or its menus. The Brick's MENU went straight down as it was pressed,
past the chord's rule, and opened its menu at once; it goes through the rule
now, as on the Pixel 2, and the Smart Pro's MENU, the brightness chord's
too, takes MENU+L1 and MENU+L2 the same way.)*

**In a game too** *(the Pixel 2 test of 1.1.1-test.3: Screenshot
and Lock Screen worked everywhere but in a game)*. MENU is Diatom's there,
and opens the in-game menu as it is let go, so the rule is the same: RUN
says MENU's two chords with every game (`menukeys=shot:l1,lock:l2`, the
keys in force), and Diatom judges them at the core's polls beside SELECT's
(diatom/src/chord.h, `mchord`). The chord's button is never the game's,
from its press until it is let go, and MENU then opens nothing; every other
button under MENU is the game's, as it was (in a DS game MENU+L1 was the
DS's L and is the screenshot now). MENU+L1 is a game's screenshot, the
game's own frame with the shutter, the buzz and the notice, as SELECT's
Screenshot hotkey takes it (below); it needs no SELECT hotkey set. MENU+L2
pauses the game as MENU does (`PAUSED for=lock`) and the launcher locks the
handheld over it, as on any screen, then the game goes on where it was.
The lock is over the paused frame, the preview Diatom writes before PAUSED
as for its menu, blurred as every still under the lock is (below): under
**scrim.game**, the corner's clock and marks over
it, as the in-game menu has it (`paused_backdrop`), the panel over that
and the screen dark between, not on the theme's ground *(2026-12-04, my
R36S on 1.1.1-rc.10: the lock over a game, a port and PICO-8 was to show
the game behind it, as the in-game menu does)*. Diatom writes that preview
at every pause already, so nothing more is spent while the game plays; the
launcher reads it once as the lock opens, and hands the same frame back as
the game goes on. With no preview, the ground.
Auto Off while it is locked stops the game as POWER over its menu does. A
Diatom or a launcher from before sends or reads none of it, and MENU's
buttons stay the game's. Over your PICO-8 and the ports nothing changes
yet: their keys are portkeys'.

- **The screenshot** is the frame as it was drawn, before the volume bar
  over it, 1024 x 768 (the Smart Pro's 1368 x 768), read back as it is
  presented and written off the frame's thread to `Screenshots/ZyperOS/ZyperOS 2026-11-22 10.04.31.png`,
  named as the hotkey names a game's. Over MP4's video the picture is in
  it where the panel shows it, the controls over it as on the panel: where
  the device puts the picture under the frame only at the panel (the Pixel
  2, the R36S, the Smart Pro), the shot puts the two together for that one
  frame, and a frame with no shot asked costs nothing more *(2026-12-05:
  1.1.1-rc.11 saved MP4's player blank)*. The shutter as it is taken, then a
  game's notice over the screen at the foot: the picture small, "Screenshot
  saved", "Screenshots/ZyperOS", for 1.5 s. On the home's Screenshots
  group (11.68) as a game's: by its time, the newest first, named ZyperOS
  ("ZyperOS · today 10:04" under it), the group's own lime its color, A
  opening it whole, X deleting it; the group is read again on the shelf's
  next pass after it is written *(2026-11-23: in the home's
  Screenshots group too, as game screenshots are)*.
- **The lock** is one for the whole system (`lock_run` in
  src/menukeys_screen.c): MENU+L2 on every screen, MP4's own keys (11.14),
  over a game and over a program of its own (above); and, while music
  plays, a click of POWER on every screen, over a game and over your PICO-8
  (11.47). The same
  panel, the same keys and the same light everywhere, MP4's rules
  (src/mp4lock.h): the screen dark, every button blocked but the volume keys
  (and POWER while music plays, its hold turning the handheld off, 11.14), a
  press showing the panel and how to open it for **hold-lock-lit**, SELECT
  and START held to unlock with the settings pill filling at the top (11.6's
  Hold to Unlock; the panel's own bar until 2026-12-12). Only what is under the panel changes, picked
  as it locks:
  - **Live**, where the screen goes on drawing itself: on any MP4 screen
    with something playing or paused, Now Playing or the video, drawn as it
    moves under the menu's scrim, whichever key locked it. Over a video
    playing the screen stays lit, the panel over it only as it locks and
    while the pair is held.
  - **The screen as it was, blurred**, everywhere else: on a screen of the
    launcher's, the next frame it presents, read back as the screenshot
    reads it (`plat_grab_next`, on every handheld alike), so the lock comes
    as soon as that frame is out; over a game or a program of its own, the
    frame it stopped on. Blurred once, as it locks, as the port's loading
    backdrop blurs its cover (`back_read`: a 16-unit grid, src/blur.c's
    three box passes, the texture's linear filtering), under the menu's
    scrim, or under **scrim.game** with the corner's clock and marks over a
    game's frame.
  - **The theme's ground** only with no picture to show: a game with no
    preview, a program with no frame kept.
  Auto Off while it is locked turns the handheld off (over MP4's picture by
  MP4's rule, over a game or a program by stopping it first), and so does
  POWER held while music plays, the same way. *(2026-12-05,
  1.1.1-rc.11: MENU+L2 in MP4 locked over a blank page while the video went
  on, not MP4's own lock, and on the home over the theme's plain color. One
  lock code for the whole OS: the picture under it, live, where the screen
  can draw it, else the screen as it was, blurred.)*
- **MENU > System > Hotkeys** ends with them, under a rule, first **MENU
  Button** (below), the footer saying
  "On every screen, in a game too." while the cursor is on the chords: Screenshot
  and Lock Screen with their chords (A captures: MENU held, then a button,
  MENU let go keeps it; a button the other has asks the swap question), and
  **Hold to Unlock**, 0.5, 1, 2, 3 or 5 s ("0,5 s" where the language writes
  a decimal comma; 2 s, MP4's hold-unlock, until changed), for this lock and
  MP4's, its footer "How long to hold SELECT+START.". A game's Controls tab
  does not show them. *(The test of 1.1.1-test.3: a 0.5 s choice added.)*
- **The tutorial**'s MENU lesson says the screenshot as its note, "MENU+L1
  takes a screenshot.", with the keys as Hotkeys has them, and the lock is
  the lesson after Leave a Game, Lock the Screen (11.10), then Unlock the
  Screen. While the tutorial runs the lock's chord is its own and locks a
  stand-in on the stage, never the handheld. Settings lights MENU alone: with the
  shoulders lit too it turned to show them and MENU's dots went out of
  sight; the lock's lesson faces front, MENU a tab and L2 standing up.

**MENU Button** *(2026-12-10: the R36H is the R36S's board in a case with
no key on FN's pin, so it never reached MENU; my pick: a row on every
handheld, the choices each one has: "have it for all systems, but for those
that don't have a stick, show the MENU and hold SELECT options". The hold
builds on a contributor's change for the R36H, #689)*. Which button opens
MENU, the first row under MENU's rule, round on Left and Right (A too), its
value that button drawn as its glyph (its own key's for its own), or
**Hold SELECT** in words, in the
**accent-ink** where it is not the handheld's first; its footer "Opens MENU
everywhere. Games never see it." (src/menubutton.h, `make check-menubutton`).

- **The choices**, from the profile, never a list of handhelds: the
  handheld's own key (MENU, FN) where it prints one; **R3** and **L3** where
  it prints that stick; **Hold SELECT** always. The first is its own key,
  else R3, and is kept as no setting at all (`menubutton` in the device's
  database, the choice's word otherwise). The Pixel 2, the Brick and the
  Smart Pro show MENU and Hold SELECT; the R36S FN, R3, L3 and Hold SELECT;
  a handheld with no MENU key and two sticks, R3 (first), L3 and Hold SELECT.
- **The handheld's own key stays MENU** whatever the choice: it has no other
  use, and no choice leaves a player with no MENU.
- **R3 or L3** is MENU's alone, on every screen, in a game and over a
  program: MENU held while it is, its press as it is let go, MENU's chords
  under it (R3+L1 the screenshot, R3+L2 the lock, R3+VOL the backlight where
  that is MENU's, R3+START held Home). A game never sees it: Diatom turns it
  into MENU before the core reads the pad (RUN `menu=r3`), so a PlayStation
  game loses R3 and Gearcoleco its keypad's 8, which Button remapping can
  give another button. A program sees it, as it sees MENU's chords'
  buttons: portkeys holds no pad (above), and opens the in-game menu as it
  is let go.
- **Hold SELECT**: SELECT alone held a second is MENU, held from then, its
  chords MENU's, and opens MENU as it is let go unless one of them took it;
  a SELECT let go sooner is SELECT's press, given as it is let go, on the
  launcher's screens and in a game alike. While it is held alone the
  settings pill fills over the second with MENU's key on its left, full
  once it is MENU, its check and the motor's tap as it is, gone at once
  when SELECT is let go early or a chord takes it (11.6, SELECT held as MENU) *(2026-12-12: holding SELECT gave no sign
  until it was let go)*. A button pressed under SELECT
  first makes it SELECT's chord and no MENU: the hotkeys (SELECT+R1 saves)
  and Hold to Unlock (SELECT and START together) work as ever, and SELECT
  held a second, then START held, is Home. A game button already held as
  SELECT comes makes SELECT the game's at once (the soft reset), the d-pad
  aside, which a hand holds to play. The capture screen of the hotkeys reads
  SELECT as their holder, however long.
- **MENU is drawn as the handheld's own key** wherever the launcher names
  MENU, as that key opens it whatever the choice; on a handheld with none,
  as the MENU Button: hints, the tutorial's lessons and its drawing (the key
  lit), the chords' rows ("R3+L1"), the words ("Press R3 for settings",
  "Hold SELECT for settings, anywhere."). The row's value is always the
  button chosen.
- The launcher, Diatom (RUN `menu=`), portkeys (the same setting) and Home
  (tools/zyhome.c, from a word the launcher leaves beside its socket) judge
  it by one rule and one hold; the first three draw its pill (11.6), Home
  none.

Host shots: `hotkeys-menu-keys`, `hotkeys-menu-capture`,
`hotkeys-menu-capture-keys`, `menu-locked` (`--menu-lock K`, the unlock's
pill over it), `menu-locked-press` (`--menu-lock 0`) and
`menu-shot-notice`; `make check-menukeys` presses them in desk mode (the
pills read from desk's `state`, `osd`: kind and level), and
`make check-lockground` looks at what is under the lock on the home, on Now
Playing and over a video.

### 11.62 Two cores on a shelf: Gambatte
*(DoctorIssa on the Discord asked for Gambatte. mGBA
stays the default.)*

A system's menu has **Core** where its shelf lists more than one core in
config/systems.cfg, the first its default: the Game Boy's and the Game Boy
Color's, **mgba** or **gambatte** (1.0.7), beside the Nintendo 64's and the
Dreamcast's. Two choices, so Left, Right or A turns it over; kept by the
shelf's tag (`core.<TAG>`), and the next game started runs on it. Timing,
Display, Shader and the buttons stay the system's, whatever the core.

- **A resume point is one core's own.** A game left on the other core
  starts fresh, and says so, as the N64's do (src/corestate.h: the state's
  header names the core that wrote it, "mGBA" or "Gambatte"). Save slots of
  the other core stay on the card.
- **The battery save is one file**, `<rom>.srm`, for both. Gambatte keeps a
  cartridge's clock apart (MBC3: Pokémon Gold, Silver and Crystal), and
  Diatom keeps it as RetroArch does, `<rom>.rtc` beside the save, read at
  the start and written on every way out (diatom/src/save.c), for every
  core that keeps one apart (Snes9x's S-RTC too). mGBA keeps its clock in
  the save itself, so after a change of core a clock may need setting again.
- **A game's details say the core** while its shelf has two: a **Core** fact
  after Genre, in the facts' quiet style, so a person asking for help can
  say which one ran.
- **The same look.** Gambatte's defaults are mGBA's on the Game Boy shelf
  (src/coreopts.c): the first Game Boy's green ("Internal", GB - DMG) where
  the core's own default is no color, and the shelf's hardware a Game Boy.

Gambatte is libretro/gambatte-libretro at 77f2567 with its network Game
Link and mk/patches/gambatte-link.patch (the Link Cable's, 11.72), built in
the small cores' image (mk/build-small-cores.sh, Debian bullseye's GCC 10, checked for
undefined symbols and pinned by sha256), the same binary for both handhelds.
No machine has to remember to build it: tools/release.sh, tools/px2-payload.sh
and plastron's card builds run `mk/build-small-cores.sh --missing` first,
which builds a small core systems.cfg names and the vendor folder lacks and
only looks when none is missing; mk/payload.sh, which refuses a card without
it, names that command.

The SNES shelf has two cores the same way (my call, after 1.1.1-rc.8):
**snes9x2010**, the default it always was, or **snes9x**, libretro's
current Snes9x (libretro/snes9x at 204ea1c, Snes9x 1.63), built in the same
image by the same script, not patched. A resume point is one core's own
here too: the header says "Snes9x 2010" or "Snes9x" (src/corestate.c). The
current Snes9x has no frameskip option of its own, so fast forward draws
every frame it runs on it (src/coreopts.c).

The Game Boy Advance shelf has two cores the same way (my call, after
1.1.1): **mgba**, the default it always was, or **gpsp**, libretro's gpSP
(libretro/gpsp at 5819380, the commit ROCKNIX and Batocera pin), for its
ARMv8 dynarec: a game too slow on mGBA on a weaker handheld, or a player's
choice. Built in the same image by the same script, not patched, with
platform=arm64 as Batocera builds it for aarch64: its plain unix build has
the dynarec on x86 alone. mk/gpsp-check.sh, run on every build, holds the
core to it (the JIT cache mapped and holding code), and to its name, its
memory map, its save RAM and its states. The rest as the Game Boys':

- **A resume point is one core's own:** "mGBA" or "gpSP" (src/corestate.c).
- **The battery save is one file**, `<rom>.srm`. gpSP writes its whole save
  memory, 128 KB, mGBA the save's own size, and the layouts are the same
  (SRAM and flash byte for byte, EEPROM in 8-byte blocks); Diatom loads the
  part that fits (diatom/src/save.c).
- **The same clock:** gpSP's cartridge clock is the time of day, as mGBA's
  is, where its own default counts emulated frames (src/coreopts.c), and its
  fast forward skips drawing as mGBA's does.
- **The BIOS:** gpSP reads Bios/gba_bios.bin when it is there and has an
  open one of its own when not, and boots the game, not the BIOS's intro.
- **The buttons:** X and Y are ZyperOS's turbo on both; L2 and R2 are mGBA's
  own Turbo L and R, and nothing on gpSP, and the Controls tab says the
  running core's (src/controls.c).
- **Achievements:** RetroAchievements lists gpSP as unusable for them, and
  its memory map leaves out the cartridge's save RAM, so the guide says to
  play on mGBA for them.

### 11.63 Zipped games
*(NextUI's top ten.)*

A cartridge's game in a zip, one game a zip as No-Intro sets come: Diatom
unpacks the zip's largest entry, the game, whatever else is beside it (a
readme). It reads an entry that is stored, Deflate, or LZMA (method 14,
7-Zip's option, through liblzma, which the system has for the CHD reader).
The largest entry is the game whatever its method, so a zip whose game is
compressed another way (bzip2, 12, or Zstandard, 93, whose libraries the
system has not) is refused, never its readme handed to the core in its
place; and the launcher says so before it starts anything, as a one-line
message under the game's name (11.8): "This zip uses a compression ZyperOS
can't read. Zip the game again with Deflate, the usual method."
(`gamefile_zip_method`, from the zip's central directory alone, nothing
unpacked). Not on a shelf whose core reads its zips itself (the arcades',
which list 7z, and MAME's). RetroAchievements' hash takes the same entry
(src/rahash.c), so a game unpacked is the game hashed.

`.7z` stays on the shelves whose cores read it themselves (Arcade, Neo Geo,
NAOMI, Atomiswave). A cartridge system's `.7z` would need a 7z reader in
Diatom and in the launcher's hash, and is not done.

### 11.64 Player Looks

**Player Look**, in MP4's MENU on the music shelf (and on All when the card
has songs) under Shuffle All, is how Now Playing shows a song
(src/mp4look.h, src/nowplaying_looks.c). **Cover**, the cover large as it
always was, is the default; **Cassette**, **Vinyl**, **Classic** and
**Spectrum** beside it. A opens the list, its picture the look under the
cursor playing (src/ds/preview.h's column): Now Playing drawn whole at the
screen's size into a texture, halved, then drawn into the box - the song
that plays, or with none the shelf's album's first song in show, its clock
running and its bars moving. Left and Right step it round. Kept as
`mp4.look`. A book and a video keep their own Now Playing.

- **The frame** every look shares: the top bar; the song's time, the bar
  from margin to margin with the time played and the time left under its
  two ends in **meta** **text-soft** (tabular) and the word for a pause
  between them; the keys at the foot. Laid out from the foot up
  (src/ds/flex.h): the keys' rows, their box rounded up to the grid, a
  section, the times, a related step, the bar, a section; the look has the
  rest, from a section under the header. Six of the eight languages put
  the keys on two rows, and their looks are 48 shorter: nothing meets.
- **Cassette**: a C-cassette at its real proportions, 100.4 x 63.8 mm,
  that fills the screen (my pick in the Tape Styles lab, 2026-11-23): from a
  related step under the header to the keys' box, **look-tape-h** high
  at most, 960 x 608 under one row of keys and 864 x 544 over two, every
  edge on the 16-unit grid, in the canvas's middle (a wide canvas has ground
  either side). No bars and no bar of the song's time: the reels are the
  motion and the time is on the label. Its parts are a drawing in
  millimetres (src/cassette.h). **The label**: a small cover first at the
  song's row (the cover MP4 has decoded for Cover), the side's letter in an
  ink box, the song, its place in the album and the play mode's mark at the
  right; under the window the artist and the album between the time played
  and the time left (tabular, **meta**), the pause's word where the time
  left was, in the style's mark. The song and the line under the window are
  handwritten (Caveat SemiBold, 1.3 times **title** and **meta** so their
  small letters meet Lexend's) and slide when long, as every name does;
  nothing is cut. The tape's number is the album's length, the shortest of
  46, 60 and 90 minutes that holds it (120 past 90; the daemon sums the
  tracks' lengths, LENGTH), printed where the style prints it. The side is
  the album's: its first half A, the rest B, as an album went onto a tape.
- **Tape Style**, in MP4's MENU under Player Look, live while the look is
  Cassette, seven styles in pixel art: **Pinstripe** (black, cream, red
  stripes), the first and the default (a card that still says the smooth
  `smoke` there was gets it too), **Cover Band** (a band in the cover's
  main color, its number in white or the ink as the color is dark or
  light), **Ferric** (cream, a sage
  line, a brown band), **Metal** (black, a black label printed in gold),
  **Clear** (see-through, the reels whole, the label a card along the top
  with an outline cell and its shadow, its foot at the hubs' tops), **Red**
  (red, three black stripes) and **Worn** (a ruled card played for years:
  yellowed edges in a dither, faded ink, a coffee ring, a peeled corner,
  cells gone, scuffs, scratches and dust, at Medium, seeded by the album's
  name so an album keeps its wear). A tape keeps its own colors, as a cover
  does. A opens the list, its picture the tape in that style playing; Left
  and Right step it; Up and Down on Now Playing step it too, its name in a
  pill at the top for **hold-short**, in over **quick**, out over
  **fade-out**. Kept as `mp4.tape`. A and a track change play the tape's
  click (tape-key, tape-wind) with the voice's sound; no hiss.
- **The pixel art** (src/pixtape.h), drawn by code as the home's
  placeholders are: one dark outline cell round each part, a light row
  along the top and left edges and a dark one along the bottom and right,
  flat tones, an ordered dither where a smooth drawing has a gradient. A
  cell is 8 units, whole pixels on the Pixel 2 (5) and the Brick (8); 16 on
  the Smart Pro (15), whose 8 would be 7.5. The still parts are two
  textures a cell a texel, the back and the front, made again when the
  style, the grid or the album changes; what turns is sprite sheets made
  once, a pack for every half cell of radius and a hub for every 7.5
  degrees (48 frames, each cell the part most of its 4 x 4 samples fall
  in). Each frame shows the sprite nearest the model's radius and angle and
  copies six textures with nearest sampling: nothing is drawn on the CPU
  in a frame and nothing is sent to the GPU.
- **The reels' motion**: playing, both turn counterclockwise at the tape's
  4.76 cm a second over their pack's radius, so the near-empty one turns
  fast, up over **spin-up** and down over **spin-down**; the left pack
  empties into the right as the song plays. A new song rewinds the tape to
  the start over **rewind** (on **turn**) and a seek winds to its place on
  follow (tau **wind**): then the reels turn for the wind alone, as a
  deck's motor does, so a rewind turns both back (clockwise) the whole way,
  the right pack unwinding into the left, though the next song already
  plays; after it the playing turn comes back over **spin-up**.
- **Vinyl**: a 12-inch record, 302 mm across, on its platter
  (**look-record**, the theme's **raised** in its **edge**), pressed in
  the cover's main color darkened to a fifth of its lightness and its
  saturation held to 55%, so its grooves read (my pick; the accent's for
  an album with no cover), the cover itself its label. Its face is a
  drawing in millimetres (src/vinyl.h): the lead-in, the grooves from 146
  to 60 mm out, satin with a fine ring every 5 units (under 4%, so it never
  moires at 0.625), the album's songs shared evenly over them with a gap
  of smooth dark vinyl between each two, the lead-out, the label 100 mm
  across with its edge's shadow, the spindle's steel. The light on it, a
  bow tie of two opposite wedges brightest four fifths out, stays where it
  is while the record turns under it. The tonearm has a Technics'
  geometry, its pivot 215 mm from the spindle up and right at 40 degrees
  and its needle 230 mm from the pivot, so the needle goes from four
  o'clock at the edge to five near the label; on its base, its
  counterweight behind the pivot. The names beside it: where in the queue
  and the mode's mark, the song in **title**, the artist in **menu**
  **text-soft**, from a section past the arm's base on the grid; 15 bars at
  the column's foot.
- **The record's motion**: it turns clockwise at 33 1/3 a minute, 200
  degrees a second, up over **spin-up** and down over **spin-down** as the
  cassette's reels do; the label turns with it (the cover drawn as a disc
  of 96 triangles whose picture turns, so it is round with no mask), the
  grooves and the light do not need to. The needle is on the song's place:
  the song's own ring, moving in as it plays (about 15 units a song on an
  album of eight, 9 pixels on the Pixel 2), gliding to a new song's ring or
  a seek's place on follow (tau **arm-glide**). The platter, the face, the
  light, the arm and its base are drawn once into textures; a frame copies
  them and turns the arm on its pivot.
- **Classic**: the clock's panel (**look-classic-w** wide, a panel's slab
  with its lift) - the play state's mark in **accent-ink** and its word
  (Playing, Paused, Stopped) in **meta** **text-dim**, where in the queue
  and the mode's mark at its right, the time played in **clock** (tabular;
  a time past an hour too wide for the panel comes down to **title**), and
  18 bars in the room under it - and under the panel the song in **title**
  and its artist in **meta** **text-soft**, sliding when long. On the right
  the album's tracks in a panel of their own, **look-list-row** rows: the
  number tabular in **text-dim**, the name fitted in **text-soft**, and the
  song's row in the **accent** fill with **on-accent** words, kept in view
  and as near the middle as the album allows. The word for a pause is the
  panel's, so the times under the bar say none.
- **Spectrum**: 32 bars, one a band, across the screen with their
  reflection under them (22% at their feet, fading to nothing over three
  tenths of their height), under the cover (**look-cover**, in the light a
  cover in MP4 gets) and beside it where in the queue and the mode's mark,
  the song in **title** and the artist in **menu** **text-soft**. 32 bars on
  the grid are 760 wide; the column is the grid step nearest the middle,
  128 to 888.
- **The bars**: **look-bar-w** wide and **look-bar-gap** apart, in
  **accent-ink**, round at the top (**radius-bar**) and flat on their
  feet; over each a cap, a **text-dim** pill **look-cap** high and
  **look-cap** over the bar. A bar rises at once and falls on **follow**
  (tau **bar-fall**); its cap holds where the bar reached for
  **peak-hold**, then drops with gravity, from the top to the floor in
  667 ms. Paused, the bars fall to rest and the caps lie in a row on the
  floor. Every edge is on the grid, whole pixels on the Pixel 2 (a bar 10
  of them, 5 between); a bar's top and a cap move smoothly between them.
- **The sound** is the daemon's (src/mp4d/bands.h): what is heard, not
  what the decoder has reached - the frames written, less the 200 ms still
  queued, plus what played since - a 1024-point FFT under a Hann window
  (at 512 the nine bands under 200 Hz shared two bins), 32 bands spaced
  evenly in pitch from 50 Hz to 12 kHz, each its loudest bin in dB from
  -64 to -16, tilted 2 dB an octave about 1 kHz; the scale set on five
  songs, from a quiet live recording to a loud electronic master
  (tools/bands-check.c --song). 30 times a second, and only while bars are
  drawn: every frame of bars keeps the daemon measuring for 300 ms more
  (`mp4c_bands_keep`, BANDS on the socket), so behind a menu, under the
  lock, paused and still, or on Cover it is not measuring. 5 to 34 us a
  window on an M3 Max (check-bands); the Pixel 2's is measured on the
  device.
- **Power**: a look draws every frame while music plays, paced by the
  panel (ui_frame_rest); paused, once its bars are down, it draws as Cover
  does, on a change and once a second. Under the lock nothing moves: the
  bars are at rest from its first frame.
- *(My picks in the Tape Styles labs, 2026-11-23: the tape fills the
  screen; the styles in pixel art at 8-unit cells and 7.5-degree hubs; the style in a row and on Up and
  Down; a small cover on the label; Worn its own style at Medium; the time
  on the label; the song and the line under it handwritten; a click, no
  hiss. Clear's label a card, not a strip on the glass. After the Pixel 2,
  2026-11-26: Smoke, the smooth one, gone; Pinstripe the default.)*
- *(My picks in the Sound lab, 2026-11-19: the looks ship beside Cover,
  which stays the default; a clear smoke-grey shell for the cassette (gone
  for the Tape Styles); each
  album's record pressed in its cover's main color, darkened; bars
  with caps - a bar rising at once and falling on follow, its cap holding
  400 ms and then dropping with gravity.)*

### 11.65 Core Settings
The in-game menu's Game-tab **Core Settings** row opens one page while a
game is running: every option that core offers (mapper, palette, sound
cart, …), or only the keys listed for it in `config/coreopts-show.cfg`
when that file names some. There is no shelf row: without a running core
there is nothing to ask.

**Where the list comes from.** Diatom's `OPTIONS` lines fill it live over
the paused game. With none, the page says **No options.** Values the
player picks are kept as `coreopt.<TAG>.<key>` in the library, sent to the
resident with `SETOPT`, and dropped again when they match the value the game
gets with no row: ZyperOS's default for that tag and option where it gives
one (the device's, else every device's, `src/coreopts.c`), else the core's
own; so a later device default can still apply. A pick that is the core's
default but not ZyperOS's is kept: mGBA's **Grayscale** on the Game Boy
shelf, whose ZyperOS default is DMG Green. *(1.1.1: the page dropped it, as
it did Autodetect and Gambatte's disabled and Auto, and ZyperOS's default
came back at the next start; check-coreopts.)*

**The page.** Heading **Core Settings**, one option a row (its description
at the left, the current value at the right). Left and Right step the value;
A opens the list when there are more than two, as every option row does
(11.3). B closes. X is Quit, as from any row of the in-game menu the page
opened from (11.28's **X is Quit**): the page closes and the game ends as
Quit ends it. *(1.1.1-rc.7, a tester on the Brick: X inside Core Settings
did nothing.)* Each option's allowed values live as one heap string
(`codef.blob`), not a fixed `vals[64][128]` table, so opening the page no
longer stacks nearly a megabyte. Host shots: `--coreopts-page ROW`
(tools/i18n-shots.py: `coreopts-page`, `coreopts-page-empty`).

**The core's words for its values** *(1.1.1, for issue #507, LeroyGreen:
"Is there currently a way in ZyperOS to change from MVS to AES mode?")*.
A value shows as the label the core gives it, and the list shows the
labels too; what is kept and sent is still the value. Diatom's `OPTION`
line carries them as `labels=`, last on the line, pipe-joined in the
values' order, and only when some value has a label that is not itself;
a value with none, or with one too long to keep, shows as itself.

**A long list comes whole.** A line is at most 1022 characters, and a list
longer than that carries on: the `OPTION` line says `more=N` and N lines
`OPTMORE key=<key> values=… labels=…` follow it at once, each with whole
values and their own labels. The page waits for the last option's too. A
value is never cut: one Diatom could not take back in `SETOPT` (128 bytes
or more, or with a pipe in it) is not offered at all. *(1.1.1: the values
stopped at 512 bytes, so Gambatte's Internal Palette ended in "Sp" and
picking it was `ERROR code=bad_option`; its TWB64 packs, 100 values each,
ended a third of the way through. `make -C diatom check-options`,
check-coreopts-page.)*
Without them FBNeo's **Neo-Geo mode** read `DIPSWITCH`, `MVS_EUR` and
`AES_JAP`; with them it reads **Use bios set in BIOS dipswitch**, **MVS
Europe/Asia (English)**, **MVS USA (English - Censored)**, **MVS Japan
(Japanese)**, **AES Europe/Asia (English)**, **AES Japan (Japanese)** and
**UNIBIOS**. The words are the core's, in English: ZyperOS has no
translation of every core's options, and a word of its own for one core
would leave the rest as they are. An arrow in them (mGBA's **GBC Gray
←B**) is drawn as a shape, as section 4 says.

FBNeo (v1.0.0.03 da14132, `src/burner/libretro/retro_common.cpp`) offers
`fbneo-neogeo-mode` only for a Neo Geo cartridge set whose BIOS dipswitch
defaults to the first BIOS; a set that wants a BIOS of its own does not
get the option. The mode takes effect when the game starts again (Reset,
or the next start): FBNeo reads it at a reset. A mode whose BIOS file is
not in `neogeo.zip` (AES Europe/Asia's `neo-epo.bin`, AES Japan's
`neo-po.bin`, UNIBIOS's `uni-bios_*.rom`) plays on BIOS 0, MVS Asia/Europe
ver. 6, and only the log says so ("No bios found for requested mode").

### 11.66 Cheats
*(Asked for on the Discord after 1.0.6, and NextUI's top ten's second: "ok".
The design and its mocks liked on 2026-11-18; my picks in the Library lab,
2026-11-19: cheats from libretro's list, achievements pause, a file of my
own in the game's own list. In 1.1.0.)* The files and the list are
src/cheats.h's (`make check-cheats`), the page and the questions
src/cheats_screen.c's, the cheats' download the Downloads page's (11.53);
Diatom's side is its cheats.h (`make -C diatom check-cheats`).

**Where they are.** `Cheats/` at the card's top, a folder a system named as
its Roms folder: `Cheats/SNES/<game>.cht` is the player's own file, named
as the game without its extension (as a save is, so Rename and Delete Game
can carry it). NextUI's names count too (the file with its extension, and
the tag's folder, `Cheats/SFC/`), so a card moves over as it is. libretro's
files, as the Downloads page fetches them from libretro's cheat list
(libretro-database, CC BY-SA 4.0: ZyperOS ships none of it), go in
`Cheats/<System>/.libretro/<game>/`, a file each as in libretro's zip; an
empty `.none` there says libretro has none for the game. RetroArch's format,
old and new: a cheat RetroArch pokes into memory itself every frame
(handler 1) has no code for a core and is left out.

**In the game, the Game tab's Cheats row**, right over Achievements, for
every game Diatom runs: "2 On", or None. A opens the list over the paused
game, headed "Cheats · 2 On": the player's files first (one group, whatever
their names), then libretro's, each file under a seam named for its code type, the part of its
name after the game's ("GameShark"), or libretro. A, Left or Right turns a
cheat over at once; its On is in **accent-ink**. Turn All Off is the last
row. Under them, pinned: **Y Search** (the keyboard; the list shows what
matches, its heading the word in quotes) and **X On First** (the ones that
are on move to the top; again for In Order). B goes back.

**A game with none** says why, where the list would be: "libretro has no
cheats for this game." when the Downloads page looked, or "No cheats on the
card for this game. Downloads in MENU gets them from libretro." when it has
not; under a rule, how a file goes on by hand, with the folder and the name
it needs.

**Achievements stop while a cheat is on** *(my pick: pause)*. From the first
cheat on in a game until the game starts again with every cheat off: Diatom
evaluates nothing (CHEEVOS says `paused=cheats`), the Achievements row says
**Paused** and the Achievements tab says why in a sentence. Turning them all
off again does not bring them back: what a cheat changed in the game's
memory stays. While signed in, for a game with achievements, the list's top
line says "Achievements wait while a cheat is on.", and **the first cheat
asks first**, once a game: **Turn On Cheat**, "Turn on a cheat? Achievements
stop for this game until it starts again with every cheat off.", Cancel and
**Turn On**, the cursor on Cancel (11.3).

**The start.** A game starts with what was on when it was last left: the
pop-up "Cheats" / "2 cheats on" over its first frames, for **hold-short**, so
nobody plays an evening with a cheat they forgot. A game that stopped by
itself with cheats on (EXIT `reason=crash`) asks at its next start (11.3),
**Start Game**: "This game stopped last time with cheats on. Start it without
them?",
**Without Cheats** (the cursor's) and **With Cheats**; without, the game
starts with none and they stay set for later. B leaves it unstarted.

**On the shelf** *(the Library lab's start demo, my pick)*: a game with
cheats on says so in the line under its name, after its play time and
achievements: "2 cheats on", and "2 cheats on · the last session ended in a
crash" while the crash question waits. On the covers, the grid and the Video
view it is one part of the line, which takes the low slot when it is long,
as every long line does; in the List view, whose panel is narrow, the crash
is a line of its own, "Crashed last time". Read with the shelf's other facts
once the cursor rests: one database read, and the game's .cht files only for
a game that has some on.

**What it costs.** Nothing a frame. The launcher hands Diatom the codes that
are on, a file of one a line (RUN `cheats=`, and `SETCHEATS path=` at each
switch); Diatom hands them to the core as RetroArch does, a reset and then
each code, once the game is loaded, at each switch, and again after a reset
and each state load. A core that holds the last game's codes is reset
before the next game; one that never had any is never touched, so a game
without cheats runs as it did before cheats existed. Whether a core takes a
code is the core's: a cheat it cannot use does nothing.

**Kept** in the library's database: `cheats.<TAG>.<file>`, the ids of the
ones that are on (a hash of the file's name, the description and the code,
so an update that changes a code turns that cheat off and leaves the rest),
gone when none is on; `cheats-asked.<TAG>.<file>` once the first cheat has
asked; `cheats-crash.<TAG>.<file>` while the crash question waits. Nothing is
written into a .cht file. **Rename and Delete Game carry them**: the keys,
and in `Cheats/<console>/` the player's file by the game's name and by its
file's (NextUI's) and libretro's folder for it (11.31, 11.41). A file named
by a stem another game of the shelf has (a .cue beside a .chd) stays for
that game, and a rename takes a copy. Host shots: `cheats-row`, `cheats-page`,
`cheats-page-end`, `cheats-ask`, `cheats-note`, `cheats-note-end`, `cheats-on-first`,
`cheats-search`, `cheats-search-none`, `cheats-achtab`,
`cheats-none-libretro`, `cheats-not-checked`, `cheats-crash`,
`cheats-shelf`, `cheats-shelf-crashed`, `cheats-shelf-list` and
`popup-cheats` (tools/i18n-shots.py; `--cheats` and `--cheats-page` stand in
for a running game).

### 11.67 MP4's shelf in Covers, Grid and List, START, and back after a power-off

**View**, in MP4's MENU under Sort By on every kind, is how MP4's shelf
shows its albums, as a system's View row (11.39, 11.47): **Covers**, the
default, **Grid** or **List**. No **Video** (11.57): it plays a game's
video snap on the whole screen, and an album has none.

**One shelf, the games shelf's.** MP4's shelf draws with a games shelf's own
three Views - the cover row (src/games.c), the grid (src/gamegrid.c) and the
list (src/gamelist.c), with their focus, Highlight, motion, band and no-art
cards - and gives them an album's facts (src/shelf_draw.c's
draw_album_views): it is a shelf of covers and names, as a games shelf is,
and only what is said of each differs. *(Mine, 2026-11-19, on seeing MP4's
first Grid and List beside its own covers: the systems' view components,
more polished, used again in MP4.)* Before,
its covers were a shelf of their own, square cards turning in a coverflow
with the album's title in the header. Kept as `view.MP4`, the key every shelf's
View is kept under by its tag. Right and Left step it; A steps it on, as a
system's View row does.

**START** on MP4's shelf steps it on, Covers to Grid to List and round, as
it steps any shelf's View; on a song's Now Playing it steps the **Player
Look** round (11.64), kept at once, as MENU's row does. A book and a video
have no look (their Now Playing shows the chapters, or the picture), so
START there plays **deny**; the tracks list has one view, and START does
nothing there. Both as START is let go, and only when SELECT never joined
it: SELECT + START is MP4's lock (11.14) in either order, and a START
pressed a moment before SELECT locks without turning anything first
(src/mp4lock.h's mp4chord; check-mp4lock, and check-mp4views on the real
launcher).

- **The heading** is **MP4 / Music**, the kind Show shows, as a games shelf
  names the folder it is in (MP4 alone when the card has one kind); the
  focused album's fact is its artist (an author, a series), where a
  Favorites game's system is - a finished book says **Finished** there,
  and a book or a folder of videos with nothing above it says nothing
  rather than its name again; **A Open** (**A Play** on a film). On All
  each album carries its kind's art badge (11.1) in every View.
- **The cover row** is the games shelf's (Games' **Cover row**): an
  album's square cover sits in the 384 x 328 box as a square box does.
- **No-art cards** are a game's card (src/cardart.h), square: the ground in
  MP4's color, MP4's art faint in its corner, the name in its one treatment
  (an album order carrying its system's tag, src/ui.c's game_art_card).
- **The grid** is the games shelf's (11.47), with square cells: MP4 draws
  every cover square (cover_shape), so the shape is not measured from the
  art; four across, two rows, a no-art album's name set at the cell's size
  on its card's ground as a game's is.
- **The list** is the games shelf's (11.39): a row an album, its kind's
  badge in the mark's place on All (the letter's card otherwise), the cover
  in the media's box with the artist over its foot.
- **The foot**: **B Back**, and **START Grid** under the covers, **START
  List** under the grid, **START Covers** under the list. No X or Y there,
  and no play time, achievements, resume or heart among the facts: those
  are a game's.
- **Moving** is the games shelf's in each View (shelf_move,
  src/shelf_keys.c), so MP4's shelf moves exactly as a games shelf does:
  the d-pad turned with the list, the grid's four directions its own. On
  opening, on the album that plays, every View is there at once. It is
  drawn as the main loop draws a shelf (draw_shelf_live), so the cover
  row's no-art sweep plays on it too.
- Now Playing's key line is full (A, B, X, Y, L1/R1, the seek), so START
  is not named there; MENU's row is. MENU > Controls' shelf page already
  names START (**Home Screen or View**), and MP4's page keeps the six rows
  it holds without scrolling.
- *(Mine, 2026-11-19, from my device test run: more view modes on MP4's
  main page, changed with START as on the launcher, and START to change the
  player's look too.)*

**Back after a power-off.** If the handheld goes off while MP4 plays - the
battery empty, POWER held down, a power cut, or the launcher's own
power-off - the next start opens MP4 by itself on Now Playing, paused at
the same second (src/mp4resume.h): the same song in the same queue, the
same book at its place and speed, the same video with its picture at that
second. A to carry on. Something paused when the power went is not
resumed: it was not heard.

- **Kept** in one row of the handheld's database, `mp4.resume`, beside a
  book's and a video's places: playing or paused, the queue (an album's,
  a book's or a series' files, or Shuffle All's), the second, the file by
  its path on the card, so a file added later moves nothing.
- **Written** as a book's place is, by the same calls (book_keep): when a
  queue starts, when its file changes, when it pauses or plays, every 30 s
  of playing, and at once when the launcher powers off or restarts - so a
  cut goes back half a minute at most, and the launcher's power-off (an
  empty battery's too) not at all. About two one-row writes a minute of
  playing, none while paused.
- **Gone** when a queue plays out to its end, when its file is no longer
  on the card at a start, and when a port starts: the port stops the
  daemon, and the launcher after it is no start after a power-off.
- **The start** opens the queue held - PLAY's paused=1 (the daemon's
  proto 7): the file at its second, nothing written to the device, a
  video's first picture there shown as after a seek - and Now Playing
  shows it paused at once, before the daemon has answered, with no sound
  of its own (nothing was pressed). After the tutorial, which comes
  first. In Shuffle All the songs after it are a
  new order: the order is not kept, Shuffle All being every song on the
  card. A held file that will not open stops there, rather than skipping
  to the next track, which would play.
- **Over a game.** A start that goes straight back into a game (the power
  went in it, MP4 playing over it) holds MP4's queue the same way, paused
  at its second, before the game's RUN - but opens no screen of its own:
  the game comes first, back with its menu up. SELECT in that menu is Now
  Playing on it, paused, A to carry on, and the shelf the game comes back
  to shows it paused, as all of it was before the power-off. The daemon
  opens the file while the game waits under its menu, and the game is
  heard: QUIET follows playing, and it is paused.
- *(Mine, 2026-11-19: powered off while playing, it comes back with the
  media paused where it was. And from 1.1.0-rc.3: powered off with a video
  playing in MP4 over a Game Boy Color game, SELECT in the menu after the
  power-on did not show that video, paused.)*

### 11.68 Screenshots
*(Asked for as a place in the launcher to view screenshots, and on
1.1.0-rc.3 the Screenshots option was missing from the home. My picks
in the Screenshots lab, 2026-11-20; each pick is one place,
src/shots_screen.h's list.)*

**A group on the home**, like Favorites, Recents and Collections, after them
(first when there are none of the three), once the card has a shot: no shot,
no card, as an empty Favorites shows none. Named **Screenshots** in the
language that is on, "5 screenshots" under its name, A's hint **Open**. Its
card is a placeholder until a real design comes: a pixel camera, its lens
ringed in lime, its flash firing, two poses of 400 ms each as Favorites'
heart beats (`res/system-art/original/placeholders/screenshots-card.py`).
Home Systems (11.48) has its row once the card has a shot, On as it ships;
its tag is SHOT.

**What it holds.** Every shot the Screenshot hotkey wrote (11.61),
`Screenshots/<System>/<Game> 2026-11-18 21.40.05.png`, and OpenBOR's own
*(my pick)*, which OpenBOR takes with SELECT and names itself,
`Saves/openbor/ScreenShots/<module> - 0000.png` (its `screenshot()` at the
pinned b8303cc: the module its `.pak`'s name, "Menu" in its own menu, the
number the first free one), under OpenBOR - of a system the card has games
for, on the home or turned off it: one stream, the newest first, the newest
2000. An entry has its game's name and title, found by the name the shot was
taken with (the hotkey's `shot_game_part`, OpenBOR's module; src/shotname.h),
and is owned by its system as on Favorites; its file is the picture's own
path. A shot of a game no longer on the card (renamed or deleted: Rename and
Delete Game leave the shots alone) stays, under the name it was taken with.
A file of another name is no shot. A hotkey shot's time is its name's wall
clock, kept by the calendar alone, never through a time zone; OpenBOR's name
has none, so its file's. Read once a scan, and again only after a game that
took a shot (Diatom's SHOT); never in a game. OpenBOR runs as a program of
its own, after which the launcher starts again and reads the card, so its
shots are there when it comes back.

**Its shelf** is a shelf's: Covers, Grid, List and Video, START stepping
them, kept by its tag. Each card is Recents' Last Screen card (11.48,
src/screencard.h): the shot at its own shape, scaled up whole by the nearest
pixel toward 448, its game's cover small in its lower left corner (its own
box art by the game's name; its generated card where it has none), made on
the art workers. Under the name, the shot's system and when it was taken,
"SNES · today 21:40", by the
calendar's days as Played says them ("3d ago" past yesterday), the clock as
MENU > Clock has it. No heart, no video snap and no snap mark. The foot: B
Systems, START the next View, X Delete; A's word **View**.

**A on a shot** opens it in the Video view (11.57), for as long as it is
open; the View the shelf keeps does not change. The shot is whole on the
screen at its own shape, as large as the screen holds it (on the Pixel 2 a
SNES shot is 549 x 480 pixels), on ink; the name's card at the top left
("Screenshots · 3 / 13", the game, its line); the band of shots at the foot.
After **hold-band** with no press nothing covers the shot: the band goes
down off the screen, and the name's card goes up off the top with it, in
**move**, as on every Video view (11.57) *(2026-11-20: the top card with the
name goes away too, so the whole image shows, and the collapsed footer is
nothing)*. **A** puts them away at
once, without the rest, and A held keeps them away *(straight to
full, with no wait for them to go)*; any other press brings
them back up in **quick** and does what it does. Until the picture is in,
its card shows whole above the band, as a game's does until its snap. Left
and Right step, L1 and R1 go to the next or the last game's first shot in
the shelf's order, B goes back to the View it was opened from, X deletes;
START plays **deny**. The viewer is for looking *(my pick)*: no key
starts the shot's game there, which starts from its own shelf. The picture
is asked of the art workers apart from the cards
(`SHOTS_VIEW_SYS`). On the shelf's own Video View (START) the same, with B
Systems and START Covers. A still shot does not hold the screensaver, as a
playing snap does.

**Delete Screenshot** (X, on the shelf and in the viewer) asks first, as
Delete Game does (11.31): "Delete this screenshot of Super Metroid? The game
stays. This cannot be undone.", Delete over **Cancel**, the cursor on
Cancel. Yes takes the file off the card and nothing else; the shelf is read
again, on the shot that took its place; the last one deleted, the group
goes and the home stands on what took its place. A card that will not let
it go says so ("The screenshot was not deleted. Check the card and try
again.").

**Its menu** is two rows under its name: **Sort By**, its own three -
**Recently Added** (the newest first, as it ships), **Name** and **System**
(the home's order of the systems), each game's newest first in those two -
and **View**. No count and no Random Game: a shot is no game.

**What it costs.** Nothing per frame and nothing in a game: a scan reads
`Screenshots/`, its systems' folders and OpenBOR's, names only (and a stat
of each of OpenBOR's, for its time), and finds the games by
name in the listings in memory (a sort of each folder's names, a look-up a
game); a card is made once on the art workers; the viewer's picture is one
texture, for the shot in focus.

Host shots: `home-screenshots` (and `home-screenshots-one`), `shelf-screenshots`
(and `shelf-screenshots-openbor`, OpenBOR's own),
`shelf-screenshots-grid`, `shelf-screenshots-list`, `screenshots-viewer`,
`screenshots-viewer-strip`, `screenshots-delete`, `screenshots-said`,
`screenshots-menu`, `screenshots-menu-sort` and `homesys-page-shots` (tools/i18n-shots.py, the
shots made up as PNGs), with `--shots-delete`, `--shots-said` and
`--shots-delete-now`. `check-shotname` holds the names and the orders;
`check-homesys-groups` the shelf with its system turned off, OpenBOR's shots
by their files' times, A in the viewer starting nothing, and Delete
Screenshot.

### 11.69 A game's file on its details
*(DoctorIssa on the Discord, 2026-11-21, under "Option to show (brackets) on
filenames": the tags tell versions apart, v1.1, regions, discs, and "Even if
we can't show them on the list, at least have them appear when you look at
the details of a game?"; my OK, for 1.1.0.)*

A shelf's title stops at the first bracket after a space (src/library.c's
`lib_title`: "Final Fantasy VII (USA) (Disc 1).chd" is "Final Fantasy VII"),
and the shelves, Recents, Favorites and the in-game menu stay so under Game
Names' Short, as it ships; its File Name gives every one of them the brackets
(11.71). A game's details (X on the shelf) give the brackets back:

- **File**, the last of the facts, after Genre and Core and before
  Achievements, in the facts' quiet style: the game's file as it is on the
  card, every bracket in it, less its extension, as Rename has the name, and
  less the folders the shelf only keeps it in ("Rom Hacks/"): "Final Fantasy
  VII (USA) (Disc 1)", "Mother 3 (English) (v1.3)".
- **A game in a folder of its own** (a disc set, a PSP game) is its folder
  and the file it starts by, "FF7/Final Fantasy VII (USA) (Disc 1)", "God of
  War/God of War - Chains of Olympus (USA)": the brackets are in one or the
  other, and neither is left out. A ScummVM game is its folder alone: the
  file in it is only what the core is handed.
- **Discs**, under File, for a game on more than one: how many, "4". A set's
  folder counts its discs as the scan does (a sheet's tracks not counted); an
  `.m3u`, loose or in its folder, the discs it names (its File is the
  `.m3u`'s name).
- **Long names slide**, never cut: the row is a fact the cursor never stops
  on, so a name too long for it moves as the page's other long facts do
  (`menu_row_moves`), from its start.
- **No file, no row**: Install PortMaster's entry and Splore's are ZyperOS's
  own, with no file of the card's behind them.
- **Card**, after File and Discs, on a handheld with two card slots once a
  second card's games were in the library since the start (11.77): the
  card's mark and "System Card" or "Second Card"; "Second Card (out)" with
  the mark crossed while that card is out of its slot (its File still
  shown). Elsewhere, no row.

Read as the page opens, with the rest (src/gameinfo_screen.c's `gi_gather`):
one stat, and a set's folder or its `.m3u` read for Discs; nothing more for
a game on its own, and nothing per frame. The File row was on this page once
and went as the title a second time; it came back for the brackets.

Host shots: `info-file-long` (a long tagged name, as it slides) and
`info-file-long-start` (at rest, its start), `info-file-discs` (a set of
four in a folder of its own) and `info-file-m3u` (an `.m3u` beside its four
discs), with every other details shot now showing File; `info-buttons` has
its cursor on Buttons (`--info-on-buttons`), which File put below the first
screenful. `check-titles` holds
the names and the counts of discs on real folders, `check-menus` the rows'
order.

**Two games of one title** *(drmoze on the Discord, 2026-11-23: on his
TurboGrafx-16 "2 copies of each game appear in the menu"; my pick, (b))*.
His USA and Japanese dumps, "Bonk's Adventure (USA)" and "PC Genjin
(Japan)", got one name from MENU > Downloads (ScreenScraper's for the game,
the US one first), and stood on the shelf as one game twice; two dumps the
shelf names from their files ("Neutopia (USA)", "Neutopia (Japan)") did the
same. Each keeps its name, and where two games of a system show the same
title, in any case, each gets what tells it from the other, from its file
(src/library.c's `lib_titles_apart`), on every view and wherever the title
shows (Search, Favorites, Recents, Collections):

- **its region**, when each has one and no two the same: "Bonk's Adventure
  (USA)", "Bonk's Adventure (Japan)";
- else **its region and the brackets the others do not all have**, a
  revision, a translation, a disc: "Zelda (USA)", "Zelda (USA) (Rev 1)";
- else **its file**, after a dot: "Bonk · Bonk (USA).pce", "Bonk · Bonk
  (USA).zip", and its folders too when only they differ; its extension
  alone where the title is the file's name already, "Bonk (USA) · pce".

A game with nothing to tell it by keeps its bare title, and a title that
stops being shared loses its brackets again. Worked out when the shelf is
read and again whenever a title changes (a download, Rename, Delete Game).

### 11.70 Favorites First
*(Asked for on the Discord: zazouboy, 2026-11-22, "it would be a nice option
to be able to get the favorites on top of their respective games lists"; my
OK, for 1.1.0.)*

**Favorites First**, a console shelf's MENU row right under **Sort By**:
**Off**, as it ships, the shelf as it always was, or **On**, the shelf's
favorites ahead of its other games. It is no order of its own but a split
on top of the one Sort By chose: the favorites in that order, then the
others in it (by Name, the favorites A to Z, then the rest A to Z; by Play
Time, the favorites most played first, then the rest). Each shelf keeps its
own, as it keeps Sort By and View, in the device's database by the system's
tag (`favfirst.<tag>`, "on" or "off"). Left, Right and A turn it over, as
Look's two-way rows do (Corners, Zyper), with the ring; the shelf under the
menu is sorted again on the same game (`sort_shelf_keep`, which Sort By uses
too). The menu's width is measured with the longer of On and Off.

- **Where**: a console's shelf, every View (Covers, Grid, List and Video). Not
  on Favorites, where every game is one; not on Recents, whose order is when
  a game was played, nor on Collections, whose order is the player's list;
  not on MP4's or Screenshots', which hold no games to favorite.
- **The heart** says which games are favorites: before the focused game's
  name in Covers, Grid and Video (Video's name card had none, and has it
  now, as the cover row's), and at the right of each favorite's row in List.
  Nothing else marks the end of the favorites: no rule, no heading, no
  count. The order and the hearts say it.
- **Folders stay first** on a shelf with folders (11.39), A to Z, and the
  favorites lead the games after them, in the folder shown; a folder is
  never a favorite. Splore stays the PICO-8 shelf's first entry, ahead of the
  favorites too.
- **The letter jump** (Up and Down on the row, Left and Right in List) stops
  where the favorites end even when the last favorite and the first of the
  others share an initial: Down from "Zelda II", the last favorite, lands on
  "Zanac", the first of the others, and Up comes back. Each part is its own
  run of initials.
- **A favorite marked or taken away** on the details page (X, then Y), or by
  File Transfer, sorts the shelf again as the page closes: the game goes up
  among the favorites, or back among the others at its place in the order,
  and the cursor goes with it, so the page closes onto the game it was
  opened on. A game deleted closes its part up.
- **Unchanged**: Random Game (it picks among all the shelf's games, in no
  order), the home's Favorites group and its order, Recents, Collections,
  and a shelf with Favorites First off. A shelf with no favorites, or only
  favorites, is in its Sort By order either way.

Whether a game is a favorite is asked once per game before the sort moves
anything (`sort_favorites_first`, src/sort.h), never per comparison: the
favorites are lifted out (at most 512, FAV_MAX), the others close up in
place, and the favorites go in at the front. The shelf knows where they are
(`fav_from`, `nfav`), which is what the letter jump reads. `check-sort`
holds the split in every order; `check-favfirst` walks a real shelf with
its own keys, in Covers and List, by Name and by Recently Added, the letter
jump at the favorites' end, and Favorites as it was. `check-menus` holds the
row's place, its values, its sound and that no other shelf's menu has it.

### 11.71 Game Names
*(Asked for on the Discord: DoctorIssa, 2026-11-21, under "Option to show
(brackets) on filenames", about 900 files told apart by their brackets, a
version, a region: "is there any chance there is a way we can have a setting
to show them"; 11.69 put them on the details first. My OK, 2026-11-23.)*

**Game Names** in MENU's Display tab, under Home Systems, says how every
shelf names its games:

- **Short**, as it ships, and nothing changes for anyone who never sets it:
  the downloaded name (MENU > Downloads' Names, or a gamelist.xml's), else
  the file's name less its brackets, its article in front (`lib_title`):
  "Final Fantasy VII", "The Legend of Zelda - Link's Awakening".
- **File Name**: the file's whole name, every bracket in it, less the
  extension, its article where the file has it: "Final Fantasy VII (USA)
  (Disc 1)", "Legend of Zelda, The - Link's Awakening (USA, Europe) (Rev 2)".
  A game in a folder of its own (a disc set, a ScummVM game) is its folder's
  name, "Chrono Cross (USA)": the name the scan keeps for it (`name`), what
  its art is found by too. Less the folders the shelf only keeps it in, as
  its File row (11.69) is.

**What wins.** Under File Name the file's name is over a downloaded one: the
player asked to see the brackets, and a download has none ("Mario Bros. (Arcade
Classic)" from the catalog is "Mario Bros (v1.1)", the dump on the card).
Under Short, the order is as it was: the downloaded name, then the file's,
cut. A name the player gives a game whose file keeps its name (Rename on an
arcade set or a port, #463, when it lands) is over both, in both: it is what
the player typed, as Rename's name is the file's, and so shown, on every
other game. Two games of one title told apart (#466, when it lands): under
File Name two names are the same only where two files are (a .zip and a .pce
of one dump), so only its last rule, the file, can apply, and it puts the
extension alone after the name ("Bonk (USA) · pce"); no region is put after
a name that has it already.

**Everywhere a game is named**: Covers, Grid, List and Video, Favorites,
Recents, Collections and Screenshots, Search, Play Time, the details'
heading, the in-game menu, and the name on the card of a game with no art
(11.1), so two discs of one game have two cards. A long name slides on focus
as every long title does, and is cut with its ellipsis off focus, as before. Name orders and the
letter jump go by the name on screen: under File Name "Legend of Zelda, The"
is under L. The File row stays on the details: it is the same words for a
loose game, but the one fact there for a game in a folder.

**Turned over at once**: Right and Left step it, and A opens the two, each
with what it does under the list, its example name in English. Kept in the
device's database (`names`: "short" or "file") and read before the scan, as
System Order is. Every shelf is named again in place (`refresh_game_titles`,
what a download of names runs), each cursor on its game, the name orders
sorted again; Screenshots built again, as its names are its games'. No
rescan, no card read.

`check-gamenames` holds the rule on a real folder and database (Short, File
Name, a set, the article, a downloaded name, the order, a refresh both
ways); `check-gamenames-shots` the List view's rows under each, as the Pixel
2 and as the Brick in both themes, and MENU's row turning it over;
`check-menus` the row's place and words.

### 11.70 The last start's restart
*(2026-11-23, with the slow start of 11.20: something that helps debug it
if players ever see it; my picks in the boot notice lab, 2026-11-24:
Zyper's bubble on the home, the report and the Discord, the code "K1W ·
0.6 s", also a freeze while playing, a row in About.)*

A start that stops in the kernel (a GKD Pixel 2 that stays black after a
cold start, 1.1.0) or a handheld that freezes while playing is restarted by
a watchdog or a panic, and plastron's crashlog writes a report at the start
after: zyperos-crash.txt on PX2BOOT, crash-*.txt in the logs File Transfer's
Download logs packs, and a summary of it in `/run/zyperos-lastboot.txt` and
PX2BOOT's zyperos-lastboot.txt (key=value: reason, stage, kernel_time, time,
version, device, last, report), on
the Pixel 2, whose kernel keeps its log across a reset (pstore); the Brick
and the Smart Pro keep none yet, so there it never shows. The launcher says
it once (src/lastboot.h):

- **Zyper's bubble on the home** (11.23's, as System Update's news): "I had
  to restart!" in **label**, and in **meta**, balanced on up to three lines,
  "The last start did not finish. Code K1W · 0.6 s. Sending your logs on the
  Discord helps." A freeze after the home says "The handheld froze." first.
  Held **hold-heat**, then gone, as his other words; never over a game or a
  menu (it waits for the home), and never twice for one report: the card
  keeps a copy (`.userdata/<device>/lastboot.txt`) with the day it was said.
- **The code**: the stage, the reason and the kernel's time at its last
  line, the same in every language and easy to read from a photo, its spaces
  no-break so it never breaks across lines. Stage: K1 the kernel before the
  card was found, K2 after it, before init; C1 to C3 the card (11.20's
  steps); U1 the version switch; U2 the copy; L1 ZyperOS starting; H after
  the home. Reason: W a watchdog (the launcher's, or a reset with no panic
  before the home, which is the chip's), P a panic (a lockup and an RCU stall
  panic too), T a task stuck (hung_task), R the card not found (rootwait), X a
  reset after the home with nothing of its own to say. One decimal under 10 s, whole seconds above. K1W against
  K2W tells the card's probe from what comes after it.
- **A reset that takes the RAM with it** (the PMIC's power cut, POWER held
  over a frozen start) leaves pstore empty. So crashlog keeps a marker on the
  card's games partition, `.plastron/starting.txt`, made at every start once
  the card is mounted (stage C1), a line appended for each of init's steps
  after it (U1, U2, L1: builtins, no fork), removed at the home's first frame
  by the launcher and at a clean stop by init. One found at the next start
  with nothing in pstore is a report too: its last step, W when U-Boot read
  the chip's own reset (`zyreset=chip` on the kernel's line, from the Pixel
  2's RK817), else X, and no time ("L1X"). Its cost: one small
  write at every start, synced in the background.
- **About ZyperOS, page 1**: a **Last Restart** row after Awake for, its
  value the code, for 30 days after it was said, so the code a helper asks
  for is still there once the bubble has gone. Read-only, as the rest of
  About.

Host shots: `--lastboot "stage=L1;reason=W;kernel_time=118.4"` (the bubble;
`;` for the summary's line ends), `--about 0` on a card whose
`.userdata/<device>/lastboot.txt` was said within 30 days.
`check-lastboot` holds the summary in letters and in words, the code, said
once, the card's copy and the 30 days; check-i18n-shots the bubble with the
longest code and the row, in every language.

### 11.72 The Link Cable

*(metior on the Discord asked for the link cable, 16 Nov. My pick on the
mock, 2026-11-18: as drawn, ideas-plan item 10. The Game Boy first; PSP ad
hoc is a later step of its own.)*

Two handhelds play a Game Boy or Game Boy Color game together as the Game
Boy's link cable did: trading, battling, two-player Tetris. Gambatte's
network Game Link carries it; the handhelds reach each other on the host's
own Wi-Fi, made as Player 2's is (11.43). Two Pixel 2s, two Bricks or one
of each (from 1.1.1): a Pixel 2 needs a Wi-Fi adapter in, a Brick's radio
is on its board. Each one is named by its model, the profile's
`short_name`, and its radio's last two bytes: "Pixel 2 7F2A", "Brick 0C11".

**The row.** The in-game menu's Game tab has **Link Cable** after Quick
Slot (Player 2's place, which a Game Boy game never has) on a Game Boy or
Game Boy Color game, whichever of the shelf's two cores it runs on, with
Gambatte on the card. *(My decision, 2026-11-27: the row on mGBA too. It
had no row there, as mGBA has no network link, and nobody would find the
feature on the shelves' default core.)* On Gambatte, the Game Boy shelves'
second core (11.62), A opens the page. On mGBA, A asks first, in the
question with two answers (11.3): **Restart on Gambatte**, "Restart this
game on Gambatte for the Link Cable? Your in-game save carries over, but
play since that save is lost. The game stays on Gambatte. Change it under
Core in its details.", Cancel
on the left with the cursor on it and B giving it, **Restart** in
**warning** (it loses play since the game's last own save: save states
are each core's). Restart makes Gambatte this game's own core, stops the
game and starts it again on Gambatte (from the shelf's turn, as
px2-open's open after a quit), and the Link Cable page opens over it at
once. The battery save is the same file for both cores.

**A game's own core** (2026-11-27, with the row above). A game can run on
a core of its own among its shelf's, over the shelf's Core row:
`core.<TAG>.<file>` in the handheld's database (as a game's own buttons
are `map.<tag>.<file>`), used by every start of it (A on it, Favorites,
Recents, px2-open's open without core=), one the shelf no longer offers
or the card lacks ignored. Its details page (X on the game) has the
**Core** row it always had on a shelf of two cores, now stepped by Left,
Right or A: the shelf's, said as the shelf's ("mgba (Shelf's)"), then each
core the shelf offers, round, kept at once; the shelf's removes the key.
The shelf's Core row and its other games stay as they were. Only the
Link Cable's question sets it from a game. Its value is Off, Waiting (this one hosts
and the other has not joined), Linked, or Lost (the other one went). With no
adapter in, the row is quiet and says Needs Wi-Fi (12's one name for no
network). The Pixel 2 and the Brick (`plat_link_wifi`, the hotspot it is
built on); the USB cable below where the port can give the power
(`plat_link_cable`: the Pixel 2, the R36S, and the Brick and the Brick Pro,
whose kernel has the USB host and whose AXP2202's Type-C logic says which end
gives the power; not the Smart Pro, whose Type-C logic is off, so its port is
never read for a link).

**The page**, over the paused game:

- **Host and Join**, two tiles as the USB question's (11.18): a dot sending
  out (`UI_GLYPH_BEACON`) over "The other handheld joins this one.", and a
  magnifying glass (`UI_GLYPH_SEARCH`) over "Find a handheld that hosts.".
  Under them "Each needs Wi-Fi. A Pixel 2 needs a Wi-Fi adapter in.", or what went wrong
  last time (the link lost, a host that did not answer or is linked with
  another, an adapter that would not start), in the same place. Both
  handhelds start the same game first, or two that link (Red and Blue).
- **Hosting**: a panel as wide as Player 2's page and as tall as the mock's
  (src/linkpanel.c), "Waiting for the other handheld" in **title** **text**,
  the code under it in **title** **accent-ink**, tabular (`4821`),
  "This one is Pixel 2 7F2A." and "On the other one: Link Cable, Join, then
  this code." in **meta** **text-soft**, and three dots in **accent-ink**
  whose brightest goes round every 300 ms, where they fit (a long
  language's two-line heading and the code take their room). B stops.
  "Starting the network" while the hotspot comes up.
- **Joining**: "Looking for a handheld that hosts" with the dots and "On the
  other one: Link Cable, then Host.", scanned again every 3 s; once some are
  found, "Choose the handheld to join" over them as rows, the one under the
  cursor the **accent** fill. A opens the number pad (11.5), "Code shown on
  Pixel 2 0C11", its four places empty and the focus on 1; START with the
  four digits joins, "Joining Pixel 2 0C11" while it does, START with fewer
  is refused, and MENU goes back to the list. *(2026-12-11: it was the
  whole keyboard, whose top row is the digits; a code is typed on a
  phone's keys.)* What is typed is read as four digits all the same
  (`link_code_typed`, spaces and dashes dropped, anything else said under
  the tiles), and a wrong code fails as a join that did not work ("Check
  the code and try again"): the host's network turns it down, and nothing
  is sent.
- **Linked**, the page closes on both and the game goes on at once, with a
  notice (11.7): **Link Cable** over "Linked with Pixel 2 0C11". The row
  opens "Linked with ..." and "While a menu is open on one, the other one
  waits.",
  A to stop, B to close.
- **A menu on one pauses both games.** A menu open on a Pixel 2 used to
  freeze the R36S it was linked with, and then that game reset itself.
  While a menu (or MENU's lock) is open on one handheld, the
  other one's game is paused too, the moment it next waits on the link,
  and a panel over it says why: **Link Cable** over "Pixel 2 0C11 paused
  its game", "This game goes on when that one does.", X Quit. It goes on by
  itself when the other one's does; the link lost meanwhile holds it for
  that instead (below). Only when both run this ZyperOS: with an older one
  on the other end the game there waits at its next transfer, as before
  (**Gambatte**, below).
- **The link lost holds the game.** *(1.1.1-rc.10 on my Pixel 2 and my
  R36S on one cable, 2026-12-04, Sargon Chess on the 4-in-1 Fun Pak. I
  pulled the cable, and the R36S's game stood still; I quit it on the
  R36S, and the Pixel 2's put a box of garbage on the screen, played a
  tone and went back to its own menu. My decision the same day: hold the
  game and ask.)*
  The games did it themselves, as on a Game Boy: with no partner, the
  side that clocks the transfers reads 0xFF (which a game that does not
  check reads as the other's bytes) and the side that waits for a clock
  waits for ever, as a game's link code often has no time limit. So when
  the other one goes (the cable out, its game ended or crashed, no beat),
  the game here never runs a frame with the link's end in it unless the
  player says so: the core holds it at the transfer that reads the end,
  or before its next frame when it was off the link then, with no frame
  between (tools/gblink-loopback.c counts them: none, at a transfer and
  between frames), and a question over the game's picture asks what next
  (PAUSED for=linklost, src/link_screen.c's `link_lost_ask`), a list as
  11.36's: **Link Lost** over its rule, then
  - **Link Again** (`UI_GLYPH_BEACON`), "Host or Join, and the game goes on
    where it was.": the link page, Host and Join as ever; linked, the game
    goes on from the transfer it was held at, on the new connection. The
    page's B comes back to the question. A Link Again links once the other
    player picks it too, Host on one and Join on the other.
  - **Keep Playing** (`UI_GLYPH_PLAY`), "Without the other one. Some games
    stop or go wrong.": the link stops (its core's link off, as the row's
    stop), and the game is a Game Boy with no cable from there. The line
    is the warning: a game that clocks reads 0xFF, one that waits stands
    still, as Sargon Chess did.
  - **Quit** (`UI_GLYPH_CANCEL`), "The game ends.", as the in-game menu's.

  The cursor starts on Link Again and B gives it (it loses nothing: the
  game stays held until the page links or the question comes back), X is
  Quit (11.28's **X is Quit**), Up and Down move, Left and Right too, and
  A takes the row under the cursor; the hints are "A Choose  B Link
  Again". It comes by itself, so it keeps 11.36's guard: a button down as
  it appears, or pressed in its first half second, counts only once let
  go and pressed again. POWER and the idle sleep end the game as from the
  menu. Each handheld asks for its own game; the one whose other quit is
  asked alone.
- A stop that brings the Wi-Fi back says "Bringing the Wi-Fi back" while it
  does, a second or two, as File Transfer's hotspot says its own.
- X is Quit in every state of the page, as from any row of the in-game menu
  it opened from (11.28's **X is Quit**, as on Core Settings, 11.65): the
  page closes and the game ends as Quit ends it, which stops the link. So
  does X on the page that opens by itself over a game started again on
  Gambatte for it.

The page's own lines say "handheld", never a model, since the other one
can be either (1.1.1; "the other Pixel 2" until then). "Pixel 2" is never
broken across two lines: the strings hold a no-break space between its
words.

**The network.** The host makes its hotspot (src/hotspot.h's
`hotspot_start_named`) under a name of its own, `ZyperOS-Link-` and the
host's own name (`ZyperOS-Link-Pixel 2 7F2A`, `ZyperOS-Link-Brick 0C11`;
`ZyperOS-Link-7F2A` until 1.1.1, which named every host a Pixel 2), so a
scan tells it from File Transfer's `ZyperOS-7F2A` and the joiner lists each
host by its model. A host under the joiner's own name is another handheld
whose address ends in the same two bytes, and is listed: Join stops this
handheld's own host before it scans, so its own network is never in the
list (until 1.1.2 the joiner skipped its own name, and as every TrimUI had
one address, a Brick never saw another Brick). Two hosts under one name at
once (a third handheld that sees both) are one row, as the Wi-Fi scan
keeps one row a network name, and the join goes by the name, so the
supplicant picks one of them. The host has a code of four digits, new from the kernel's
random each time it hosts, 0000 to 9999 each as likely: the host's page
shows it and the joiner types it. The WPA2 password is `zyperlink` and the
code, as WPA2 wants eight characters at least. *(The first build made the
password from the network's name with a fixed salt, so the other handheld
needed nothing typed; a security review of the pull request found that
anyone near could make it too and join the host's network. An eight-letter
code came next; I chose four digits, 2026-11-22, as they are quick to type,
knowing that someone near who captures the handshake tries the ten thousand
offline in seconds.)* So the link's network carries nothing else of the
launcher's. The beat's socket binds the link's own address (10.42.1.1),
never every address, and the joiner's its own address on the host's network,
on the same port 56399, where the host answers its hello (an ephemeral port,
as the first build had it, never heard the welcome); Gambatte's server listens on every address, as the
core has it. While the link holds the radio (`link_holds_radio`: hosting,
joined, or scanning), Developer Mode's SSH over Wi-Fi and its zyperos.local
stop and come back after (`sshlink_facts.link`, `check-sshlink`); a
development image's own name there stops too. File Transfer's server is
started by its screen alone, which no game opens, and Player 2's p2d by an
NES game alone. The kernel has no netfilter (plastron's linux.config:
`CONFIG_NETFILTER is not set`), so there is no firewall to add. A
development image's own dropbear, which a release image never starts,
keeps listening, keys only. WPA3-SAE, which would leave the code only online guesses, is not
there yet (a security review asked, 2026-11-22): the image's hostapd 2.11
is built without SAE (`# BR2_PACKAGE_HOSTAPD_WPA3 is not set`, so no
`CONFIG_SAE` in its .config), though wpa_supplicant has it
(`BR2_PACKAGE_WPA_SUPPLICANT_WPA3=y`, `CONFIG_SAE=y`); and the adapter the
hotspot is built on, the RTL8188EU on Realtek's own 8188eu driver, knows
only the PSK and 802.1X key managements in its cfg80211 code
(ioctl_cfg80211.c), with its access point's authentication in the driver,
so SAE in hostapd's userspace would not reach it. It needs
`BR2_PACKAGE_HOSTAPD_WPA3=y` in plastron's zyperos.config and an adapter
on a mac80211 driver with access point mode, then SAE with `ieee80211w=2`
on both ends and WPA2 only where the adapter cannot. The joiner joins it for the game's time (src/wifi.h's
`wifi_join_temp`): never saved to wpa_supplicant.conf, a new lease asked as
it joins, and at the end the network removed, every saved network enabled
again and a new lease from the one it rejoins.

**The cable.** *(2026-11-22: two Pixel 2s on one USB-C cable, a
closed link with no code and no adapters.)* The Pixel 2's one port has no
Type-C controller the system can talk to; plastron's usbrole sets its role
from the PHY's ID pin and asks the launcher before it ever gives power
(11.36). Its CC lines take a side by themselves at each plug: a Mac met
them on either side across nine plugs (2026-11-10), so the port is a dual
role one. Between two Pixel 2s that makes, at each plug, one of them the
end that **gives** power (its ID pin says a plug wants power: usbrole's plug
that may be asked about) and the other the end that waits for it, which
sees nothing at all on its port (no power in, no pin) until it is fed, and
then sees a computer's port (SDP). Which end is which is the plug's, never
the player's choice, and only the end that gives power can join: Host
there would wait for a Pixel 2 that never gets power to see it, and the
other end has no cable to host on until then (a first report, 2026-11-28,
two Pixel 2s and Game Boy Tennis did not link; the desk test passed
because a Mac gives the power). So the page reads the end it is
(`link_cable_side`): with no adapter in and a plug that wants power, the
port a host already, or a port that powers this one with data, it takes the
cable (`link_medium_of`). On the end that gives power the line under the
tiles says "On the USB-C cable: no code. Join here first, then Host on the
other.", and Host is refused (the deny sound, the line saying why); on the
end that is fed, "On the USB-C cable: no code. Choose Host here.", and Join
is refused. The end that waits for power shows Needs Wi-Fi on its row until
the other joins. **Join** asks usbrole to make its port the host for the
plug on it (the USB Accessory answer, `plat_usb_power_grant`; usbrole's
rules never give power while power comes in, so two can never both), takes
its own address off usb0 while it joins (`plat_cable_join`: a development
image's Developer Mode binds the gadget at boot, and usb0 keeps its address
after any File Transfer; each handheld's address is its own, src/cableid.h,
but where two share a block, about once in 16,256 pairs, the joiner's hello
would never leave it), meets the other's gadget as it meets a phone's
network (cdc_ncm, `plat_phone_link`), takes the address the other's udhcpd
gives, and says hello to the other end of that /30, the host's own address,
until the host answers, with no limit while its port
gives power: "Joining over the cable", "This one gives the other power while
they are linked.", "On the other one: Link Cable, then Host." The other
player only starts once fed, and a Developer Mode gadget gives the address
before Host is chosen, so the Wi-Fi's 30 and 10 seconds would fail a link
that was on its way; the cable coming out ends the wait. **Host**, on the
fed end, binds the port's network gadget (NCM, `usblink_for_transfer`, as
USB File Transfer does; its own address and udhcpd come on usb0 after the
bind,
on the platform's network thread), marks the plug answered (no Computer
Connected after it), and waits as the Wi-Fi's host waits, with no code ("On
the other one: Link Cable, then Join."). Its beat's socket on its own
address is
tried again every quarter second for ten seconds: a release image that
never bound the gadget since its start has no usb0 until the bind, and the
socket made at once failed every first Host there. A failure on the cable
says the order again for that end ("Choose Join here, then Host on the
other Pixel 2." where it gives power, "Choose Join on the other Pixel 2,
then Host here." where it is fed). From there the hello, the beat and the
core's options are the Wi-Fi's, with the host's own address for the
server's.
The joiner's port stays the host until the cable comes out: only usbrole
writes the role. Each end says in the log which end it is, with usbrole's
state at each change, and the joiner each step of the other's network
(the interface, the address), for the first test on two Pixel 2s. With no
adapter to name it, a handheld on the cable is named by its own serial's
last four hex digits (the device tree's serial-number, else the card's), so
the host is never "Pixel 2 0000" (link_mac_or_serial, 2026-11-27). Desk
mode joins a Pixel 2 that hosts on the cable with
`ZYPEROS_DESK_LINK_CABLE=1` (the computer on its cable's /30, the Pixel 2
at the other end of it, or at `ZYPEROS_DESK_LINK_HOST`, as "Pixel 2
DE5C"): src/link.c's real joiner against a real host. What only two real
Pixel 2s can say: that the end that waits for power reads nothing on its
port and the one that gives reads a plug that wants power (the CC lines'
own choice, as with the Mac); that the fed end's PHY reports the joiner as a
data port; that cdc_ncm binds the gadget; how much the fed end draws to
charge from the joiner (its battery); and the What did you plug in?
question after the game.

**The launchers' word.** A datagram each way on port 56399, beside
Gambatte's 56400 (`ZLINK1`, then hello, welcome, busy, beat or bye, the
name and the game's title): the joiner says hello, the host turns Gambatte
into the server and welcomes it, the joiner turns it into the client. The
joiner takes a welcome or busy from the host it asked alone, and once linked
each hears its peer's address alone: another device on the host's network
cannot answer for it (a security review, 2026-11-26). While
linked each sends a beat every half second, from the game's tick and from
every screen over its pause, so a menu open is never a lost link. No beat
for 6 s is the link lost: one notice, "Link lost", and the row says Lost.
The core's link stays on, so the core holds its game as it reads the link's
end (**The link lost holds the game**, above), until Keep Playing turns it
off; it was turned off at once, and the game read 0xFF. A bye (the other one
stopped, or its game ended) says "Pixel 2 0C11 left the link". A third
handheld's hello is told busy. Every end of the game says bye and takes the
network down.
A lost link (no beat, a bye) also cuts the game's own connection in the
kernel at once, that one alone: the game's port at the core's end on the
host, at the other's on the joiner, and the other handheld's address at the
other end, as the port is inside Linux's ephemeral range and another
connection can have it too (`linknet_cut`: SOCK_DESTROY over
NETLINK_SOCK_DIAG, which each handheld's kernel has with
`CONFIG_INET_DIAG_DESTROY`, the Pixel 2's and R36S's 7.1 and the Brick's
and Smart Pro's 4.9 alike), so a core waiting in its read for the other's
answer returns at once and holds its game. On the cable, the cable out is the link
lost at once, not 6 s later: the host's port has no power (VBUS), or the
joiner's port gives none or its network is gone (`cable_out`). The hello
and the welcome carry a fifth field, the words this ZyperOS knows
(`LINK_FEATURES`, "pause numbers"); an older one sends four fields and reads
only four, so it ignores the fifth, and a peer that sends none is an older
ZyperOS: its game is never sent HOLD nor a numbered transfer (below), and
the log says so. One that says "pause" alone gets HOLD and plain
transfers.

**Gambatte.** Its link is two bytes each way a transfer over TCP, the side
that clocks a transfer waiting for the other's answer, so the two games run
in step. The core options (`gambatte_gb_link_mode`,
`gambatte_gb_link_network_port`, the server's address as twelve digits,
`gambatte_gb_link_network_server_ip_1` to `_12`,
`gambatte_gb_link_pause`, enabled when both launchers said "pause", and
`gambatte_gb_link_numbers`, enabled when both said "numbers") go to Diatom
as SETOPT while the game is paused, sixteen in all, and the core reads them
on its next frame. mk/patches/gambatte-link.patch makes the link
safe to lose and to pause:

- **A menu pauses both.** As Diatom opens a menu it calls the core's
  `retro_zyperos_link_pause(true)`, and `false` as the game goes on; the
  core says HOLD `{0, 'H'}` and GO `{0, 'G'}` to the other core on the
  link. Every unit on it is two bytes, written and read whole, by the
  game's thread on each side (and a reply between frames by the link's
  own thread, below): a request `{value, 0 to 15}` (fastCgb,
  and the transfer's number, below), a reply `{value, 128}`, HOLD or GO. The second byte tells them apart, and no
  game's unit has 'H' or 'G' there, so wherever one comes (before a
  request, between a request and its reply) it is read as itself, never as
  a game byte. The side that reads HOLD where it waits on the other (the
  master for its answer, the slave at its next transfer) asks Diatom to
  hold its game (`RETRO_ENVIRONMENT_PRIVATE | 0x5A4C`, with the socket);
  Diatom holds it inside the frame as a menu does (PAUSED for=link; the
  launcher's panel over it, src/link_screen.c's `link_held`) until the
  socket has something to read (GO, or the link's end), says LINKBACK, and
  goes on at the launcher's RESUME. GO goes only on the connection HOLD
  went on, and neither is sent unless both cores know them (the option): an
  older core would read HOLD as a game byte. A frontend that cannot hold
  (RetroArch) waits in the read.
- **No wait of its own.** A read waits for as long as the other one is
  there: a paused one says HOLD, and one that went is cut by its launcher
  (above). Its ten-second wait (SO_RCVTIMEO) read the other player's open
  menu as a cable pulled, and Double Dragon II reset itself (2026-12-03).
- **The other one gone holds the game.** The core never gives the game
  0xFF from a partner that went. The end of a connection that had the
  other one (its close, the launcher's cut, an error), read at a transfer
  or, for a game off the link then, by a poll before each frame
  (`retro_run`), asks Diatom to hold the game
  (`RETRO_ENVIRONMENT_PRIVATE | 0x5A4D`, with no socket): PAUSED
  for=linklost, the launcher's question, then RESUME once the launcher has
  set the link's options for the answer. The core reads them at once. The
  same ones keep the link as it is, and the transfer is made on the new
  connection: a master's waits up to a second for it (the reconnect's own
  `LINK_RETRY_MS`) and holds the game again with none. The mode off is a
  Game Boy with no cable. A unit still to read from a peer that closed is
  a transfer the other one never had the answer to and makes again, so it
  is dropped, never the game's twice. A frontend that does not know the
  call (RetroArch) reads 0xFF and connects again, as before.
- **A transfer is never taken twice.** An answer lost on its way as the
  cable comes out left the slave's game with a transfer the master made
  again on the new connection, and the slave's game took it twice: from
  there each game's bytes were one off the other's (tools/gblink-loopback.c
  --reply-lost drops that answer on a stand-in cable to show it). So the
  master numbers its requests, three bits beside fastCgb in the second
  byte: numbered, the number (one bit, the other one for each new
  transfer, the same for one made again) and again (made again on a new
  connection: its request went, its answer never came). The slave keeps
  its answer to the last numbered request its game took, and a request
  made again with that number gets that answer again while the game takes
  nothing; any other request is the game's. A master numbers only when the
  option says the other core reads numbers (`gambatte_gb_link_numbers`),
  and a slave reads fastCgb as the low bit, so a core that knows nothing
  of it (an older ZyperOS, RetroArch's) links as before. The numbers go on
  across Link Again, Host or Join either way, and start again with the
  link's next start after the game went on alone or ended. Upstream
  Gambatte has no such thing: its master reads 0xFF from a lost link and
  connects again, the transfer gone.
- **A request is answered between frames.** *(2026-12-09: a TrimUI Brick
  linked with an R36S over Wi-Fi ran Tetris DX at 32 fps and Heiankyo
  Alien at 22, unplayable on both.)* A handheld runs a frame in a burst (a
  Brick's 2 ms of its 16.6), presents it and waits for its display. The
  master waits in its transfer for the answer, and the slave's game looked
  at the link only inside its own burst, so a transfer waited for the
  slave's next frame: up to a frame, and as the two displays are never in
  step that wait went round every value. The Brick's core waited 16.6 ms a
  frame in Tetris DX and 33 in Heiankyo Alien, for 2.1 ms of its own work.
  A slave's game that waits by reading SC also asked the socket at each
  read (an ioctl() and a poll()), thousands of times a frame. Now the core
  has a thread of the link's own. It waits on the socket (SO_RCVLOWAT, a
  whole unit) and says when something is there, so the game's look makes
  no system call until then. Between frames it makes the look the next
  frame would make first, at the same cycle on the same state
  (`GB::linkIdle`): a request the game is ready for is answered at once,
  the game taking its byte as it would have at its next frame's start, and
  the master waits for the Wi-Fi alone. Diatom's calls into the core (each
  `retro_run`, the states, reset, load, unload, the pause) hold the core's
  lock, which the thread only tries. It answers requests alone: HOLD, GO,
  an error and the link's end stay with the game's thread, and nothing is
  answered while the game is paused, so a menu still pauses both. A game
  that makes one transfer a frame (Tetris's way) keeps both handhelds at
  the display's rate. One that makes more still waits for the other's next
  frame for each one after the first: the slave's game must run to be
  ready for the next byte, and it runs only in its frame's burst. Past
  that, the two games must run in step in Game Boy time, not each on its
  own display, which is a design of its own. tools/gblink-pace.c measures
  it (`check-gblink`).
- **An option set keeps the link.** Any option set (a menu's, or the link's
  own sent again as the link is made again) started the link again,
  closing its connection, and the other handheld read its partner gone.
  The same settings now keep it.
- No SIGPIPE, the two bytes read whole, a closed peer noticed, a lost
  connection tried again every second on a monotonic clock (it was five
  seconds of CPU time), a connect that waits half a second, SO_REUSEADDR
  for a second game hosting at once, and the link ended with its game
  (Diatom keeps the core loaded between games). It also mends the core's
  own serial shift: a byte read in the middle of a transfer took the
  value's top bits again at every read, so a game that waits on SC read
  every byte as 0x00 or 0xFF.

Diatom keeps up to 64 options a game (32 until the Link Cable's came).

**The parts.** src/link.c (no SDL; every action through `link_ops`, which
tools/link-check.c fakes: `check-link`), src/linknet.c (the datagram
socket), src/link_screen.c (the row's state, the page, the ops on the
device), src/linkpanel.c (the panel). tools/gblink-pace.c links two
Gambatte cores built for a computer through a stand-in Wi-Fi (1.5 ms each
way), each run as Diatom runs a game (its frame, a Brick's 6 ms present,
the wait for its display, 60.235 Hz on one and 60 Hz on the other), with a
slave's game that waits on SC and one that waits in HALT, one transfer a
frame. It counts and never times: a frame rate on a computer is that
computer's (the master's 60 fps read 46 to 55 beside a merge gate). No
frame of the slave may start on a request its game was ready for with no
thread of the core's own to answer it (the master's game then waits for
the other's frame, not for the Wi-Fi); its core makes 8 system calls a
frame or fewer on a Mac; every transfer made is taken. The frame rates,
and two and three a frame, are measured and said. tools/gblink-loopback.c links two
Gambatte cores built for a computer over the loopback and holds the core's
side: bytes that cross whole both ways; a pause on one holding the other
within half a second and letting it go within half a second of GO, both
ways, HOLD sent in the middle of a transfer, no byte of either game moved
and no new connection; no HOLD with the option off, and that option set
keeping the link; a stopped peer waited for past the old ten seconds until
the socket is cut, then the game held for the link lost within half a
second with no frame between, and both games going on where they were after
Link Again (no transfer lost, made twice or read as 0xFF); a cut between
frames holding the game before its next frame and the other within its own,
Keep Playing a Game Boy with no cable on each (0xFF to the side that
clocks, the other waiting, no frame past half a second, no hold again) and the
link on again after; and an unloaded game holding the other at once, held
again after a Link Again with nobody to link with, then Quit. With
--reply-lost, a stand-in cable between the two drops the slave's answer as
it is pulled, its game having taken the transfer: both held, Link Again, and
the master's transfer made again answered again with the slave's game
taking nothing, both games where they were.
tools/gblink-diatom.py holds Diatom's part (PAUSED for=link, LINKBACK; a
cable pulled holding both games, PAUSED for=linklost, and Link Again with
no byte bad; a game ended, and Keep Playing) and tools/linkcut-check.c the
cut on a Linux kernel (`check-link-cut`, with each board's kernel config).

On mGBA: `ask-link-gambatte` (the question), `gamemenu-link-mgba` (the
row), `info-core-shelf` and `info-core-own` (the details page's Core row),
light and dark; `check-link-core` drives it in desk mode (the question,
Cancel, Restart, the page at once, the other games on mgba, the row back to
the shelf's). The page's foot is "Move", "Choose" and "Close", a question's
capitals (`keyhint.close_tiles`; a panel's foot keeps "close").

Host shots: `link-tiles`, `link-starting`, `link-waiting`, `link-looking`,
`link-found`, `link-joining`, `link-linked`, `link-lost`, `link-failed` and
`link-stopping`, `link-held` (the other one's menu open) and
`link-lost-ask` (the link lost's question) (`--link KIND`), and
`gamemenu-link` and
`gamemenu-link-no-adapter` on the row (`--gamemenu 4 --link KIND`, the Game
Boy shelf on Gambatte).

**Not yet.** Two handhelds on the same home Wi-Fi do not link through it:
the host always makes its own network, as the plan has it. The Brick is not
offered the row (its radio's access point is untried). PSP ad hoc, the
plan's second step, is its own work.

### 11.73 Loading a game

*(2026-11-30: a loading state in the menu for every game started or
resumed. My picks in the loading lab the same day:
after 500 ms; the cover zooms in; animated, drawn by Diatom; the paused
frame dimmed; what is happening.)*

Every Diatom game, from the shelf and from the in-game menu. A port's loading
screen (11.11) stays as it is.

**Before.** A start kept the shelf's last frame frozen on the panel until the
game's first frame; Continue, Load and Reset showed black, then the game.
Measured on a Pixel 2 (rc.6): a Game Boy start 80 to 180 ms, the first game
after a boot about 520 ms; a PSP start with its resume state 160 to 210 ms to
its first frame and 350 to 490 ms until the state is back; a Dreamcast's
first start about 1.0 s; a Nintendo 64 game's 61 MB zip 3.5 to 4.2 s (about
2 s unzipping and 1.2 s in `retro_load_game`), the shelf frozen for about
3.4 s of it, which looks hung. The black of a resume was the launcher's own:
it presented black twice before RESUME, to clean the pages around the game's
picture, and that black stayed until the game's next frame.

**When.** Nothing changes for a start or a resume that is done within
**hold-load** (500 ms): no frame, no wait, no work on either side but a
sleeping thread woken. Every measured fast case stays as it was; the
Dreamcast's first start and the zips get it. One that is still loading then
gets its loading picture, coming in over **load-in** (200 ms, a fade) from
what the panel showed. It goes when the load ends, at Diatom's RUNNING, and
the game's first frame replaces it.

**Who draws it.** Diatom presents through its port and the launcher through
GL, and the two never present at the same time: after RUN the display is
Diatom's. So as the load starts Diatom asks for the picture (`LOADING path=
w= h= seq= stage=`), and the launcher draws it off the panel at the panel's
size and writes it while the hold runs (`diatom/src/loadpic.h`'s file: the
picture, what the panel showed, the bar's line and color, a sprite's frames,
a line for each stage). It takes the launcher 170 to 340 ms on a Pixel 2:
asked at the hold, as in rc.7, the picture came 0.7 to 0.85 s after the
start. A load that ends first stops the drawing at its RUNNING, or at the
ERROR of one that failed (`plat_resident_load_over`, asked between the
drawing's steps and before the file is written): nothing is written for it,
and nothing shown. One that
ends before Diatom's thread has woken is not asked for at all. Past the
hold Diatom shows the file from a thread of its own while its frame loop is
in the load, at 30 frames a second: the picture coming in, then its moving
parts.
The launcher has its last frame in a texture on the Pixel 2 and the host
(`plat_shown`); on the Brick, which draws straight into its framebuffer,
Diatom reads the panel back instead (`diatom_port_shown`). Each port draws
the frames as they come, alone: no Border, notice, level bar, disc or
On-Screen Stats over them (`diatom_port_loading`).

**A start.** The lab's zoom option at its end: the zoom itself would cost
every start that shows it the **launch** token's 190 ms before RUN, and a
picture that comes after a wait can only be Diatom's, so the cover stands
where the zoom ends. The cover in the shelf's 384 x 328 box at (512, 376),
zoomed to 1.25 and risen 56, with the **focus** lift; behind it the port
loading screen's backdrop, the cover blurred to fill the screen under the
theme's **ground** from 70% at the top to 90% at the foot, raised as far as
the words need for 4.5:1 over this cover. The game's name in **title**
**text**, one line centered, its line's top at 560 (64 high). The bar's line
under it, 420 x 8 at 648 in **track**, centered, lit in **accent-ink**: from
its left edge as far as a zip has unpacked (its bytes read, then inflated,
are known), and otherwise a quarter of it crossing it and back on **sweep**,
as the card's check with no estimate. Under the bar, one line in **meta**
**text-soft**, centered, its line's top at 668, that follows the load:

- "Unpacking the game." while a zip is unpacked, Diatom's or a core's own
  (DSperate's, its first start of a game)
- "Loading the game." while the core loads it
- "Restoring where you were." while its resume state is put back (a core
  that draws with the GPU puts it back after its first frames, so its start
  ends before)

**A resume.** Continue, Load and Reset from the in-game menu (and Reset
Game's question, the lock, the Link Cable's page): the launcher's last frame
before RESUME is the paused game, where Diatom draws it, black around it,
never black all over. What the choice does to the game (a state saved, the
undo state and the one chosen loaded, a reset) is said after `RESUMING`,
which hands the display over, and before RESUME, so it is the resume's load.
Past the hold, the paused frame dims under the in-game menu's
**scrim.game**, with Zyper's loading loop (res/loading, 12 frames at 12
fps, 192 x 186 at 416, 250, centered) and one line in **meta**, its line's
top at 470, in Salt & Pepper's **text** as everything over a paused game:
"Resuming.", "Loading the save state." or "Starting again.".

**Cost.** Measured on the host (an M-series Mac, Diatom's desktop port, its
stub core). Diatom alone: RUN to RUNNING for a load inside the hold, 20 runs
each, a median of 0.90 ms with the picture named (and a stand-in launcher
writing it) and 0.83 ms without. The launcher and Diatom in desk mode, A to
the game's first frame, 30 runs each against the build that asked at the
hold: a 100 ms load 107.0 ms (min 103.1, max 140.3) against 108.4 ms (104.0,
112.8), its picture drawn and written in 5 to 15 ms and not shown; a load of
no time 4.0 ms (2.3, 14.7) against 5.0 ms (2.3, 7.6), the launcher stopping
at its RUNNING with nothing drawn in 29 of 30. A slow load's picture is
shown at the hold (504 and 505 ms in). Diatom's thread 0.10 to 0.16 ms of
CPU a frame at 640 x 480 and 0.24 to 0.29 ms at 1024 x 768. On the Pixel 2
(rc.7) the launcher took 170 to 340 ms to draw it and Diatom's thread about
6 ms of CPU a frame.

Host shots: `loadstate-start-unpack`, `loadstate-start-load` and
`loadstate-start-restore` (`--loadstate start --loadstate-stage STAGE`, the
bar at `--loadstate-fill` or sweeping at `--shot-at`), and
`loadstate-resume-continue`, `-load` and `-reset` (`--loadstate KIND`),
each failing where a line is short of its contrast. Diatom's
`check-loadpic` holds the file and its frames, and `check-loading` the
request, the frames, a resume's, and that a fast start does no picture
work past its request (counted from Diatom's log, not timed);
`check-resident` that an ERROR after a LOADING stops the drawing as a
RUNNING does; `check-loadstate` the launcher and Diatom together in desk
mode, as the Pixel 2 and the Brick: a start and a Reset whose loads go on
until the check ends them, each step taken at its event (no picture before
the hold, the panel the launcher's picture once its file is complete, the
game's first frame after the picture), and a fast start whose drawing stops
at its RUNNING or never begins, nothing written or shown. The target itself,
each picture ready at the hold, is a handheld's to measure, not a shared
runner's: Diatom says at each hold whether the file was complete and at
which look the picture came, and `tools/loading-hold.py` reads it from a
Pixel 2's log before each release (docs/device-test-loading.md).

### 11.74 Stick calibration

*(My idea, 2026-12-01, after the R36S's sticks came short on one side: a
calibration in the Controls page. My picks in the stick calibration lab the
same day: a Sticks row in a game's Controls tab and in MENU > System; a
tutorial step too; one stick at a time; a circle with the outline it
records; it ends by itself after a steady second; X resets, asking first; a
Try It after saving. In 1.1.1, since the R36S ships in it.)*

**Why.** Each stick's two halves reach different lengths, and differently on
each unit. My R36S-V21 on test.10 (#558's range line, of -1800..1800): X
-1304..1800, Y -1662..1414, RX -1800..1230, RY -1634..1575. The joypad driver
centres a stick at rest and scales both halves alike, so a game reads the
short side as a part push: Mario walks left and runs right.

**Where it is fixed.** In what reads the sticks, below every program, so
every program that reads the pad gets it: Diatom, PortMaster's ports (SDL,
gptokeyb), standalone emulators and PICO-8. The launcher keeps each way's
reach in the handheld's database (`stick.x.neg` ... `stick.ry.pos`) and, at
each start before any game or port reads the pad, gives each way the gain
(percent, 1 to 1000, of a read at the measure) that takes it to full scale.
Nothing kept, nothing given: the reader's own, as before. SDL scales an axis
min..max as one line, so the input layer above the reader could not give two
halves two scales.

**The stick readers.** The calibration is modular as every other device
feature is, so each handheld with sticks of a new kind adds a file and
nothing else. The calibration, its screen and the tutorial step name no
handheld: they talk to one reader (`stickcal_gains`, `src/stickcal.h`: here,
measure, read, write, own), which the handheld's own file gives
(`plat_stick_gains`), `src/device/<name>_sticks.c`, named by its build
(`src/device/build.h`, `sticks`; `ZYDEV_STICKS`). No file, no reader (the
weak default): no Sticks row and no tutorial step. A handheld with sticks of
another kind adds its file and names it; nothing shared changes.

- **The R36S** (`rocknix_sticks.c`): plastron's kernel patch
  8-px2-joypad-stick-tuning gives its joypad driver eight files,
  `abs_{x,y,rx,ry}_{neg,pos}_tuning`, one gain for each way the input device
  reports, before the driver's invert. The measure writes 100 in all eight.
  Its own: the device tree's gains (Reset, below). The Pixel 2, on the same
  kernel, has no sticks and its driver makes no files.
- **The Smart Pro** (`sppad_sticks.c`): no driver reads its controls; its
  pad program sppad does (`tools/sppad.c`), started before the launcher, and
  every program reads the gamepad sppad makes, -1800..1800 each way. sppad
  takes the same gains on its socket (`/run/sppad/sppad.sock`, the commands
  in `tools/sppad.h`), root's alone as the launcher's own command socket is
  (`src/ctl.c`): its folder 0700 and sppad's, the socket 0600, and a peer
  of any other user closed unanswered (`tools/sppad_ctl.c`); the measure
  has it send each reading's distance from the centre as it is, no dead
  zone, no gain. Its own: each way learns its reach
  as it goes (a third of the centre's value until the stick goes further),
  as before the calibration, and that is how it reads one: minus the gain
  its reach so far comes to, so a cancel puts the learning back, not a
  number. Its centre is the mean of 8 readings at rest; a spread over 200
  raw, TrimUI's own line for a stick moved (MainUI's calibration, firmware
  1.1.1), starts the count again, and its log says each centre's spread.
  TrimUI's own calibration on the eMMC is not read (ZyperOS never touches
  the eMMC).

The host follows the profile worn (`stick_gains`, the R36S's and the Smart
Pro's), so shots and desk mode show what the handheld does.

**The row.** **Sticks** in a game's Controls tab and in MENU > System, after
Hotkeys, valued **Default** or **Calibrated**. A opens the calibration over
the panel it came from, as wide as it.

**The measure** (`src/stickcal.h`). The heading **Calibrate Sticks**, two
lines, and under them the handheld at its Controls tab pose beside the
gauge: a circle with the stick's dot and the outline it has reached.

1. **Let go of both sticks. / Hold still a moment.** Both sticks must rest:
   every read within 160 units of the others and within 600 of the middle
   for **rest-read** (600 ms), a ring filling round the circle. A stick held
   pushed is no rest.
2. **Spin the left stick all the way round. / Two or three slow turns.** Each
   of eight ways (45 degrees each) counts once the stick has been out that
   way twice past half the range, the second time adding under 2% to the
   first, and its furthest past 60% (the shortest side measured, 68%,
   passes; a gentle spin does not). The outline is one furthest point in each
   of 64 angles, from a fifth of the range out. A way that begins to count
   plays **move**, soft.
3. **Every way reached. / The right stick is next.** A ring fills for
   **hold-steady** (1 s); a reach 2% further starts it again, a way that
   stops counting stops it. Full, the left stick is done (**accept**), and
   the right one goes the same way, ending on **Saving in a moment.**
4. Both done: the reaches are kept, the gains written, **reward**, and Try It
   opens in the measure's place.

The reads are the reader's measure on every way (on the R36S gain 100: the
driver's clamp at full scale hid the true end at the board's 200). The rules
and the outline are on the scale a game had before, so the shape is what a
game reads today. The gain kept for a way is the one that meets full scale
(1800) at 98% of its reach: a push to the edge seldom comes back to the very
furthest point, so 2% of travel stays spare, as muOS's joycal keeps.

While the screen is up the sticks are read as they are (`plat_sticks_raw`):
the R36S's left stick moves no cursor. B cancels and gives back the eight
gains read before the measure, exactly (a learning way learning again). Any
other button plays **deny**.

**Skip Stick.** *(2026-12-12, after an R36S whose left stick broke: its spin
never ends, so the right stick could never be reached.)* **Y**, from a
stick's spin on (not in the rest, which has no stick yet), gives up the stick
being measured, and the keys at the foot say **Skip Stick**. Y is the one
face button free in the measure: B cancels, X is Reset where a calibration is
kept, A is OK and a press of it by mistake would give a stick up, and START
skips the whole of the tutorial; Y is where a screen's second action is
(11.4's keyboard, Try It's other gains), and it is named as the handheld
prints it, on every handheld that has the row. A skipped stick **keeps what
it had**: its calibration, or Default where it had none. Skipping the left
goes on to the right as usual; skipping the right (or the right's spin done
after the left's skip) ends the measure. What was measured is kept by itself
(the right's four reaches alone, or the left's), and the skipped stick's
reaches in the database and its gains in the reader are what they were (the
gains read before the measure are put back first, so the skipped stick does
not keep the measure's 100). Both skipped: nothing changes, as with B, and
no Try It. Try It after one skip shows the skipped stick as it is,
uncalibrated if it was. The shared rule is `stickcal_skip` and
`stickcal_finish` (`src/stickcal.h`); no handheld is named.

**Reset.** With a calibration kept, X is **Reset** in the keys. It asks first
(11.3's question, the cursor on Cancel): **Reset Sticks**, "Put back the
sticks as they came? Your calibration goes.", Reset in the warning color.
Reset deletes the kept reaches and puts back the reader's own. On the R36S,
the device tree's gains, read from the joypad's own node (`of_node`, its
`abs_*-tuning` values, 180 where one is missing, as the driver's default; an
inverted axis takes the other side's gain, as the driver does); on the Smart
Pro, every way learning its reach as it goes.

**Try It.** **Try It**, a stand-in game's strip with Zyper, whole, from his
side (my picks in the stick calibration Zyper lab, 2026-12-03: the mark's
flat shapes and six colors on cells of 2 of the R36S's pixels, each cell a
whole number of the panel's and on its grid; `src/stickhero.h`). Left and
right he stands under 12% of a push, walks under 90% and runs past it, and
his legs go only for a left or right share. Up and down use the same line:
under 90% his head follows the stick (**zyper-follow**) and no leg moves;
past it up he jumps 42 units (**zyper-hop**, **quick** on the ground before
the next, a 6% squash for **press** as he lands, his ear back, a shadow under
him that the jump makes smaller); past it down he lies down, his tail going,
and past it down with a left or right share of 12% or more he crawls the
share's way on his belly, 50 to 160 units a second by the share, each leg
reaching on past where lying puts it and back, a front leg with the hind
leg of the other side. One pose at a time: a thumb's full push down drifts
10 to 30% to a side, and until 2026-12-11 he lay down and ran at once on it
(his gait came from the push's length, his lying from its down share).
Under the strip, the stick's dot in a circle with the run line at 90% and a
mark at each of the four ways: a way's mark turns **accent-ink**, with the
measure's **move** for a way, the first time its own share passes 90% (a
full push between two ways lights neither). The fourth has him glad, once a
stick and a set of gains: the hop of 8.3, a pant (**zyper-pant**) and
**reward**. A jump has no sound. Beside the circle: "Calibrated: run past 90%.", the
stick's click glyph (L3 or R3) and the push in the **title** size ("Left
100%"), and what Zyper does at that push, one word for each thing: Still,
Walk and Run for a push left or right, Look Up and Look Down for one up or
down under 90%, Jump, Lie Down and Crawl past it (Run, Jump, Lie Down and
Crawl, the ones past the line, in **accent-ink**). A jump, lying down or a
crawl is said before his gait, his gait before his head; the word is the
hero's own
(`sh_hero.doing`), so it cannot say another thing than he does. The stick
pushed further is the one shown. Y puts the gains of before on the driver
(**Before**, "Before: run past 90%.") and Y again the calibration's, and the
ways are counted again each time, so a short side stays unlit on the gains
of before; A or B leaves, and the calibration is what stays.

**Zyper's secret.** *(2026-12-11.)* Nothing on the screen, in the guide or
in any string says it is there. A stick held past the run line down for
**hold-egg** (5 s) without a break, and Zyper falls asleep where he is: his
head goes down onto his paws over **zyper-doze** (out), his eyes shut at 60%
of it, and at its end he curls up in a ball, his tail tucked round him,
breathing slowly (**zyper-sleep**), his pixel z's going up (10.1) and a soft
**snore** as he breathes in, once a breath. A dip under the line starts the
count again; it counts the push, not the pose, so a crawl counts too. Let
go, he sleeps on, so the handheld can be put down to watch him: the push
that put him to sleep never wakes him, even drifting to a side, but any
other push does, a new one any way or that one turning another way. His
z's go in **exit**, and he stretches over **zyper-stretch**, each part on the
turn curve: into a play bow, his rump up on straight hind legs and his
chest down on his fore legs, bent at the elbow, forearms flat on the ground
before him, yawning (his eyes shut, his jaw dropped open);
then forward onto straight fore legs with his hind legs stretched out
behind him; then up. Then he does what the push says.

A stick held past the line up for **hold-egg**, jumping all the while, and
once he lands a cape unfurls from his shoulders (**move**, out) in the
accent you chose (3.5), its lining that a shade darker, toward his
outline; he stands in it for **hold-cape**, crouches for **press**, and flies
up and away toward the way he faces over **zyper-fly** (in) with a
**whoosh**, his fore legs ahead, his hind legs back and his cape streaming,
by whole cells, his shadow going as he rises. Held up, he stays away; once
the stick is let go, and away at least **hold-away**, he flies back in from
the other side, as if round the world, over **zyper-return** (out), with a
softer whoosh (60%), lands where he took off with the **press** squash, his
cape folds away in **exit**, and he pants once, proud.

Only Zyper changes. The word beside the circle stays the push's all the
while (Lie Down while he sleeps on a held Down, Still once it is let go,
Jump while Up is held), the four ways go on counting, A, B and Y do what
they always do, and the calibration is what it was: the hero
(`src/stickhero.h`) has no part in the gains, and the same pushes through
the real screen save the same gains with his secret as without it.

**The tutorial.** The sticks step (11.10) after Power, before the choices:
the same measure on the stage, the step's glyph the stick measured. Every
button press is a wrong one, and Zyper says to use the sticks, or, while it
waits for the rest, to let go of them; Y is no wrong press from a stick's
spin on but the same **Skip Stick** (above), its hint to the left of START's
**Skip** at the foot: the right stick is next, or with both skipped the step
ends at once with nothing kept, no reward and no "Saved" (`tour_sticks_skipped`).
START skips the whole tutorial, and a skip leaves the sticks as they were.

**Performance.** Nothing runs in a game: the gains are given once at the
launcher's start, and the reader applies them where it already scales each
reading (the R36S's driver in its poll, sppad in each frame it reads).

**Checks.** `check-stickcal` (the gain from a reach, the eight files written
only where a reach is kept, 100 for the measure, the device tree's gains with
its inverts from a stand-in folder, the measure's rules from scripted spins,
all through the R36S's reader as before the readers had a file each; and
the shared files naming no handheld, no reader and no device path),
`check-stickcal-skip` (Y in a stick's spin on the real screen and in the
tutorial's step: the left skipped and the right saved alone, a calibrated
left left as it was, both skipped keeping nothing; its unit side in
`check-stickcal` and `check-tour`),
`check-stickcal-sppad` (the Smart Pro's reader against sppad's own side on a
socket: each way kept, given and read back on the way it names, the measure,
a cancel, Try It, Reset, sppad not answering), `check-sppad` (the centre at
rest only, each way's gain, the measure's readings, the commands),
`check-platform-hooks` (each sticks file a build names answers
`plat_stick_gains`),
`check-stickhero` (Try It's hills keep their greens as they go by; Zyper's
head by a push under the line and no leg for it, a whole jump past it up in
**zyper-hop** and **quick** before the next, lying past it down and
crawling past it down with a share to a side, never lying and walking or
running at once, his walk
and run, each way counted once by its own share, glad once a stick and again
after the other gains, his word and what he does the same at every push of
a grid of them, and his drawing whole on its grid in every pose; the
rules before run beside these and are caught; his secret on the step's own
clock: asleep at **hold-egg** and not a step before, the count started again
by a dip, his eyes shut, curled up and snoring on time, asleep on when let
go or drifting, woken by any other push, the stretch's bow, yawn and hind
legs in their order in **zyper-stretch**, the cape after the landing, the
crouch, the take-off and the whoosh, away after **zyper-fly** and back only
once let go after **hold-away**, landing after **zyper-return**, his word the
push's throughout, and the same ways and glads with it as without; his z's,
their shapes, their lanes and their times; and every pose of it whole on
its grid), `check-tour` (the step only
where the sticks can be calibrated), and the i18n shots: the row in both
places, each stage of the measure, Try It in every push word and each of
Zyper's eight, his secret's six (asleep, the bow, the hind stretch, the
cape, flying off, coming back), Reset's question, and the tutorial step.

### 11.75 The cores Diatom maps ahead

*(moroboshi69 on the Discord, 2026-12-03: Diatom maps every core when it
starts, so turning systems off could free memory. My pick the same day: B,
and no map at all for a system with no games, kept very lean. B: only the cores of the systems on the home. And on #621: the
cores of the games on Recents and Favorites too, even when their system is
turned off.)*

**Why.** Diatom keeps a core open after its first game (dlopen once, never
dlclose), and until now it mapped every core in the card's folder ahead, so
a game's first start found its core warm. A card ships 36 cores; most cards
have games for a few systems, and a handheld with 1 GB gave the rest about
180 MB for nothing.

**Which cores** (`src/premap.h`). The launcher names them, from the home as
it is, in this order, each core once:

1. The cores of the games on Recents, then on Favorites, in their order:
   the ones a player starts next, mapped first. Each game's own core, else
   its system's, whether its system is on the home or turned off it: a
   system turned off keeps its games there (11.48), one press from a start.
2. Each system on the home, in the home's order: its core now (MENU > Core's
   pick, else systems.cfg's first that is on the card), then the games'
   own cores on that system (`core.<TAG>.<file>`, the Link Cable's
   Gambatte), for games still on its shelf.

A system is on the home when the card has games for it and MENU > Display >
Home Systems has not turned it off (`home.hidden`, 11.48, read as it is: an
installer that picks the systems writes the same word). No games, or turned
off: its core is not named, unless a game of it is on Recents or Favorites.
A Recents or Favorites shelf turned off itself has no games to give. A port,
a program run through a script (`run:`) and a shelf with no core are never
named.

**How it gets there.** One line on Diatom's socket, `PREMAP\tcores=a,b,c`
(stems: `fceumm` is `<cores>/fceumm_libretro.so`), at most 1 kB (the whole
card's 36 cores are 350 bytes). The launcher sends it at its first frame,
as PREMAP already was, and again from the home's loop when the list
changes (a scan after File Transfer, Home Systems, a core chosen in MENU >
Core, a game deleted) or when its Diatom is new (a restart for a language,
after a crash). A line Diatom is not there to take is sent at the next
pass, as the sound's route is; nothing is sent right before a game's RUN.

**What Diatom does with it.** Its premap thread waits on a condition (no
clock) for a list, maps each named core that is not open yet, and waits
again. A newer list takes the place of the one being mapped from its next
core on. A name with a path, a space or a leading dot is refused; a core
not in the folder is counted and skipped. Nothing is unmapped: a core a
later list leaves out stays open, as every core Diatom opened always has.
A PREMAP with no list maps nothing, and there is no five-second map of the
whole folder any more. Proto stays 14: the key is additive, and the
launcher and Diatom ship together.

**Games of a system not on the list.** Start as any core's first game did
before its premap: Diatom opens the core at the RUN (the dlopen the premap
would have paid), and it stays open for the next game. A system turned
on, or games copied for a new one, get their core mapped once the home is
back.

**Memory** (2026-12-03, measured in plastron-builder with the Pixel 2 SDK's
libraries and the 36 cores of the 1.1.1 vendor set, three runs each: Diatom's
own core.c premap in a process of its own, smaps_rollup before and after;
not on a handheld):

| Premap | Rss after | Private_Dirty | the cores' mappings (Rss) |
| --- | --- | --- | --- |
| main, every core in the folder | 185.8-189.8 MB | 113.5-117.6 MB | 138.2 MB |
| this, a card with games for all 36 cores | 185.5-187.7 MB | 113.1-115.3 MB | 138.2 MB |
| this, NES and Game Boy (fceumm, mgba) | 6.3-6.5 MB | 4.1 MB | 4.8-4.9 MB |
| this, no games | 1.4 MB | 0.1 MB | 0 |

The process held 1.0-1.1 MB before the premap. Pss equals Rss here (one
process). Diatom's own SDL, EGL and sound are not in these numbers and do
not change.

**Checks.** `check-premap-list` (the list: NES alone is fceumm; no games,
none; a system turned off leaves; the chosen core, not the default; games of
a new system add theirs; Recents and Favorites first, their systems on the
home or not; a game's own core; a shared core once; no port, `run:` or bad
name; a list past its room cut between names), Diatom's `check-premap` (only
the named cores open; a game of an unnamed core starts; a later list maps
what it adds, in the same Diatom; bad names refused; no core opened twice),
and `check-premap-home` (the real launcher in desk mode with Diatom's
desktop build: a NES-only card maps fceumm alone; Game Boy and Genesis games
copied on, a Game Boy game starts on its core opened at the RUN, and back on
the home the Genesis core is mapped in the same Diatom; a new Diatom is told
the list again; the Game Boy turned off maps no Game Boy core, but with its
Tetris a favorite it maps the Tetris's core, mgba, or gambatte when the game
has Gambatte of its own; the Game Boy on Gambatte maps gambatte, not mgba).
`check-core-room` still holds the whole card to DIATOM_MAX_RESIDENT: a
player can open every core in one session.

### 11.76 Left Stick as D-pad

*(On my R36S, 2026-12-03: PICO-8 worked, but nothing let the left stick
act as the d-pad, there or on the other systems made for a d-pad alone.
On by default is my call, over the rule that a new setting starts as
things were.)*

**What.** In a game of a system whose own controllers had a d-pad and no
stick, the handheld's left stick moves as the d-pad too, and the d-pad still
works. It is a row of that game's Controls tab (11.45), **Left Stick as
D-pad**, right under Applies To, **On** or **Off**, On from the start; A
switches it, as Left and Right do, heard as a ring. The row is there only for
a game of such a system on a handheld with a left stick (`lstick_offered`:
the R36S, the Smart Pro). The Pixel 2 and the Brick have no row, nor has a
game whose system keeps its stick. It is a game's choice, as Rumble is
(11.54): the value is for the scope Applies To shows, this game
(`lstick.<TAG>.<file>` in the library) or every game of its system
(`lstick.<TAG>`), in the accent-ink where that scope has a value of its own.
A game falls back to its system's, and a key never holds the value it falls
back to. A change reaches the paused game at once (`SETLSTICK
lstick=dpad|off`, added to Diatom's protocol as SETSTICK was); over your
PICO-8 it holds from the cart's next start, and the menu asks to start the
cart again as it does for new buttons. Reset Buttons leaves it as it is.
Rename and Delete Game move and remove a game's key with its file. The
shelf's Buttons page for a game is the same list, so the row is there too.

**Moved out of MENU > System (2026-12-04).** Until now the row was in MENU >
System under Sticks (under Hotkeys on the Smart Pro), one switch for the
whole handheld, kept in the handheld's database as `lstick.dpad`. After
playing with it on my R36S, I want it per game: a game's choice, in that
game's Controls tab, On by default everywhere. So MENU > System has no such
row now. A player who turned it Off there keeps it Off: no row writes
`lstick.dpad` now, but it is still what a system with no choice of its own
plays with (absent is On), as MENU's old every-system `shader` key stays the
base for a system with no shader of its own (11.50). A game or a system
turned On again in its Controls tab keeps an On of its own.

**Which systems.** `config/systems.cfg`'s `lstick|tag|dpad` lines, whose
comment gives the reasons: every system whose games were made for a pad or
joystick of four switches (the Atari 2600 to the Game Boy Advance, the
Nintendo DS, PICO-8, TIC-80), and Arcade and MAME, my choice when I
approved it: nearly every cabinet's joystick was four or eight switches, and
the few games with a wheel, a dial or a paddle still read the stick as that.
Not the systems with a stick of their own (the Atari 5200's and the
Vectrex's analog joysticks, the Saturn's 3D pad, the DualShock, the N64, the
Dreamcast, NAOMI, Atomiswave, the PSP), nor a core that reads the stick as
something else (PrBoom moves with it, freej2me's keypad, ScummVM's pointer).
`check-lstick` fails on a system in neither list.

**How it moves.** As the stick moves the launcher's lists
(`src/stickpad.h`): the launcher's dead middle out first (the R36S's 384 of
its 1800, where the kernel's flat is 32: `diatom_port_input_lstick`,
`RK_STICK_DEAD`; none more on the Smart Pro, whose pad program takes its own
out), held from half the way out, let go under a third. In eight ways, where
the lists take one axis: each axis holds while it is at least tan 22.5
degrees of the other, so each way is an eighth of the circle, and a way
already held keeps down to 80% of that line, the launcher's keep, so a push
on the line does not flutter. The distance from the middle is the measure,
so a diagonal is as far out as a straight push. Diatom ORs the stick's d-pad
into the pad it reads, so the map, turbo, SELECT's chords and the
held-at-start rule all see it as the d-pad (`diatom/src/stick.c`,
`stick_dpad_of`; RUN `lstick=dpad`). The core still reads the stick as its
left analog stick, which these cores read for nothing, or for a pointer
(fake08's mouse), the 2600's paddles, an arcade game's wheel or dial, or a
DS game's analog patch, both moving at once, which I found fine; Off
leaves those the stick alone.

**Your PICO-8.** Lexaloffle's PICO-8 is no Diatom game. It reads a
controller's left stick as its directions (its changelog: 0.1.4 fixed the
stick up and left, 0.1.11e mapped the d-pad buttons), and SDL hands it one
only where the mapping line names it. So with the setting on, the launcher
adds `leftx:a0,lefty:a1,` to both lines it writes for PICO-8.sh
(`src/p8pad.h`): the joypad's, where its left stick is ABS_X and ABS_Y,
SDL's first two axes, and the pad portkeys gives PICO-8 while it holds the
joypad for the hotkeys, which has those two axes on a handheld with a left
stick (`tools/pkvpad.h`) and is fed the joypad's stick in its range;
portkeys takes the joypad only with the stick at rest. How far the stick
goes before it is a direction is PICO-8's own line there, not ZyperOS's.
The setting is the cart's, as a Diatom game's is: the port menu's Controls
tab has the row, and PICO-8 reads the lines as it starts.

**Performance.** One read of two axes and a few multiplies per frame, in
the poll Diatom already runs; nothing where the setting is off or the
system keeps its stick.

**Checks.** `check-lstick` (every system decided, the RUN key on and off,
with and without a left stick, where the row is offered, a game's value over
its system's over the old `lstick.dpad`, an Off there carried over, Diatom's
rule held and let go at the launcher's places, PICO-8's lines), Diatom's
`check-stick` (the eight ways, the lines, no flutter) and `check-hotkeys`
(the stick moving the core's d-pad under `lstick=dpad` and not without it,
the core still reading the stick, SETLSTICK turning it on and off in a game
that runs), `check-menus` (the Controls tab's row under Applies To, On as it
ships, the accent-ink for a scope's own value, the lit keys, no row where it
is not offered, none in MENU), `check-lstick-tab` (the real launcher as the
R36S, the Smart Pro, the Pixel 2 and the Brick: the row in a Game Boy game's
Controls tab and none for the N64 or without a left stick, a step kept for
the game or its system and sent at once, an old System Off carried over,
none in MENU > System, and over your PICO-8 the row and the question to
start the cart again), `check-pkkeys` and `check-portkeys-flow` (the pad's
axes, the joypad's stick passed on), `check-pico8-keys` (PICO-8.sh takes the
lines with the stick; the launcher as the R36S writes it on each line, and
none with the setting Off or on the Pixel 2), `check-gamern` and
`check-gamedel` (a game's key moved and removed with it), and the i18n shots
of an NES game's Controls tab on the R36S and the Smart Pro, On and Off, in
every language.

### 11.77 A second card
*(XIN on the Discord, 2026-12-09: no option for a second card; my promise,
"I'll implement it on version 1.1.2". My picks in the second card lab,
2026-12-10: one library, folders as they are, the card in the details only,
grey when out, asked first, the home first, the system card's copy, saves
split, "Second Card".)*

On a handheld whose profile has two card slots (`plat_card_slots() > 1`: the
R36S's TF1 and TF2), the card ZyperOS starts from is the **System Card** and
the other the **Second Card** (12). plastron's cardslot alone finds, checks,
mounts and ejects the second (src/card2.h); the launcher reads its state file
and keeps nothing of the card but whether its games are used, by its
filesystem's serial (`card2.<serial>` in the device's database). On a handheld
with one slot nothing here is drawn, asked or read, and the same on one whose
system has no cardslot (its "has" line, as an R36S on a system older than its
ZyperOS folder): `card2_offered` says which, once. With two slots and no
second card since the start nothing changes either: no Card row, no mark.

**One library.** The second card's games join the shelves as one list with
the system card's, in each shelf's Sort By, with nothing to set
(src/card2lib.h, src/card2_shelf.h). Its tree is read as it is: its `roms`
or `Roms` folder in any case, else its top (ArkOS's second card); each
system's folder there by the shelves' own rule (src/folderpick.h), ZyperOS's
while it has games, else the EmulationStation folder with the most
(ROCKNIX's `gba`). Nothing is moved or renamed. A system with games on the
second card alone has its shelf on the home. MP4 and Downloads stay the
system card's.

**Its ports** join the Ports shelf as its other games do: the scripts at
the top of its Ports folder (`ports`, `Ports` or `ROMS/Ports`), each
started from its own card. PortMaster and the runtimes every port runs on
stay the system card's, so PortMaster's own script on the second card (one
another system left) is never listed. A port finds its folder beside its
script: PortMaster's control.txt takes `$directory`, which a port's script
names its folder by (`GAMEDIR="/$directory/ports/<folder>"`), from the
script's own path, the second card's games root for a port there and
`roms` (the system card's) for every other, as PortMaster's own control.txt
does on a system with ports on two cards; `$controlfolder` is the system
card's PortMaster for both (res/portmaster/control.txt). Delete Game and
Storage read a port's port.json and script on its own card, never through
a link or a FIFO there.

**The same game on both cards** (the same system, the same launch path under
each card's folder, in any case) shows once: the system card's copy, which is
never grey and whose saves, states, title and play time are the game's. The
second card's copy is kept apart for Storage's Games on Both Cards
(`card2_listing_both_each`).

**Where its files are.** Every place that acts on one game takes its card's
games root and its folder there (`game_roms_root`, `game_folder`): its start,
its details, Delete Game, Rename, its cover and video (in `.media` beside it,
on its card), its achievements, the screensaver. Saves stay flat in the
system card's `Saves/`; states keep today's key,
`.userdata/shared/.zyperos/<the folder the game is in>/`, so a game moved
between cards keeps them where the folder names match. Favorites and play
time are (tag, file), as ever, and a collection's `/Roms/<folder>/<file>`
finds the game on either card. The library's rows are the game's own
folder's and file's; the saved library is the system card's alone;
EmulationStation's index is a folder's under its own games root.

**No link, FIFO or node on it is followed.** The second card can be ext4
from another system, so it can hold a link that points at the system card or
at the system's own files, and a FIFO or a device node under a game's, a
cover's or a list's name. Every open (a read too), write, rename and delete
the launcher makes of a path on it goes through src/pathat.h from the card's
mount (src/card2io.h): each folder on the way opened from the one before
with no link followed, and only a plain file opened, without waiting on a
FIFO. Its listing lists no link, FIFO or node; Delete Game, Rename and a
cover or a video written through one are refused, with the system card as it
was; a game whose file, or a file its sheet names, is no plain file there is
not started ("couldn't start it"), checked before any way it starts (a core,
a script's or a port's request, Splore). A cover or a video fetched for a
second card's game comes to RAM and is copied onto it beside its place and
renamed over it (`card2io_place`), since curl writes by a path. The core
(Diatom) and the snap player (mp4d) open a game's files by their paths: the
launcher looks at each through src/pathat.h just before, and nothing on the
handheld writes the card in between. A handheld with one slot opens
everything as before.

**Details.** X gains a **Card** row after File and Discs (11.69): the card's
mark and "System Card" or "Second Card" in the value's colour
(`MENU_GLYPH_MARK`); while that card is out, its mark crossed and "Second
Card (out)". A fact the cursor never stops on; too long for its room (a long
language), the words slide after the mark and the label stays whole.

**Out of its slot.** cardslot's state leaving `mounted` (pulled, ejected,
lent to Flash Drive): the pop-up "Second card out" with the card-out mark,
and its games stay where they are, grey. In the List view a grey row is in
**text-dim**, its name at 62% of that (`GL_GREY_NAME`; on the fill, over
**on-accent**); its picture, in every view (covers, List, Grid, Video, the
groups), is greyscale at 75% of its light (`card2_grey_surface`,
`CARD2_GREY_LIGHT`), the same rule in both themes. A on one: **deny** and
"Put the second card back in TF2", the slot as the profile prints it
(`plat_slot2_name`), with the card-out mark; A's word on it is "Play (card
out)", and on the cover row A's hint, on a grey game alone, moves left as far
as the word needs to end at the page's margin. Its card back and mounted: "Second card back: its
games are in", the same games, read again (and joined again only if they
moved). The next start without it lists none of them.

**A game on it at a power-off** *(2026-12-12, my pick: an R36H powered off
by Auto Off in a game on TF2 started on the home)*: the start does not wait
for the card. Its home comes as ever, and when the card's games join
("Second card ready") the start goes back into the game, as it does into one
on the system card, if the player is still on the home where the start put
them; else the record waits for the next start. With the card not in, or
its games not used, the record waits too; with its games read and the game
not among them, the record is cleared.

**The repair Storage asks for** (cardslot's `repairing`): the card stays in
its slot, so its games go grey as when it is out but nothing is said; A on
one is refused with the deny sound alone, and the status corner has the
card's mark while it runs. Mounted again, the card is read again with
nothing said: its folders that could not be read (below) may be read now,
and the list of those left is the new read's.

**A damaged card** (an exFAT with "cluster marked as free" folders, which
the kernel refuses with EIO; cardslot's check is read only and mounts it as
it is): a folder the listing reads that the card cannot (`lib_read_fault`:
any error but the folder not there, not a folder, a link or memory) has no
games, is never taken for an empty folder, and does not stop the read of the
rest. The listing names those folders (`card2_listing.unread`, each one
under the games root, "" for the root itself), only the root and the
systems' folders it reads, never another folder of the card; Storage shows
them. When the card's games join, the pop-up says them on a line of its own
under its first: "2 folders on it cannot be read: gba, megadrive", three
names at most ("5 folders on it cannot be read, gba, megadrive, gbc among
them").

**A card put in while the handheld runs.** TF1 and TF2 share one supply
(vcc_sd), and the system card resets when a card touches the second slot
while the handheld runs (measured on an R36S V21: 5 times of 5 under load, 2
of 5 at rest; the kernel recovered each time). So the first pop-up after a
card went in while the handheld ran (the slot seen empty, cardslot's
`absent`, since the start) ends with a line of its own: "Next time, put it
in with the handheld off.", after the folders that cannot be read: under "9
games joined from the second card", "Not now: Storage can add it later" or
"Second card back: its games are in", and alone for a card whose games are
not used. Once each time a card goes in; never for a card in at the start
("Second card ready" never has it), nor after a repair.

**A card not seen before.** cardslot's `serial` with no answer yet: its games
are listed first, then a question over the home or a shelf, never over a
game: heading "A second card is in TF2" (`CQ_HEAD_SLOT2`), "256 GB · exFAT ·
1019 games in roms/. Add its games to the library?" (its size as Storage
heads a card, its format, its games, and their folder, or no folder when they
are at its top), **Not Now** at the left and **Add Its Games** at the right,
the cursor on Add Its Games (`CQ_START_RIGHT`: nothing is lost either way,
and Storage's Use for Games turns it over after). Add: "9 games joined from
the second card". Not Now, or B: "Not now: Storage can add it later". Asked
once for each card; MENU or POWER leave it unanswered, to be asked again.

**The start.** The home comes at its usual time with the system card's games:
nothing waits for cardslot. While cardslot reads or checks the card, or its
games are listed, the card's mark is in the status corner (11.12). When they
join: "Second card ready: 9 games joined"; a card used before and put in
later says "Second card back: its games are in". The listing runs on a thread
of its own; the join is one step on the shelf's pass, every shelf built again
from the games it already shows with nothing of the system card read again,
the cursor on its game. zyperos.log says "card2: N games read in M ms". Use
for Games turned off in Storage: its games leave; on, they join (Storage says
so itself). What stops the listing's use of the card is registered with
`card2_on_let_go` for Eject and Flash Drive.

**The pop-up pill** (src/ds/pop.h): a mark and one line in **meta**
**text**, in a pill of **surface** at 93% in its **edge**, lifted as
**elevation.focus-small**, eight grid steps high at the inset under the top
edge, centered, the mark 40 across in **text-soft**. A further fact (the
folders a damaged card cannot read, to put the card in with the handheld off
next time) is a line of its own under the first, three facts at most, the
pill a line taller for each. As wide as its longest line and at most the
standard panel (800), clear of the clock and the status corner; a fact
longer than that is two lines, balanced: never cut nor sliding. In over
**quick** on **out** sliding down 24, held **hold-short** for one line,
**hold-long** for two and **hold-line** more for each line after, out over
**fade-out**; a new line while it is up changes the words where it is. It
takes no press; the volume bar comes first where the two meet. Storage's
notices use it too.

Host shots: `ask-card2-ask` (and `-one`, `-top`, `-top-one`), `card2-pop-*`
(each pop-up; a long line wraps to two in the standard panel's width;
`-joined-unread`, `-back-unread-1` and `-ready-unread-some` with a damaged
card's folders; `-joined-put-in`, `-not-now-put-in`, `-back-unread-put-in`
and `-put-in` for a card put in while the handheld runs), `card2-grey` (the
cover row), `card2-grey-list`, `card2-grey-grid`, `card2-grey-video`,
`card2-info-second`, `card2-info-system`, `card2-info-out` and
`card2-corner`; the walk is `check-card2-walk`, the rules
`check-card2-library`.

### 11.78 Battery almost empty, over a port

*(My ask, 2026-12-11: a port keeps no save state, so what a player had not
saved in it was lost when the battery ran out and the port ended, with
nothing said before. Over a Diatom game nothing is lost that way: the
launcher saves the game and its state as it powers off.)*

**What.** Over any port (PortMaster's, OpenBOR, a standalone emulator) and
your PICO-8, the notice over a game (11.7), as "Getting hot" is over a port
(11.23): a slab of **surface** at 85%, **radius.panel**, at the bottom
center, "Battery almost empty" in **meta** **text-dim** over "Save your game
now." in **label** **text**, left-aligned beside a mark as tall as the two
lines, where an achievement's badge goes. The mark is the status corner's
battery (11.12), as wide as a badge, at the critical level off the charger:
its outline and the sliver of its fill in **warning**, as the start with a
battery too low draws it (11.24). Held **hold-save-now**, half again a
notice's four seconds, since it comes in the middle of play and asks for
something to be done. It takes no press, as no notice over a game does: in
play there is a key down at almost every moment, and a press that took it
down would take it down unread. No sound (9).

**When.** portkeys reads the battery every 5 s, with the readings the empty
battery is judged by (src/battempty.h), and says it at the first reading at
the critical level off the charger, `status_batt_level`'s 5% or under: the
level at which the corner's battery and your PICO-8's low-battery disc
blink. Once a crossing: a gauge that reads 5, 6, then 5 again says it once.
A reading on the charger lets it be said again at the next crossing, and
lets go of one not up yet. A program still starting has no display to show
it on, so it goes up as soon as the program's display has settled, and is
held its time from then. A heat notice or a screenshot's pop-up that comes
after it takes its place, as one notice over a port takes another's.

**The end is as before.** At 2% on two readings in a row, or under the
handheld's empty voltage on three, the port ends and the handheld turns off
as POWER does (11.24, src/battempty.h). A worn battery whose level reads high
and runs out by its voltage reaches that end with no notice first: the
voltage has no "almost empty" line yet.

**Where it shows.** On the handhelds whose display portkeys draws over: the
Pixel 2, the R36S and the BatleXP G350, on the cursor window the volume bar
uses (11.6). The TrimUI Brick and Smart Pro draw nothing over a port yet (their
framebuffer has no master to borrow), as they draw neither the bar nor
"Getting hot" there.

**Made where.** The launcher renders it in both themes as it hands over to
the port, beside the heat notice (`launch_port`; `src/portmenu.h`'s
`PORT_BATT_LIGHT` and `PORT_BATT_DARK`; `NOTICE_MARK_BATTERY`), and portkeys
scales it to the panel and shows it in the theme the bar would be in at
that minute (`batt_save_note`, `batt_save_up`). Host shot: `--popup
battsave`.

**Checks.** `check-portkeys-flow` (the real loop: said once at the first
critical reading over a port as over your PICO-8, the next pass at once to
put it up, before the empty battery's end; never on the charger, at 10% or
from no reading; once however the gauge wobbles over the line; again only
after the charger came and went),
`check-i18n-shots` (`popup-battsave` in every language on every handheld),
`check-strings` and `check-design`.

### 11.79 Updating the library

*(2026-12-06: a player copied thousands of games onto his card and the
start's read of it took 15 to 20 s with nothing on screen to say so; he
went into the menus thinking something had gone wrong, and back on the home
everything was there. Its place, its words and its timing are my choices
of 2026-12-11.)*

**What.** A start shows the saved library at once (`src/savedlib.h`) and
reads the card again on a thread of its own once the first frame's art is
in (`lib_read_step`, `lib_check`). While that read goes on, Zyper says
so in a pop-up on the home and the games shelf: the song pop-up's slab
(11.22) in its place, the top at y 96, with **"Updating the library"** in
**label** **text** under the games found so far in **meta** **text-dim**
("1240 games found", its digits tabular). Nothing waits for it: every press
works as before, a game starts, a menu opens; the pop-up is never drawn over
a menu, a game or MP4's screens, and comes in again when the shelf is back.

**One read for every reading of the card again.** MENU > a system > Rescan
Folder, closing File Transfer, and the files File Transfer brings in behind
the shelf read the card the same way, on the same thread, with the same
pop-up (`lib_read_again`): no "Scanning..." panel, no shelf frozen while it
reads. Rescan Folder closes its menu at once and the shelf works on. A read
asked for later forgets EmulationStation's lists first, so a `gamelist.xml`
copied on is read again, and builds every shelf again at its end whatever it
found, as Rescan Folder always did: MP4's albums and new covers are not in
what the read compares. One read at a time: one asked for while another
runs comes right after it, the pop-up staying up between them, its end
saying what they changed together.

**When.** A read the player asked for (Rescan Folder, closing File
Transfer) comes up at once, the answer to the press. A start's read, which
nobody asked for, shows nothing while it reads, however long it takes: on a
big card the read is long and, with nothing added, it is the same on every
start, so a pop-up for it said "Updating the library" and then "No new games"
each time. In over **quick** on **out**, sliding down 14 as it fades up, as
the song's; Zyper hops as it comes and breathes and blinks while it stays.

**The count.** On a read the player asked for, the games it has found so far, growing as it reads:
each folder's games are said one by one while its directory is read
(`lib_scan_listing_seen`), not only once the folder is done, so a folder of
thousands counts up on a card that reads slowly. It never goes back.

**At the end.** The shelves are built again, the place kept, and the
pop-up says what changed, a fact a line, where it was: the new games
("4307 new games"), or the games gone when none came, under the systems
that came ("4 new systems"), else the games gone beside new ones, else "On
the shelves now". A read the player asked for that found nothing new says "No new
games" under "The card is as the shelves show it"; a read nobody asked for
never does. A new and a gone game
are counted by their files against what the shelf showed, so a renamed one
is both. Held **hold-short** from the end, then out over **fade-out**; Zyper
hops again as it changes, with no second slide. A start's read, or one the
files File Transfer brought began, says nothing unless games came or went,
and then it comes in from nothing with only what changed; a read asked for
always says its end. A read that learns partway that something changed does
not come up then: only the end speaks. A read whose answer is nobody's (the shelves read again
meanwhile another way: System Order turned, a game deleted or renamed) goes
over **fade-out** with nothing said. A read begun while the last one's words
are up takes the slab where it is.

**The row makes room.** On Spotlight and Gallery, when the end lands on
the home, the row drawn last makes room: each system slides from where it
was drawn to its new place in **move** on **out**, and a system that came
rises 24 into its place from six tenths of its size as it fades up over the
same time; the focused system's name and count fade up in **quick**. The
Grid's own glide (11.1) moves its tiles. On a games shelf the shelf changes
in place, as before.

**One Zyper at a time.** The song's pop-up has the place while it is up;
Zyper's bubbles with news (11.70, System Update's, Downloads') wait while
the library's is up, as they wait for the song's. The thread that reads the
card hands the count to the frame through one atomic number; the shelves
are built on the frame's own thread, as before.

**What keeps its panel.** MP4's own Rescan Folder, which reads its music,
books and videos and not the games, and Home Systems, which builds the
shelves again from the saved library, keep their "Scanning..." panel.

**Checks.** `check-libpop`: the pop-up's life on the design's clocks and its
words, an asked read's, the count said while a directory is read, and five
starts of the launcher in desk mode, two on a card that reads slowly
(`tools/slowcard.c`, each directory entry 1 ms): nothing while the start's read goes on, a press moving the cursor
meanwhile, the end's words and SNES coming into the row; an unchanged card
that shows nothing; a game more that says only that; and MENU > Rescan
Folder with games copied on while it runs, the menu closing at once, no
"Scanning..." panel, the pop-up up at once and counting, the shelf working
meanwhile and the end's words. The i18n shots of each state in every
language.

### 11.80 Developer Tools

*(My design, 2026-12-11.)* Pages for debugging and growing
ZyperOS on the handheld itself, behind **MENU > About**'s last row,
**Developer Tools**, which is there only while Developer Mode is on (the
Developer Mode row says On; `src/sys_menu.h`, PM_DEVTOOLS). A player who
never unlocks Developer Mode sees no new row. The row's name is in the
language on, as About's other rows (`sysmenu.devtools`; *2026-12-12, in
English in every language before*); the pages' words are English only, as
the test kits' pages were: a tool for people who use SSH, kept out of
`res/strings` so translators never get it, its raw names (BTN_SOUTH, gpio3
PB6) raw (`src/devtools.h`).

**Its first screen** is a menu with tabs, as MENU is: five groups (Input,
Output, Hardware, System, Design), L1/R1 going round them, each group's
pages its rows with a line of what each holds as its value. A group with no
page yet has no tab. A opens a page.

**A page** is one panel as wide as a panel gets (`menu_most_w`), its
heading the page's name and the group's count beside it ("1 / 2", as
About's), L1/R1 going to the group's next page and round; B goes back to the
list, MENU closes everything. Under the heading: **a readout, then rows**,
on the R36S's 640 x 480 as on every 4:3 and square screen. On a wide
screen (the Smart Pro's 1368 x 768) the panel takes the canvas's width less
its margins (`menu_wide_w`, `g_menu_wide`) and the readout stands at the
left, the rows beside it (`dt_split`): the same parts, side by side. The rows
are 37-unit words six grid steps tall (**meta**, `DT_ROW_H`), the label
**text-soft** at the left, the value **text** at the right, the focus fill
under the row the cursor is on; the keys at the body's foot as every
screen's hints are (11.4). **Nothing is cut** (1's rule 8): a line wider
than its room slides back and forth in it, the menus' marquee
(**slide-hold**, **slide-end**, `ui_text_marquee`, through `dt_text` in
`src/devtools_screen.c`, which every page's lines are drawn by), and so does
the label of the row under the cursor, and a value on any row (the
handheld's own words, a device's name, to be read whole); the other rows'
labels are shortened as a menu's are. Only what does not fit moves, and the redraw
clock sleeps through its holds (*2026-12-12: Português's heading on Text
ran past the panel's edge on a Pixel 2*). Cheap values are read while the page is open,
twice a second (**dev-read**); a heavy read waits for A; nothing is read in
the background or once the page closes. Anything that changes the
handheld's state asks first with A (11.3's question); a page that only reads
says **Read Only**. **Y** saves a snapshot: the page's values as text and
its picture, side by side in the card's `Developer` folder
(`<page>-<yyyymmdd>-<hhmmss>.txt` and `.png`), the line "Saved Developer/..." on a
**raised** pill over the keys for **hold-long**, and the Screenshot's
shutter.

**Buttons and Input** (Input): the readout is the handheld itself, its 3D
model (`src/tourdevice.h`, the 3D Model page's and the tutorial's, its
picture kept while it holds still), facing as the tutorial's front does,
sized so every view it turns to stays whole in its box, turned and tilted
with every key's halo (measured with `td_bounds` once a model and a box;
*2026-12-12, on a Pixel 2: tilted to show a side, its top and bottom were
cut*).
**Nothing is read from the keys until the test starts**: before it the
model rests and the keys are the page's (*2026-12-12, on a Pixel 2: "only
start capturing when we click start test"*). During the test a key held
presses down on the model in **press** and lights in the accent, as the
tutorial's lit key does (the engine's `held`, on every handheld alike), the
d-pad by its arms; a stick's cap leans the way the stick is pushed, in its
well; and the model turns to show a key pressed that the front does not, as
the tutorial turns to a lesson's key (`td_view_for`): tilted back to the
Pixel 2's shoulders, round to the Brick's back ledge, to the side of a side
key, in **turn**, from wherever it is, to the keys held now or, with none,
the one let go last (POWER then VOL+ turns all the way to the volume keys,
not to the front between them), staying for **hold-spin** after the
let-go and turning back (*2026-12-12, on a Pixel 2: "use the 3d model of the device (and
animate it) to show the button pressed"*). A second line under the first
says where the sticks are, raw. A handheld with no model has the flat
picture of its controls instead (11.9's glyphs). Beside it the
rows: **Start Test**, the key codes the handheld sends, its sticks, what
MENU does, and how the last test ended. **A starts the test** (capture):
every key, both sticks, MENU, START, the shoulders, the volume keys and the
hotkey chords only light their picture, and the rows become what the
kernel sent, newest first: the button's glyph, its evdev code in decimal
as evtest writes it, and the value, 1 down, 0 up and 2 a repeat, with the
time since its down or last repeat, the codes in one column past the widest
glyph; the line under the picture and the rows names the last event the
log has ("BTN_EAST 305 · 1"), "Press any key" until there is one (the let-go
of the A that started it is none). Nothing navigates and nothing fires: MENU's chords and the battery's take nothing,
the volume keys move no level, and the sticks move no cursor. **Leaving:**
B held for **hold-test-end** (five seconds), a ring filling from the top
in **accent-ink** round B where B is on the model (`td_key_spot`), outside
the lit key's own ring (the stick gauge's wait ring, `ds_ring_fill`), and
the foot's hint "Hold to Stop" beside B; a short B is
tested as any key. Nothing pressed, held or pushed for **hold-test-idle**
(ten seconds from the last let-go) ends it too, and "Stops in N s" counts
its last five down at the rows' top right; a key held (a repeat being
timed) is a hand on the handheld, not idle. The test's end says in the log
what the model cost: a frame's copy of its kept picture and a frame that
drew it again, in ms ("devtools: button test model: ..."). POWER pressed shows and turns nothing off and locks
nothing; held for **hold-power** it turns the handheld off, the pill filling
as in Hold mode. MENU+START held still goes Home: tools/zyhome.c runs outside
the launcher as the way out of a screen that stops answering.

**GPIO** (Input): every line the handheld's device tree names
(`src/device/<id>_gpio.h`): its keys, its jack line, its charger line, its
motor and its lights. The readout is the filters, Left/Right going round
All, Keys, Power, Lights and Other, the one on underlined in
**accent-ink**, and **Read Only** at the right; the rows are
each line's pin, number and name, and its direction and state now as the
kernel says it (debugfs's gpio list, mounted read-only for the page where
it is not, as the kits' Hardware Check mounts it): **1 for active**, the
pin's level turned by its active-low (the kernel's ACTIVE LOW where it
writes one, the tree's where it writes none, as 4.9 does;
`devtools_gpio_active`), so a key held reads 1 on a line that goes low
for it (*2026-12-12, on a Pixel 2: "showing 0 when its actually active"*:
debugfs writes the pin, not the state). A line no driver holds
says "Unused". A shows a line's facts: active or not with the pin's own
level beside it, the tree's direction, active level,
pull and owner, the kernel's label for it now, and **Writes: Read Only**.
Nothing on the page writes a line.

**Hardware Check** (Output): the test kits' page (Y on About on the Brick
and the Smart Pro kits until now) for every handheld. Its rows: **Rumble**,
Left/Right choosing Low, Medium or Full (Rumble's own levels) and A buzzing
the motor once at it for 300 ms through Rumble's buzz (`plat_rumble_buzz`);
**Lights**, A walking them: each LED white alone for a second in the
kernel's order by number (`src/ledwalk.h`), a second A or leaving stopping
it and turning off what is lit, the lights' own power on first and back as
it was found after (`plat_lights_power`: the Brick's PD11). The readout is a
dot a light, the lit one in **accent-ink**. A handheld with no motor says
"No Motor"; one with no lights "None Found".

**Screen** (Output): the panel's pixels and turn, the canvas, the
backlight's step of its rungs, and the frame time the last pattern drew at.
Left/Right choose a pattern (color bars, a grey ramp, a checker of grid
cells, red, green, blue, white, black, a gradient, a tearing bar), drawn
small at the rows' right; A shows it on the whole screen, every frame:
Up/Down (and A) change it, Left/Right step the backlight through its rungs,
and a **raised** pill names the pattern, the step and the frame time for
**hold-short** after each. B leaves, the backlight back at its step: a test,
nothing kept.

**Sound** (Output): **Tone** (440 Hz, 1 kHz, a sweep from 40 Hz to 16 kHz,
noise) and **Side** (Left, Right, Both), Left/Right on each; where the sound
goes now, the volume, the boost's cells and how many speakers. A plays the
tone for 1.2 s at a quarter of full scale, through an output of its own on
the system's mixed device, at the volume set; two bars at the right, L and
R, rise with each side's level as it plays.

**Power and USB** (Hardware): the readout is one row of three figures in
**title**, each with its word under it in **text-soft**: the battery's
level and its state, its current now, In or Out, and its average over the
last 20 seconds; beside them, where the row has room (a wide screen's),
that current's last 20 seconds as a line in **accent-ink**. The row stands
over the rows on a wide screen too: it needs more width than a wide
screen's readout column has. *(2026-12-12, on a Pixel 2: "the top row should
have the percentage and mA, 20s in the same row".)* The battery is read as
the handheld reads it for its charging screen (`plat_charge_read`, each
device's own file), not by fixed names: its gauge's files where its driver
has them (the RK817's battery power_supply has `voltage_avg` and
`current_avg` and no `_now`, which this page read until 2026-12-12, so a
Pixel 2 and an R36S showed no current and no voltage), the current into the
battery positive, and the charger in as the board knows it (the R36S's DC
line, beside the RK817's input). **Charging** while current goes in or a
charger is in, **Full**, **Held at Limit**, else **Discharging**; where the
gauge's driver says otherwise, a row says what it says (an R36S on its DC
charger: the RK817's charger is off, "Not charging"). Where the device has
no such reading (a computer's shots), the battery power_supply's `_now`
files, else its `_avg`. The rows: the battery's
state, its voltage, its full charge and heat; every other supply the kernel has (each
`/sys/class/power_supply` entry: the USB charger, the R36S's DC line) with
its kind, its USB type and online or not; the port's role; its 5 V out
(the profile's `usb_5v` regulator, on or off); what is plugged in; and each
thermal zone the profile names. Up/Down scroll.

**Clocks** (Hardware): the CPU's clock large, its governor and its step of
its steps beside its name, the steps as a row of bars (the one on in
**accent-ink**, those under it a little), its last 15 seconds as a line;
then each clock the kernel scales (every devfreq device: the GPU's, the
memory's) the same way, smaller, and how often the CPU changed step. Read
twice a second; nothing is set.

**Memory and Card** (Hardware): RAM used of all as words, and a bar of it
with the cached part in **text-dim** after the used; the card, its size,
and its speed: A reads 64 MB from the start of its partition past the page
cache on a thread of its own, "Reading N%" as it goes, then "Read N MB/s"
(reading only: nothing is written to the card). The rows are the processes by the memory each holds, largest first,
Up/Down through them.

**Network** (System): two tiles side by side (stacked on a wide screen's
readout), each line in the tile's own room, sliding where it is longer:
**Cable · usb0** with its address and the computer's while it is a link
(a computer on the cable as the handheld tells it, `plat_usb_peer`, File
Transfer's truth, and usb0's carrier with the gadget configured: on a
Pixel 2 the gadget controller stays "configured" and usb0 keeps its
carrier and address after the cable comes out, *2026-12-12: "A Computer"
and both addresses with nothing plugged in*), else "Not connected" with
"Nothing plugged in", or "Not in use" with "The port is a
host" (*2026-12-12, on a Pixel 2: usb0's address showed with a Wi-Fi
adapter in, and after it came out*); and **Wi-Fi** with its network, its
signal in dBm and link speed ("-56 dBm · 72 Mbps", from the supplicant's
lines, which drew as a box where they broke) and address, or off. The rows: **USB
Port**, what the port is doing: **Host** with each device plugged into it
by its name and the interface it made ("802.11ac WLAN Adapter (Wi-Fi,
wlan0)"), or **Gadget** with what is at its far end ("Nothing Attached", "A
Computer", "A Charger"), or **Nothing Plugged In**: a host as usbrole
says (`/run/usbrole/state`, `plat_usb_power`), what is on the cable as the
handheld tells it (`plat_usb_peer`), the controllers' state only where it
cannot tell (`dt_usb_port`; *2026-12-12: a Wi-Fi adapter in a Pixel 2 read "usb gadget
not attached", true of the gadget and no word of the host*); the gadget
controller's own state under it while a computer is on the cable; the cable's address, the computer, the name
zyperos.local answers on, SSH and its sessions, whether there is a way out,
and **Internet**: A fetches zyperos.com once on a thread of its own and
says its time in ms or "No Answer".

**Logs** (System): four sources in a tab row, Left/Right round them:
**zyperos.log** (the logs folder's, as it grows), **dmesg** (the kernel's
log now), **Crashes** (the logs folder's crash reports, newest first; A
opens one, B closes it) and **Restart** (the last restart ZyperOS made,
`src/lastboot.h`). A log's lines fill the body, the newest at the bottom, a
line with "error" or "FAIL" in **warning**. A line longer than the body
goes on under itself, as many screen lines as it takes, at the line's own
indent and in its color: nothing is cut (*2026-12-12, on a Pixel 2: "when
line is too long, i see '...'"*). Up holds the log back a screen line at a
time, the lines that come staying under it (the more mark at the foot
says there is more), Down brings it on, and at the end it follows again;
no overlay counts them (*the "Held · N below" there until 2026-12-12 ran
over the source tabs*). A report that does not grow (the restart's
summary, its code first, and an open crash report) reads from its top
instead, Down reading on, a screen line at a time. **START saves the log
pack**, the one File Transfer's Download logs makes, in the card's
`Developer` folder beside the snapshots, and a line in **accent-ink** over
the keys says "Saved Developer/<name>".

**Design System** (Design): the tokens as this handheld draws them, in four
sections in a tab row: **Colors** (each role of the theme on, a swatch, its
hex and its contrast on **ground**), **Type** (each size in its own role's
font), **Motion** (each time; A runs a dot across a track in it, eased out)
and **Zyper**: a gallery of every Zyper the launcher has (10), on the
panel's surface, each drawn live as the place he is from draws him, with
that place under him in **text-soft**: his head in each pose the screens
give it (Menus, PIN Typed, Wrong PIN, New Song, Low Battery, Power Off,
Charging with his z's, Boot's pant, Tutorial's hello), Try It's hero in his
poses (standing, walking, running, jumping, crawling, dozing, curled up
asleep, waking, in his cape, flying), and the card's two pictures: the
loading loop's frames at their 12 a second and About's photo. A cell is no
narrower than 272 units, as many across as fit (three on a 4:3 screen,
four on the Smart Pro's), two rows in sight; his head 80 units at most
(the Pixel 2's finest cells, 10.1) with a hop's room in the gap over it;
the pictures fitted whole. Up/Down scroll a row at a time, the rows
gliding there in **move**, **out** (the grid's window of rows, 11.47), the
more marks over and under them; Y's snapshot lists each with every place
it is used (*2026-12-12, on a Pixel 2: "it is poorly designed, and i know
we have more zypers"*; four heads in a row before).

**Glyphs** (Design): every control of a handheld as its glyph draws (11.9),
large and pressed in the readout, and its word, cap and evdev code in the
rows; Left/Right go through the handhelds this build links, its own first.
A handheld's build links its own profile and those its image carries (the
R36S's the R36S Plus's, `src/profile.c`), so on a Pixel 2 the page shows the
Pixel 2's alone, by design; the host build links them all.

**3D Model** (Design): the Controls tab's handheld (`src/tourdevice.h`),
Left/Right turning it up to 60° each way, Up/Down tilting it back up to
30°, SELECT/START (or L2/R2) sizing it from half to one and a half; A lights
each key it has in turn, a second each, its name under it.

**Text** (Design): every string in `res/strings` in the language chosen
(Left/Right through every language), each cut to the row on purpose with
its number at the right, the one under the cursor sliding to its end, and
**Wide** in **warning** where it is wider than a menu row's room in the
menu's type: the words a screen may cut. Its heading (the language, the
count, the wide ones) slides where the language's name makes it wider than
the page. A shows the wide ones alone, or all again; Y's snapshot has each
wide one whole.

**Checks.** `check-devtools` (the test on a clock moved by hand: every key
of every handheld, chords and repeats, B's five seconds and a short B, the
ten seconds' idle and none under a key held; no chord under it; the groups and pages; a write only
with its question, a test only in Output; every GPIO table against its
pins; debugfs's list as 7.1 and 4.9 write it; cpufreq's, devfreq's,
meminfo's and a process's text; WCAG's contrast; and nothing in the code
writes but the snapshot, the log pack and the lights' walk),
`check-devtools-shots`
(the list and each page in its states on every handheld in both themes,
nothing cut, the readout beside the rows on a wide screen alone, and
About's row there only with Developer Mode on), `check-menus` (the row last
in About, only with Developer Mode on), `check-kitwalk` (the lights' walk).

### 11.81 Swap in memory

*(2026-12-12: big ports ran out of memory on the 1 GB handhelds, and ports
that set up a zram swap of their own found no zram in the kernel. My pick
the same day: a compressed swap in memory, on by default, on every
handheld.)*

**What.** At every start, zram's `/dev/zram0` is the swap: compressed in
memory with LZ4, half the RAM, priority 100. Plastron's `/etc/init.d/zram`
(its `package/zyperos/zyperos-zram`) sets it up, from the inittab, right
after ZyperOS's start. The kernels have it built in: zram with zsmalloc and
LZ4 on the RK3326 handhelds' Linux 7.1 (`board/px2/linux-px2.config`, which
the R36S's and the G350's build on) and in QEMU's, and swap with zram and
the crypto API's LZ4 on the A133's 4.9 (the Brick's kernel patch 0063, the
Smart Pro's 0011; the Brick Pro runs the Brick's).

**The numbers.**

- **Half of MemTotal**: 487 MB on the A133 handhelds (MemTotal 998272 kB),
  about 492 MB on the RK3326 ones with 1 GB, 241 MB on an R36S with 512 MB.
  The kernel's `zram.rst` expects 2:1, so a full zram takes about a quarter
  of the RAM and the rest stays pages in use; half is systemd's
  zram-generator's default too, and the size ports ask for themselves (300
  to 512 MB).
- **vm.swappiness 180** (the kernel's `sysctl/vm.rst`): the relative cost of
  swapping against reading files again, 0 to 200, and for an in-memory swap
  "values beyond 100 can be considered": swap X times faster than the files
  gives 200 * X / (X + 1). A page back from zram is one LZ4 decompression in
  RAM; a file page back is a read from the card, from the root a 256 KB
  squashfs block read and decompressed. At nine times faster, a low bound,
  180. The A133's 4.9 takes 0 to 100 (the range went to 200 in 5.8), so 100
  there, swap and files of equal cost (`board/brick`'s `/etc/default/zram`).
- **vm.page-cluster 0**: a swap-in reads the page it needs alone. The same
  document: lower values "mean lower latencies for initial faults";
  readahead pays off on a disk's seek, and zram has none, only one
  decompression a page.
- **Priority 100**, as zram-generator gives its zram: above any swap a port
  may add on the card (one with no priority of its own gets a negative one
  from the kernel), so zram is used first.

**No frames lost.** While memory is not full, zram costs nothing: it holds
no page until the kernel has to reclaim one, and takes its 0.1% of its size
when empty (about 0.5 MB). A game that fits in memory runs exactly as
without it. Under pressure, compressing costs CPU: the kernel compresses its
least used pages (the launcher's while a game runs, a port's idle data)
where it would otherwise drop pages it must read from the card again, or
kill the port. In QEMU's 1 GB, one program filling 1050 MB (half of each
page random, about 2:1 for LZ4) was killed without it, and finished with it
in 1.3 s.

**The start.** Never on the first frame's way: init runs it after ZyperOS's
start has put the launcher in the background, with a few writes to `/sys`
and BusyBox's own `mkswap` and `swapon` (BusyBox has `swapon -p` for it),
which read nothing from the card the start had not read: util-linux's, in
`/sbin` for the ports, would read libblkid and libmount. Measured in QEMU
(2026-12-12, 30 starts each way, alternated, the same card and root): the
first frame at a median 317 ms without it and 311.5 ms with it, no
difference past the noise (permutation p = 0.43); the script itself takes
1.4 ms (median) from ZyperOS's start to its line in the kernel's log. Not
measured on a handheld yet.

**Ports that set up their own.** Most of PortMaster's port scripts that set
up zram do it only on the systems they name, never ZyperOS. One that checks
first (no swap in `/proc/swaps` and zram0's disksize 0, as Deponia's) finds
it taken and runs on it. One that makes its own size (`swapoff`, `reset`, a
size, `mkswap`, `swapon`) does so: nothing in ZyperOS holds zram0 or
watches it, and when the port ends it puts its own settings back or turns
the swap off until the next start. In QEMU, a port's own 512 MB set up over
it and ours put back as such a script does both worked, the size and LZ4
back, the priority then the kernel's own (-1). A port's own `modprobe zram` finds it
built in on the RK3326 handhelds (`modules.builtin`, which BusyBox's
modprobe takes as loaded), and `/dev/zram0` is there on every handheld,
which is what ports look for first.

**In the logs.** The kernel's log says the swap at every start (`zram:
/dev/zram0 is the swap: 487 MB (half of MemTotal), lz4, priority 100;
swappiness 100, page-cluster 0`, or why there is none), so it is in
zyperos.log and in Download logs' `kernel.log`; `about.txt`'s Hardware
lines have **Memory**: the RAM, what is available, and each swap, zram's
with the RAM its pages take (`src/hwreport.c`, `hw_memory_from`).

**Checks.** `check-zram` (each handheld's kernel config, each image's start,
and the script on stand-in files), `check-hwreport` (the Memory line),
`check-kernel-config` (the Pixel 2's config made from its fragment).

### 11.82 The FN switch

The TrimUI handhelds have a switch with two positions: the Brick's and the
Brick Pro's on the side, the Smart Pro's on the bottom edge, all PH19
(gpio243). Until 1.1.2 it muted the Brick and did nothing on the Smart Pro.
Now **FN Switch**, a row of MENU's System tab under Sticks and over Power
Button, with the handheld's own controls, gives it one job (my call,
2026-12-12, from players' ideas on the Discord: the switch for fast
forward, Night Mode, the lights, Wi-Fi). Only on a handheld whose profile
has the switch (`fn_switch`); none elsewhere, and no word of one.

| Job | While the switch is on | Offered |
|---|---|---|
| **Mute** | every output silent, headphones too; the corner's crossed speaker and the volume bar's Muted (11.6, 11.12) | every handheld with the switch |
| **Fast Forward** | a game at Fast Forward's speed (the Hotkeys list's, 11.61); 1x again as it goes off; the hotkeys still step it between | every one |
| **Night Mode** | Night Mode on (11.42), whatever its own row says, at its own warmth; off, as that row says | a display with a table |
| **Lights Off** | the LED lights dark, but MENU's previews and L2+R2 (11.27) | handhelds with lights |
| **Wi-Fi Off** | the radio off; back on as it goes off, if Wi-Fi was on | handhelds with Wi-Fi |
| **Nothing** | nothing | every one |

**Its value is the job; A opens the list**, a note under each job saying
what it does, as every option row with more than two choices (11.3); Left
and Right step the jobs round. A job chosen with the switch on lets go of
the old job and takes the new one at once, never two at once (Lights Off to
Night Mode: the lights come back, then the screen warms). No preview: what
the job does shows when the switch is flipped.

**On a new card** the job is the one the switch had: Mute on the Brick and
the Brick Pro (the profile's `fn_switch_job`), Nothing on the Smart Pro,
whose switch ZyperOS read for nothing before. Which way is on: the Brick's
switch down (it reads 1), the way that muted; the Smart Pro's, the way that
reads 1, taken as the Brick's and not yet seen on a unit.

**When it acts.** At the start and at each flip: the switch is read where
the mute switch always was, once a frame on every screen and every 100 ms
while a game runs. The first reading acts as a flip to where the switch is,
so what was left before the start is put right (the lights dark after a
port the switch was flipped off over). Fast Forward and Night Mode reach a
running game by Diatom's `SETFFWD` and `SETSCREEN` (the screen's colors read
again); a game starts at 1x and is told at once if the switch holds Fast
Forward. Wi-Fi Off at the start: `launch.sh` brings no Wi-Fi up while the
switch holds it off (its `boot.env` says the job), so the radio never comes
up just to go down. Over a port the launcher is not running: Mute still cuts
the port's sound (portkeys reads the job as it starts), and the other jobs
keep what they were as the port started until the launcher is back, which
reads the switch again. TrimUI's own system does the same: a program reads
the pin and runs the action the player picked for it at each change.

**One place decides.** `src/fnswitch.h`: the handheld's file reads the
position (`plat_fn_switch`) and keeps its codec's mute (`plat_mute_poll`, on
`fns_mute_held`); what the switch means is shared code, so a new handheld
with a switch gives its reading and the profile's two fields. The setting is
`fnswitch` in the device's database (`mute`, `ffwd`, `night`, `lightsoff`,
`wifioff`, `nothing`). The log says `fnswitch: the switch on, night held` at
the start and at each flip or change.

**Checks.** `check-fnswitch` (the words, the jobs a handheld is offered,
their names and notes in every language, each step of the switch),
`check-menus` (the row's place and value), `check-fnswitch-walk` (in the real
launcher, with a switch and without one: the keys act on the rows drawn, A on
Storage opens Storage), `check-mute` (the switch on Mute
mutes, on another job and on the Smart Pro's own it does not), `check-gauge`
(dark), `check-nightmode` (Night Mode shown On while held, kept as chosen),
`check-db` (`boot.env`'s FNSWITCH and `launch.sh` reading it),
`check-devices` (each handheld's switch and job), and the i18n shots'
`menu-fnswitch` and its lists.

### 11.83 Sync

*(My picks, 2026-12-12.)* Saves, states and the settings a
player chooses, the same on their handhelds, their phone and their
computer, on **Syncthing** (peer to peer, TLS from end to end, no server and
no account), behind ZyperOS's own screens: a player never sees a device ID
but on Pair From Away, and never a folder's path. Off until the player turns
it on; a card that never opens it changes nothing and starts nothing. Only
where the image has Syncthing (plastron's `syncthing` package: every
released image whose handheld has a way to a network, and the handhelds
those images carry; not the G350's, which has none yet; `check-sync` fails
on an image that should have it and has not). The engine is
`src/syncd.c`, the screens `src/sync_screen.c`.

**Where.** MENU > Connections > Sync, under Wi-Fi File Transfer: both move
the card's files to other devices. Its value is the state, never "On": Off,
Starting... while Syncthing comes up, Could not start when it ended or
refused before it answered, Synced 2 min ago, Syncing 40%, Not finished,
Not synced yet, Battery low, Cooling down, Needs Wi-Fi. With no radio and no other network (an R36S with
no adapter) the row stays, dead, saying Needs Wi-Fi, and A says what it
needs: a Wi-Fi adapter, or a phone's USB tethering (any network will do).
A percentage is said only while Syncthing runs and files move: a stop (no
network, the battery, the heat, a game) says its own words and forgets
what moved, and a device whose list of a folder is not in, or that does
not share it, is never counted, since Syncthing counts every file of it as
needed (2026-12-12: Syncing 0% for good, on a Pixel 2 whose Bios folder a
device had not taken).

**The page.** Sync (On, Off: Left, Right and A turn it over), Status (the
row's words), Devices (one name, or how many), What Syncs (how many of
nine are on), then its notes: saves go as a game ends, the newest come
before one starts, never while a game runs. No Sync Now: Syncthing watches
the folders and looks at them again by itself, and a game's end asks for
its folders at once (2026-12-12: a Sync Now row said Scanning whenever any
folder was, which read as stuck).

**Nothing waits on Syncthing.** Every request to Syncthing, its stop and
the card's work that comes with them run on Sync's own thread; a screen
leaves it the job and goes on, its keys live, B leaving as ever, and says
what it waits for in the words above or with the dots going round (11.72's
panel). Turning Sync on is Starting... on the row until Syncthing answers;
a device taken out is Removing... on its row. Sync's folders go to
Syncthing as one change of its config, however many: Syncthing saves its
whole config to the card at every change, and a change a folder made the
handheld wait a save per folder, twenty and more on a card with saves of
many systems (2026-12-12: about 7 s on a Pixel 2, the launcher frozen).

**Devices.** Each device by its name; connected, what Syncthing says is
left between the two (Scanning..., 3 files to send, 2 files to get, or Up
to date), or when this one last saw it (Synced 9 min ago), or for a
handheld a computer introduced (below) that this one has not met yet,
Through and the computer's name. Once every connected device is up to date
and nothing is left here, the row and Status say Synced just now, never
Not synced yet. A on one asks first (Stop Syncing: its saves stay on both;
Removing... until Syncthing has it). Then Add a Handheld and Add a Phone or
Computer.

**Add a Handheld** (my pick: Compare a Code). The handhelds with Sync on
answer on this Wi-Fi (the launchers' own datagram, Looking for handhelds
and the dots meanwhile); A on one asks it. Both show the same six digits,
made from the two device IDs alone (`src/syncpair.h`), in **title**
**accent-ink**, tabular, on the Link Cable's panel (11.72): this one "Both
handhelds show this code. Is it the same on Brick 0C11?", the other one
over its home "Pixel 2 7F2A wants to sync with this one." A on each (Same:
Pair) pairs them: "Waiting for Brick 0C11" with the dots until the other
one's Syncthing shares the folders back, then "Paired with Brick 0C11" and
**reward**. B on either says no, "Not paired." on both. The other one asks
only once its own Syncthing has seen this one ask under its ID, proved by
TLS; until both say yes, no folder is shared.

**Add a Phone or Computer** (2026-12-12: a list to pick from, not a QR
code; Syncthing's own page cannot read one). A MENU page: the devices
running Syncthing this one finds, each by its name (one asking to connect
already says it) or else the address it was heard at, its value the first
seven of its ID, as Syncthing's page starts it; the ones heard on this
Wi-Fi (Syncthing's local discovery) and the ones asking to connect, never
a handheld with Sync on (Add a Handheld finds those), this one, or one it
syncs with already. In the order first found, so a row stays where it was
and the cursor stays on the same device as the list changes; the list
wraps round, a long name slides. Under them Pair From Away, then the note:
Looking for Syncthing (it keeps looking), Starting... while Syncthing comes
up, or Connect to Wi-Fi first. A on a device adds it to Syncthing and
nothing more (one asking already is accepted so): no folder, not trusted,
since a device on the Wi-Fi can tell any name, a computer's too. Then the
Link Cable's panel says what to do there: "Accept Pixel 2 A3F6 there", "Its
ID starts with MFZWI3D.", and the one step that takes every folder of this
handheld at once, now and later, in Syncthing's own words: Add Device or
Edit, then Sharing, tick Auto Accept, and Save; the dots go round. Once it
connects, "Connected to Den PC" and its ID's first two groups to check on
its page ("Check its ID there (Actions > Show ID): it starts with
AIR6LPZ-7K4PTTV."); A (Same: Pair) trusts it, shares the folders with it and
makes it the handhelds' introducer, the dots going round until it takes
them; "Linked with Den PC" and **reward** once it shares a folder back. The
page left before that (B, MENU) takes it out again, nothing trusted. Pair
From Away's ask shows the asking device's ID the same way. **Pair From
Away** stays for a phone's camera on another network: this handheld's
device ID as a QR code on Beard's surface (11.16's tile), and X again as
text in two lines, which a phone or computer adds with Add Remote Device;
it asks here once it reaches this one over global discovery or a relay
(Accept, "Adding Den PC" with the dots, then Linked). A computer or phone
is the handhelds' introducer: every other handheld it syncs the folders
with is added here too, by name, and taken out here when it is taken out
there.

**What Syncs.** A switch a group, each handheld its own: Saves, States,
Favorites and Play Time, Theme and Look, Sounds and Music, Language and
Clock, Game Options and Cheats, BIOS, on as Sync starts; Wi-Fi and Accounts off.
Game Options and Cheats: the cheats (the Cheats folder, and which are on)
go everywhere, the downloaded ones too, while the downloads' index of
libretro's daily list stays each handheld's own (`src/cheatsdl.h`): in
Cheats, two handhelds' indexes of two days' lists overwrote each other and
each rewrote the other's cheat files, so Sync never settled (2026-12-12); the cores' options and the core a system or a game plays on
only between handhelds of the same model, since each model's profile tunes
the cores' defaults and a core picked on one may not be on another (each
settings file names its model; one that names none gives no core option).
Its note says so: "Game options: same model only." (2026-12-12, my pick).
The page's two notes stay in view under its switches, which scroll above
them.
Never: the display and the panel, the sticks' calibration, LED Lights,
brightness and volume, hotkeys and button maps, shaders, the battery, USB,
Bluetooth (`src/syncgroups.h` names each setting a group has).

**BIOS** (2026-12-12, my pick: build both). The card's Bios/ folder, so a
resume made on one handheld loads on the other: DSperate refuses a state
made with another BIOS (a Mario Kart DS resume from an R36S with no dumps,
on a Pixel 2 with them, started from the game's own save with nothing
said). Four rules (`src/syncbios.h`): a file only one handheld has goes to
the others; of two of one name, one a size a good copy is (its firmware
line in `config/systems.cfg`, as the launcher judges it before a start, never a
checksum) and one not, the good one, everywhere, and a file of a wrong size
is never sent; of two good ones with other bytes, the one Sync already
shares stays and the other goes to the older copies, never a conflict copy
beside it (firmware.bin is each DS console's own, its owner's name and
language); a file deleted on one handheld stays on the others (Syncthing's
ignoreDelete). Syncthing alone keeps the newer of two by its time: a
handheld joining with its own firmware.bin took the name on every one
(measured, Syncthing 2.2.0, two on one loopback). So as Bios/ first goes to
Syncthing every file of it is held from Syncthing's first look, until
another device's list of the folder is in; then each is sent, or set aside
for the shared one, by its size and its bytes (Syncthing's blocksHash). Sync
scans the folder itself, its ignore lines right first, and looks at it
again as the library is read, as a game ends and as a file comes in.

**A resume made with other BIOS files.** A DS game whose auto state was
made with another BIOS than the one this card gives DSperate (its dumps,
or DSperate's free BIOS with none) starts from its own save, and says so
over the game for 4 s, as 11.7's notice in its alert's place: "Made on R36S
1A2B with other BIOS files" in **meta** **text-dim** when Sync knows the
device that made it (Syncthing's record), "Resume made with other BIOS
files" when not, over "Started from the game's save" in **label** **text**
(`src/dsbios.h`: the hash DSperate keeps in the state against the card's).

**When** (my pick: Game End and Start). Never in a game: as a game starts
Syncthing is stopped (SIGSTOP), so it costs no frame; as it ends it goes
on and that game's folders are scanned at once. Before a start, a newer
save or state of the game on a device this one reaches comes first: the
loading picture (11.73) says "Getting your newer save from Brick 0C11", its
bar filling, or "Waiting for Wi-Fi" while the Wi-Fi joins after a wake, and
B Play Without It under the line; "Checking Pixel 2 3B90 for a newer
save" while a device that just connected has not said yet what it has of
the game's folders; "Getting BIOS files from Brick 0C11" while a BIOS file
the game's system reads is on its way. A long device name slides on the line. On the home it
waits, stopped, off the charger under 20% and while Getting hot shows.

**Two saves of one game** (my pick: Ask at the Start). Two Saves: both,
newer first, each as where it was made ("Pixel 2 7F2A") and how long that
device played the game ("1 h 5 min"); A plays the one picked, B leaves the
game unstarted. A version is the game's battery save and its auto state
(and its picture) together: two auto states alone are asked too, and the
pick puts that device's state where Continue reads it, so the game goes on
from where it was played there (2026-12-12: a pick took the save only, and
Continue started a race from the title). Every other copy goes to the
older copies; no conflict copy stays in a shared folder. A name gone since
the question moves nothing.
The other is kept with the older copies, 30 days.

**A game spelled in two cases** (2026-12-12, my pick: one name for both). A
save, a state and a game's cheats follow the game's file name, and two
cards may spell one game two ways ("Sonic the Hedgehog", "Sonic The
Hedgehog"). exFAT takes the two for one name, so neither card could take
the other's, and both stayed at Syncing 99% for good. Sync makes them one
name as Syncthing reports the clash: the newer spelling in Syncthing's
index (a tie, the first in byte order), the same rule on every handheld;
the one whose spelling it is not renames its file or folder to it, and the
other spelling goes to a computer's older copies. A file replaced on the
card keeps the name the card has (the launcher's writes and Diatom's), so a
save written under the game's own spelling does not rename it back
(`src/synccase.h`).

**Free space.** Syncthing keeps 1% of the card free by default, for its
database and every folder: 1.2 GB of a 118 GB card. A full game card has
less (2026-12-12: a Pixel 2's had 720 MB), and then Syncthing scanned no
folder at all and every one stayed empty on the other devices. Sync keeps
64 MB free instead (SYNCFOLDERS_MIN_FREE_MB: its database, a few MB, and the
largest state a core makes coming in, with margin), set at every start, so
a config made before changes too. Under that, the row and Status say Card
almost full, and A on Status says "Only 12 MB free. Sync needs 64 MB." (the
page's notes are under its rows, out of view on a 4:3 screen); a folder
Syncthing will not sync for another reason says Folder error, and A on
Status says where its log is. Never Not synced yet while a folder is in
error.

**History** (my pick: Thinning Out, 30 Days). Every folder keeps older
copies in Syncthing's Staggered versioning, 30 days (`.stversions`), since a
delete or a change on one device is one on every one.

**The top bar** (my pick: And After a Cut, 11.12). Two arrows round a
circle, 24 wide, right of File Transfer's: while files move in
**text-soft** in File Transfer's ring swept in **accent-ink**; after a sync
cut short (the Wi-Fi lost, the other one gone) in **warning** with no ring,
until it finishes. Never in a game.

**The folders other devices see** (my pick: A Folder per System). A
system's saves in `Saves/<its Roms folder>` ("Game Boy Advance"): as Sync
starts syncing saves, each game's save the card has in `Saves/` is copied
into its system's folder (a game kept in a folder of its Roms folder too)
and stays where it was, nothing of the player's is moved; Diatom writes that game's save there from then on (RUN's `saves=`). The folders a
core keeps of its own in `Saves/` as they are (PSP's SAVEDATA is in
`Saves/PSP`). One folder of states, "ZyperOS States" (the card's
`.zyperos`, a folder a system, without the library or the undo slot), with
"ZyperOS Cores.txt": a state loads only in its core.

**Delete Game** (my pick: Only the Game). With Sync on its question says
the saves and states stay, for the other devices, and they do.

**Motion and sound.** The pages are the Link Cable's panel and MENU's
pages, opening and closing as every panel (8.2); the dots step every 300
ms. Wood's sounds: **accept** on A, **back** on B, **deny** on what cannot
be done, **reward** as two devices pair or link.

**Checks.** `check-sync`: the code, when Syncthing runs and what is said,
the BIOS group's rules (Bios/ held as it first goes to Syncthing, then
decided; with a stand-in Syncthing too),
Favorites and Play Time and the settings between two handhelds, the
folders, two saves of one game, who the folders are shared with, the
datagrams, and the REST paths; with a stand-in Syncthing that takes a
second a config change, no call and no pass holding the launcher's thread
half of that, the folders in one change, Starting and Could not start,
Add a Phone or Computer's list as it changes, a pick, Stop Syncing and Sync
Now. `check-gamedel`: a save in its system's
folder goes with the game, and with Sync on only the game goes.
`check-confirm`: Stop Syncing and Delete Game's Sync question.
`check-dsbios`: a DS state's BIOS read back from Diatom's file against the
card's, and mk/dsperate-bios-check.sh the same against a built core. The i18n
shots `sync-*`, `sync-row-*` and the two questions in every language.
