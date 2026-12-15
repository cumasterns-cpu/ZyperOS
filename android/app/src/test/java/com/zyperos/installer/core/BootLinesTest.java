package com.zyperos.installer.core;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNull;
import static org.junit.Assert.assertThrows;

import java.io.File;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import org.junit.Test;

/** The board's lines and the carried handheld's line, into a boot partition and read back, as r36s.rs and carried.rs */
public class BootLinesTest {
    private static String read(BootFat fat, String path) throws Exception {
        byte[] b = fat.read(path);
        return b == null ? null : new String(b, StandardCharsets.UTF_8);
    }

    /** An R36S's boot partition: its r36s-boot.txt and the overlays it has */
    private static File r36s(String... overlays) throws Exception {
        File img = BootFatTest.imageHead(BootFatTest.fat16(32768, "R36SBOOT"));
        try (RandomAccessFile f = new RandomAccessFile(img, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            fat.put("", "r36s-boot.txt", Repo.bytes("plastron/buildroot/board/r36s/r36s-boot.txt"));
            for (String o : overlays) fat.put("overlays", o, new byte[]{1});
            fat.flush();
        }
        return img;
    }

    @Test
    public void writesTheR36hsBoardAndReadsItBack() throws Exception {
        InstallerData.R36s r = Repo.data().r36s;
        File img = r36s("panel-4.dtbo", "panel-4v22.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(img, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            BootLines.board(fat, r, r.board("hl-r36h-v21"));
            fat.flush();
            BootLines.checkBoard(fat, r, r.board("hl-r36h-v21"));
            assertEquals("r36h", R36sBoot.handheldIn(read(fat, "r36s-boot.txt")));
            // Another board over it: the handheld's line goes
            BootLines.board(fat, r, r.board("v21"));
            fat.flush();
            BootLines.checkBoard(fat, r, r.board("v21"));
            assertNull(R36sBoot.handheldIn(read(fat, "r36s-boot.txt")));
            // The R36H's board doesn't read back as the R36S's
            assertThrows(CoreException.class, () -> BootLines.checkBoard(fat, r, r.board("hl-r36h-v21")));
        }
    }

    @Test
    public void writesTheRgb20sBoardWithItsPartsAndReadsItBack() throws Exception {
        InstallerData.R36s r = Repo.data().r36s;
        File img = r36s("panel-rgb20s.dtbo", "board-rgb20s.dtbo", "panel-4v22.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(img, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            BootLines.board(fat, r, r.board("rgb20s"));
            fat.flush();
            BootLines.checkBoard(fat, r, r.board("rgb20s"));
            assertEquals("rgb20s", R36sBoot.partsIn(read(fat, "r36s-boot.txt")));
            // Another board over it: the parts' line goes
            BootLines.board(fat, r, r.board("v21"));
            fat.flush();
            BootLines.checkBoard(fat, r, r.board("v21"));
            assertNull(R36sBoot.partsIn(read(fat, "r36s-boot.txt")));
        }
        // An image with its panel and no overlay for its parts
        File older = r36s("panel-rgb20s.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(older, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            CoreException e = assertThrows(CoreException.class, () -> BootLines.board(fat, r, r.board("rgb20s")));
            assertEquals(CoreException.Kind.NO_OVERLAY, e.kind);
        }
    }

    @Test
    public void writesTheMotorAddedBesideAGenuineBoardAndReadsItBack() throws Exception {
        InstallerData.R36s r = Repo.data().r36s;
        // Who can take it: genuine boards and Not sure; not a clone board, the RGB20S, the R36XX or the R36H
        assertEquals("motor", r.motor);
        assertEquals(true, r.board("v22").motorFits());
        assertEquals(true, r.board("not-sure").motorFits());
        for (String no : new String[]{"v2p1", "rgb20s", "r36xx-v21", "hl-r36h-v21"}) {
            assertEquals(no, false, r.board(no).motorFits());
        }
        File img = r36s("panel-4v22.dtbo", "board-motor.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(img, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            InstallerData.Board v22 = r.board("v22").withMotor(r.motor);
            BootLines.board(fat, r, v22);
            fat.flush();
            BootLines.checkBoard(fat, r, v22);
            String text = read(fat, "r36s-boot.txt");
            assertEquals("4v22", R36sBoot.panelIn(text));
            assertEquals("motor", R36sBoot.partsIn(text));
            // The board alone over it: the motor's line goes
            BootLines.board(fat, r, r.board("v22"));
            fat.flush();
            BootLines.checkBoard(fat, r, r.board("v22"));
            assertNull(R36sBoot.partsIn(read(fat, "r36s-boot.txt")));
            // Not sure with the motor: the card's own panel kept, the motor's line alone
            BootLines.board(fat, r, r.board("not-sure").withMotor(r.motor));
            fat.flush();
            BootLines.checkBoard(fat, r, r.board("not-sure").withMotor(r.motor));
            assertEquals("motor", R36sBoot.partsIn(read(fat, "r36s-boot.txt")));
        }
        // An image older than the motor's overlay is refused
        File older = r36s("panel-4v22.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(older, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            CoreException e = assertThrows(CoreException.class,
                    () -> BootLines.board(fat, r, r.board("v22").withMotor(r.motor)));
            assertEquals(CoreException.Kind.NO_OVERLAY, e.kind);
        }
    }

