package com.zyperos.installer.core;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;

/**
 * What both installers know of the handhelds, from installer-data.json in the app's assets:
 * tools/installer-data.py writes it from the repository's own sources (config/handhelds, each
 * profile, the desktop installer's tables), and `make check-installer-data` and the desktop's
 * cargo tests hold it to them. Nothing here names a handheld: a new one in that file is a new one
 * here.
 */
public final class InstallerData {
    /** One handheld */
    public static final class Handheld {
        /** Its id, as ZyperOS names it: the release's ZyperOS-v(version)-(id).img.xz */
        public final String id;
        /** Its name, as its profile says it */
        public final String name;
        /** Its boot partition's FAT label, which says a card or an image is its */
        public final String bootLabel;
        /** A release carries its image (config/devices) */
        public final boolean released;
        /** Its images list closed files its card needs (ClosedLists), which the app fetches */
        public final boolean closed;
        /** Where an update of its card starts, in bytes: its boot loader */
        public final long updateSkip;
        /** It has boards to pick (the R36S) */
        public final boolean boards;
        /**
         * The handheld whose card image carries it, with a line naming it on the card (the Brick
         * Pro, on the Brick's image), or "" for one with an image of its own
         */
        public final String carriedBy;
        /**
         * Its board on the image that carries it, where that image's boards are picked (the
         * RGB20S's row on the R36S's): its card gets that board's lines, not a line naming it.
         * Null for the rest
         */
        public final String board;

        Handheld(Map<String, Object> o) {
            id = Json.str(o, "id");
            name = Json.str(o, "name");
            bootLabel = Json.str(o, "boot_label");
            released = Json.bool(o, "released");
            closed = Json.bool(o, "closed");
            updateSkip = Json.num(o, "update_skip");
            boards = Json.bool(o, "boards");
            carriedBy = Json.str(o, "carried_by");
            board = Json.strOrNull(o, "board");
        }

        public boolean carried() {
            return !carriedBy.isEmpty();
        }
    }

    /** An R36S board, clone board or panel the player can pick */
    public static final class Board {
        public final String id;
        /** The name printed on the board (or the panel's) */
        public final String name;
        /** Where it is listed: common, other, clone or panel */
        public final String group;
        /** The zy_panel= value it gets, or null (the card's own default, or a clone board) */
        public final String panel;
        /** A clone board's zy_clone= value, or null */
        public final String clone;
        /** A clone board known to run its stock tree */
        public final boolean tested;
        /** The handheld its zy_handheld= line names (the R36H's boards), or null */
        public final String handheld;
        /**
         * The board's own parts its zy_board= line names (the RGB20S's, the R36XX's), or null; or a
         * motor its owner added, on a board picked with it ({@link #withMotor})
         */
        public final String parts;

        Board(Map<String, Object> o) {
            id = Json.str(o, "id");
            name = Json.str(o, "name");
            group = Json.str(o, "group");
            panel = Json.strOrNull(o, "panel");
            clone = Json.strOrNull(o, "clone");
            tested = Json.bool(o, "tested");
            handheld = Json.strOrNull(o, "handheld");
            parts = Json.strOrNull(o, "parts");
        }

        private Board(Board b, String parts) {
            id = b.id;
            name = b.name;
            group = b.group;
            panel = b.panel;
            clone = b.clone;
            tested = b.tested;
            handheld = b.handheld;
            this.parts = parts;
        }

        /**
         * Whether it can take a motor its owner added (r36s.rs's motor_fits): a genuine board on the
         * R36S's own tree with no zy_board= line of its own and no handheld named, Not sure included
         */
        public boolean motorFits() {
            return clone == null && parts == null && handheld == null;
        }

        /** This board with the motor {@code motor} its owner added: its zy_board= line names it */
        public Board withMotor(String motor) {
            return new Board(this, motor);
        }

        /** The value written in r36s-boot.txt: its panel or its clone board; null for nothing */
        public String value() {
            return panel != null ? panel : clone;
        }
    }

    /** A closed file an image from 1.0.6 to 1.1.0 names by its own name and size only */
    public static final class BeforeSum {
        public final String name;
        /** Its path in the Sonic Pad SDK */
        public final String path;
        public final String sha256;

        BeforeSum(Map<String, Object> o) {
            name = Json.str(o, "name");
            path = Json.str(o, "path");
            sha256 = Json.str(o, "sha256");
        }
    }

    /** Where an image keeps the lists of the closed files its card needs, and what they may be */
    public static final class Closed {
        /** The folder in the image's system, from its root */
        public final List<String> lists;
        public final String suffix;
        /** Their folder on the card's boot partition */
        public final String folder;
        /** The image's partition its system is in, counted from 1 */
        public final int rootPartition;
        public final long maxBytes;
        /** The Sonic Pad SDK, where the files of the images from before their sums are */
        public final String sdk;
        public final List<BeforeSum> beforeSums;

