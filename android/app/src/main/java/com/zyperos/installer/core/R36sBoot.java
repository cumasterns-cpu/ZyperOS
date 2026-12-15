package com.zyperos.installer.core;

/**
 * The R36S's board in its card's r36s-boot.txt, as the desktop installer's r36s.rs writes it.
 * R36S units come with different panels and boards, and no firmware found tells which one a
 * unit has. The card's boot partition holds an overlay for each known panel,
 * overlays/panel-NAME.dtbo, which the line zy_panel=NAME picks, and one for each clone board,
 * overlays/clone-ID.dtbo, which zy_clone=ID picks; with neither line the card drives its own
 * default panel. A handheld the R36S's card runs beside it on the R36S's panels (the R36H) is
 * named by its own line, zy_handheld=ID. The player picks the name printed on the board, and the
 * lines for it go into the image's boot partition on its way to the card ({@link BootFat}): no
 * card is mounted.
 */
public final class R36sBoot {
    private R36sBoot() {
    }

    /** The line a value goes on: zy_clone for a clone board's, zy_panel for a panel's */
    public static String keyOf(InstallerData.R36s r, String value) {
        return r.clones.contains(value) ? "zy_clone" : "zy_panel";
    }

    /** The overlay a value needs on the card: a clone board's, or a panel's */
    public static String overlayOf(InstallerData.R36s r, String value) {
        return r.clones.contains(value) ? "overlays/clone-" + value + ".dtbo" : "overlays/panel-" + value + ".dtbo";
    }

    /** Whether a line sets {@code key}: KEY= at its start, not after a # */
    static boolean sets(String line, String key) {
        String t = line.replaceFirst("^\\s+", "");
        return t.startsWith(key) && t.startsWith("=", key.length());
    }

    /** The value r36s-boot.txt gives {@code key}, as U-Boot's env import reads it: the last KEY= line not commented out, or null */
    static String valueIn(String text, String key) {
        String found = null;
        for (String line : text.split("\n", -1)) {
            String bare = line.endsWith("\r") ? line.substring(0, line.length() - 1) : line;
            if (sets(bare, key)) found = bare.replaceFirst("^\\s+", "").substring(key.length() + 1).trim();
        }
        return found;
    }

    /** The panel r36s-boot.txt picks: its last zy_panel= line, or null */
    public static String panelIn(String text) {
        return valueIn(text, "zy_panel");
    }

    /** The clone board r36s-boot.txt picks: its last zy_clone= line, or null */
    public static String cloneIn(String text) {
        return valueIn(text, "zy_clone");
    }

    /** The handheld r36s-boot.txt names: its last zy_handheld= line, or null */
    public static String handheldIn(String text) {
        return valueIn(text, "zy_handheld");
    }

    /** The board's own parts r36s-boot.txt names: its last zy_board= line, or null */
    public static String partsIn(String text) {
        return valueIn(text, "zy_board");
    }

    /**
     * {@code text} with its lines setting any of {@code outKeys} taken out, and, with a value,
     * {@code key}=value put after the commented-out example of its line (#key=), where its help
     * says to set it, or at its end. Everything else as it was, the file's own line ends kept.
     */
    static String withLine(String text, String[] outKeys, String key, String value) {
        String example = "#" + key + "=";
        StringBuilder out = new StringBuilder(text.length() + 32);
        boolean placed = value == null;
        int at = 0;
        while (at < text.length()) {
            int nl = text.indexOf('\n', at);
            String line = nl < 0 ? text.substring(at) : text.substring(at, nl + 1);
            at = nl < 0 ? text.length() : nl + 1;
            String bare = line;
            if (bare.endsWith("\n")) bare = bare.substring(0, bare.length() - 1);
            if (bare.endsWith("\r")) bare = bare.substring(0, bare.length() - 1);
            boolean drop = false;
            for (String k : outKeys) drop |= sets(bare, k);
            if (drop) continue;
            out.append(line);
            if (!placed && bare.replaceFirst("^\\s+", "").startsWith(example)) {
                if (!line.endsWith("\n")) out.append('\n');
                String end = line.endsWith("\r\n") ? "\r\n" : "\n";
                out.append(key).append('=').append(value).append(end);
                placed = true;
            }
        }
        if (!placed) {
            if (out.length() > 0 && out.charAt(out.length() - 1) != '\n') out.append('\n');
            out.append(key).append('=').append(value).append('\n');
        }
        return out.toString();
    }

    /**
     * r36s-boot.txt picking {@code value}, a panel or a clone board: its own zy_panel= and
     * zy_clone= lines taken out (a board is one or the other), and one with {@code value} put
     * after the commented-out example of its line (#zy_panel= or #zy_clone=), where its help says
     * to set it, or at its end. Everything else as it was, the file's own line ends kept.
     */
    public static String withBoard(InstallerData.R36s r, String text, String value) {
        return withLine(text, new String[]{"zy_panel", "zy_clone"}, keyOf(r, value), value);
    }

    /**
     * r36s-boot.txt naming {@code handheld}, or none: its own zy_handheld= lines taken out, so a
     * card made again for another board names no handheld, and with one, its line put after the
     * commented-out example (#zy_handheld=), or at its end
     */
    public static String withHandheld(String text, String handheld) {
        return withLine(text, new String[]{"zy_handheld"}, "zy_handheld", handheld);
    }

    /**
     * r36s-boot.txt naming the board's own {@code parts}, or none: its own zy_board= lines taken
     * out, so a card made again for another board names none, and with some, its line put after
     * the commented-out example (#zy_board=), or at its end
     */
    public static String withParts(String text, String parts) {
        return withLine(text, new String[]{"zy_board"}, "zy_board", parts);
    }

    /** The overlay of a board's own parts on the boot partition */
    public static String partsOverlay(String parts) {
        return "overlays/board-" + parts + ".dtbo";
    }

    /** The overlays a board's lines need on the boot partition: its panel's or clone board's, and its parts' */
    public static java.util.List<String> overlaysOf(InstallerData.R36s r, InstallerData.Board board) {
        java.util.List<String> out = new java.util.ArrayList<>();
        if (board.value() != null) out.add(overlayOf(r, board.value()));
        if (board.parts != null) out.add(partsOverlay(board.parts));
        return out;
    }

    /**
     * The whole file for {@code board}: its panel's or clone board's line (none for Not sure, which
     * keeps the card's own), the handheld it names or none, and its own parts or none, a motor its
     * owner added included
     */
    public static String forBoard(InstallerData.R36s r, String text, InstallerData.Board board) {
        String picked = board.value() == null ? text : withBoard(r, text, board.value());
        return withParts(withHandheld(picked, board.handheld), board.parts);
    }
}