    @Test
    public void refusesABoardTheImageHasNothingFor() throws Exception {
        InstallerData.R36s r = Repo.data().r36s;
        File img = r36s("panel-4.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(img, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            CoreException e = assertThrows(CoreException.class, () -> BootLines.board(fat, r, r.board("plus-v20")));
            assertEquals(CoreException.Kind.NO_OVERLAY, e.kind);
            assertEquals("overlays/panel-plus.dtbo", e.detail);
            e = assertThrows(CoreException.class, () -> BootLines.board(fat, r, r.board("not-sure")));
            assertEquals(CoreException.Kind.NO_OVERLAY, e.kind);
        }
    }

    @Test
    public void writesTheRgb20sAsItsBoardOnTheR36sImage() throws Exception {
        InstallerData d = Repo.data();
        InstallerData.Handheld rgb = d.handheld("rgb20s");
        File img = r36s("panel-rgb20s.dtbo", "board-rgb20s.dtbo", "panel-4.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(img, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            BootLines.carriedHandheld(fat, d, rgb);
            fat.flush();
            BootLines.checkCarriedHandheld(fat, d, rgb);
            String text = read(fat, "r36s-boot.txt");
            assertEquals("rgb20s", R36sBoot.panelIn(text));
            assertEquals("rgb20s", R36sBoot.partsIn(text));
            assertNull(R36sBoot.handheldIn(text));
            assertNull("no brick-boot.txt on an R36S's card", read(fat, "brick-boot.txt"));
        }
        // An image from before it: no overlays for it, refused as older, nothing written
        File older = r36s("panel-4.dtbo");
        try (RandomAccessFile f = new RandomAccessFile(older, "rw")) {
            BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
            CoreException e = assertThrows(CoreException.class, () -> BootLines.carriedHandheld(fat, d, rgb));
            assertEquals(CoreException.Kind.OLDER, e.kind);
            assertNull(R36sBoot.panelIn(read(fat, "r36s-boot.txt")));
        }
    }

    @Test
    public void namesTheBrickProOnTheBricksImage() throws Exception {
        InstallerData d = Repo.data();
        for (boolean pro : new boolean[]{true, false}) {
            File img = BootFatTest.imageHead(BootFatTest.fat16(32768, "BRICKBOOT"));
            try (RandomAccessFile f = new RandomAccessFile(img, "rw")) {
                BootFat fat = BootFat.open(f, BootFatTest.PART_AT);
                fat.put("a", "brick.dtb", new byte[]{1});
                if (pro) fat.put("a", "brickpro.dtb", new byte[]{2});
                if (pro) {
                    BootLines.carried(fat, d.carried, "brickpro");
                    fat.flush();
                    BootLines.checkCarried(fat, d.carried, "brickpro");
                    assertEquals("zy_handheld=brickpro\n", read(fat, "brick-boot.txt"));
                } else {
                    // An image from before the Brick Pro: nothing for it, nothing written
                    CoreException e = assertThrows(CoreException.class, () -> BootLines.carried(fat, d.carried, "brickpro"));
                    assertEquals(CoreException.Kind.OLDER, e.kind);
                    assertNull(read(fat, "brick-boot.txt"));
                }
            }
        }
    }
}