        Closed(Map<String, Object> o) {
            lists = Collections.unmodifiableList(Json.strings(o, "lists"));
            suffix = Json.str(o, "suffix");
            folder = Json.str(o, "folder");
            rootPartition = (int) Json.num(o, "root_partition");
            maxBytes = Json.num(o, "max_bytes");
            sdk = Json.str(o, "sdk");
            List<BeforeSum> b = new ArrayList<>();
            for (Object v : Json.list(o.get("before_sums"), "before_sums")) b.add(new BeforeSum(Json.obj(v, "a before_sums row")));
            beforeSums = Collections.unmodifiableList(b);
        }
    }

    /** The R36S's boot file and what may go in it */
    public static final class R36s {
        public final String bootTxt;
        public final String defaultPanel;
        public final List<String> panels;
        public final List<String> clones;
        /** The handhelds a board's zy_handheld= line may name */
        public final List<String> handhelds;
        /** The board's own parts a board's zy_board= line may name (overlays/board-ID.dtbo) */
        public final List<String> boardParts;
        /** A motor its owner added to a genuine board: what zy_board= names then (r36s.rs, MOTOR) */
        public final String motor;
        public final List<Board> boards;

        R36s(Map<String, Object> o) {
            bootTxt = Json.str(o, "boot_txt");
            defaultPanel = Json.str(o, "default_panel");
            panels = Collections.unmodifiableList(Json.strings(o, "panels"));
            clones = Collections.unmodifiableList(Json.strings(o, "clones"));
            handhelds = Collections.unmodifiableList(Json.strings(o, "handhelds"));
            boardParts = Collections.unmodifiableList(Json.strings(o, "board_parts"));
            motor = Json.str(o, "motor");
            List<Board> b = new ArrayList<>();
            for (Object v : Json.list(o.get("boards"), "boards")) b.add(new Board(Json.obj(v, "a board")));
            boards = Collections.unmodifiableList(b);
        }

        /** A value r36s-boot.txt may be given: a panel the card has an overlay for, or a clone board's */
        public boolean known(String value) {
            return panels.contains(value) || clones.contains(value);
        }

        public Board board(String id) {
            for (Board b : boards) if (b.id.equals(id)) return b;
            return null;
        }
    }

    /** How a card names a handheld another's image carries: a file at the boot partition's top with one line */
    public static final class Carried {
        /** The file (brick-boot.txt) */
        public final String bootTxt;
        /** Its line's key (zy_handheld) */
        public final String key;
        /** The file in the image's boot partition that says it carries handheld {id} */
        private final String tree;

        Carried(Map<String, Object> o) {
            bootTxt = Json.str(o, "boot_txt");
            key = Json.str(o, "key");
            tree = Json.str(o, "tree");
        }

        public String treeOf(String id) {
            return tree.replace("{id}", id);
        }

        /** The file naming handheld {@code id} */
        public String text(String id) {
            return key + "=" + id + "\n";
        }
    }

    /** owner/name of the repository the releases are in */
    public final String repo;
    /** The release's checksums file */
    public final String sumsName;
    public final List<Handheld> handhelds;
    /** The partition an update ends with, counted from 1 */
    public final int updateThrough;
    public final Carried carried;
    public final R36s r36s;
    public final Closed closed;
    /** The SCSI inquiry vendor a handheld's Flash Drive gives */
    public final String flashDriveVendor;

    private InstallerData(Map<String, Object> o) {
        Map<String, Object> release = Json.obj(o.get("release"), "release");
        repo = Json.str(release, "repo");
        sumsName = Json.str(release, "sums");
        List<Handheld> h = new ArrayList<>();
        for (Object v : Json.list(o.get("handhelds"), "handhelds")) h.add(new Handheld(Json.obj(v, "a handheld")));
        handhelds = Collections.unmodifiableList(h);
        updateThrough = (int) Json.num(o, "update_through");
        carried = new Carried(Json.obj(o.get("carried"), "carried"));
        r36s = new R36s(Json.obj(o.get("r36s"), "r36s"));
        closed = new Closed(Json.obj(o.get("closed"), "closed"));
        flashDriveVendor = Json.str(o, "flash_drive_vendor");
    }

    public static InstallerData parse(String json) {
        return new InstallerData(Json.obj(Json.parse(json), "the file"));
    }

    public Handheld handheld(String id) {
        for (Handheld h : handhelds) if (h.id.equals(id)) return h;
        return null;
    }

    /**
     * The handheld whose image's boot partition is named {@code label}, or null: one with an image of
     * its own (a carried one shares its image's label)
     */
    public Handheld byBootLabel(String label) {
        for (Handheld h : handhelds) if (!h.carried() && h.bootLabel.equals(label)) return h;
        return null;
    }

    /** The handheld whose card image {@code h} is written with: its own, or the one that carries it */
    public Handheld imageOf(Handheld h) {
        Handheld carrier = h.carried() ? handheld(h.carriedBy) : null;
        return carrier != null ? carrier : h;
    }

    /** The handhelds a release carries an image for, in their order */
    public List<Handheld> released() {
        List<Handheld> out = new ArrayList<>();
        for (Handheld h : handhelds) if (h.released) out.add(h);
        return out;
    }
}
