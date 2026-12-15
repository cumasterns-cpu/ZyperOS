package com.zyperos.installer.core;

import java.io.IOException;
import java.nio.charset.StandardCharsets;

/**
 * The lines a card's boot partition gets for the handheld and the board picked, put in the image's
 * boot partition on its way to the card, then read back from it, as the desktop installer's
 * r36s.rs and carried.rs do. Each refuses, with nothing written, an image that has nothing for
 * what was picked: an image older than the board or the handheld.
 */
public final class BootLines {
    private BootLines() {
    }

    private static String text(byte[] b) {
        return b == null ? null : new String(b, StandardCharsets.UTF_8);
    }

    /**
     * r36s-boot.txt for {@code board} (one that writes: a panel or a clone board, the handheld it
     * names or none, and its own parts or none; or Not sure with a motor its owner added, whose card
     * keeps its own panel and gets the motor's line alone), refused when the image has no overlay
     * for it or no r36s-boot.txt
     */
    public static void board(BootFat fat, InstallerData.R36s r, InstallerData.Board board) throws IOException {
        String value = board.value();
        if ((value == null && board.parts == null) || (value != null && !r.known(value))
                || (board.handheld != null && !r.handhelds.contains(board.handheld))
                || (board.parts != null && !r.boardParts.contains(board.parts))) {
            throw new CoreException(CoreException.Kind.NO_OVERLAY, board.id);
        }
        String text = text(fat.read(r.bootTxt));
        if (text == null) throw new CoreException(CoreException.Kind.IMAGE, "its boot partition has no " + r.bootTxt);
        if (value != null) {
            String overlay = R36sBoot.overlayOf(r, value);
            if (fat.read(overlay) == null) throw new CoreException(CoreException.Kind.NO_OVERLAY, overlay);
        }
        if (board.parts != null && fat.read(R36sBoot.partsOverlay(board.parts)) == null) {
            throw new CoreException(CoreException.Kind.NO_OVERLAY, R36sBoot.partsOverlay(board.parts));
        }
        fat.put("", r.bootTxt, R36sBoot.forBoard(r, text, board).getBytes(StandardCharsets.UTF_8));
    }

    /** Whether r36s-boot.txt reads back with {@code board}'s lines */
    public static void checkBoard(BootFat fat, InstallerData.R36s r, InstallerData.Board board) throws IOException {
        String text = text(fat.read(r.bootTxt));
        String value = board.value();
        String picked = text == null ? null
                : r.clones.contains(value) ? R36sBoot.cloneIn(text) : R36sBoot.panelIn(text);
        String named = text == null ? null : R36sBoot.handheldIn(text);
        boolean sameHandheld = board.handheld == null ? named == null : board.handheld.equals(named);
        String parts = text == null ? null : R36sBoot.partsIn(text);
        boolean sameParts = board.parts == null ? parts == null : board.parts.equals(parts);
        boolean samePick = value == null ? text != null : value.equals(picked);
        if (!samePick || !sameHandheld || !sameParts) throw new CoreException(CoreException.Kind.READ_BACK, r.bootTxt);
    }

    /**
     * The file naming handheld {@code id}, which another's image carries (the Brick Pro on the
     * Brick's), refused when the image has no device tree for it: an image from before it, whose
     * card would boot the other's tree
     */
    public static void carried(BootFat fat, InstallerData.Carried c, String id) throws IOException {
        if (fat.read(c.treeOf(id)) == null) throw new CoreException(CoreException.Kind.OLDER, c.treeOf(id));
        fat.put("", c.bootTxt, c.text(id).getBytes(StandardCharsets.UTF_8));
    }

    /** Whether the file reads back naming {@code id} */
    public static void checkCarried(BootFat fat, InstallerData.Carried c, String id) throws IOException {
        if (!c.text(id).equals(text(fat.read(c.bootTxt)))) throw new CoreException(CoreException.Kind.READ_BACK, c.bootTxt);
    }

    /**
     * The lines that make the card {@code h}'s, a handheld another's image carries, as carried.rs's
     * into_card writes them: its board's in r36s-boot.txt where it is a board of that image (the
     * RGB20S's: its panel and its parts), refused as older when the image has no overlays for them;
     * else the file naming it (the Brick Pro's)
     */
    public static void carriedHandheld(BootFat fat, InstallerData data, InstallerData.Handheld h) throws IOException {
        if (h.board == null) {
            carried(fat, data.carried, h.id);
            return;
        }
        InstallerData.Board b = data.r36s.board(h.board);
        if (b == null) throw new CoreException(CoreException.Kind.NO_OVERLAY, h.board);
        for (String f : R36sBoot.overlaysOf(data.r36s, b)) {
            if (fat.read(f) == null) throw new CoreException(CoreException.Kind.OLDER, f);
        }
        board(fat, data.r36s, b);
    }

    /** Whether the card's lines read back as {@link #carriedHandheld} wrote them */
    public static void checkCarriedHandheld(BootFat fat, InstallerData data, InstallerData.Handheld h) throws IOException {
        if (h.board == null) checkCarried(fat, data.carried, h.id);
        else checkBoard(fat, data.r36s, data.r36s.board(h.board));
    }
}
