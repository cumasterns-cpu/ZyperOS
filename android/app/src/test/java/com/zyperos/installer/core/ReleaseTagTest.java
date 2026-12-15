package com.zyperos.installer.core;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertNull;
import static org.junit.Assert.assertThrows;

import org.junit.Test;

/** release.rs's a_kits_installer_reads_its_own_kit, and what GitHub's answer must be */
public class ReleaseTagTest {
    private static final String REPO = "tarikbc/ZyperOS";
    private static final String API = "https://api.github.com/repos/tarikbc/ZyperOS/releases/";

    @Test
    public void aReleasesAppWritesTheLatest() {
        assertNull(ReleaseTag.own("1.1.1"));
        assertEquals(API + "latest", ReleaseTag.url(REPO, "1.1.1"));
    }

    @Test
    public void aCandidatesAppWritesItsOwnRelease() {
        // 1.1.2-rc.2's app read the latest, 1.1.1, whose R36S image has no R36XX parts
        assertEquals("v1.1.2-rc.2", ReleaseTag.own("1.1.2-rc.2"));
        assertEquals(API + "tags/v1.1.2-rc.2", ReleaseTag.url(REPO, "1.1.2-rc.2"));
        assertEquals(API + "tags/v1.1.1-rc.10", ReleaseTag.url(REPO, "1.1.1-rc.10"));
    }

    @Test
    public void aKitsAppWritesItsOwnKit() {
        assertEquals("v1.0.6-kit.2", ReleaseTag.own("1.0.6-kit.2"));
        assertEquals(API + "tags/v1.0.6-kit.2", ReleaseTag.url(REPO, "1.0.6-kit.2"));
    }

    @Test
    public void neverATestCard() {
        for (String v : new String[] {"1.1.1", "1.1.2-rc.2", "1.0.6-kit.2", "1.1.1-r36s-test.7"}) {
            assertFalse(v, ReleaseTag.url(REPO, v).contains("test/"));
        }
    }

    @Test
    public void takesTheReleaseAskedFor() {
        ReleaseTag.check("1.1.2-rc.2", "v1.1.2-rc.2", false);
        ReleaseTag.check("1.0.6-kit.2", "v1.0.6-kit.2", false);
        ReleaseTag.check("1.1.1", "v1.1.1", false);
        ReleaseTag.check("1.1.1", "v1.1.2", false);
    }

    @Test
    public void refusesAnyOther() {
        // Another release than the app's own, or its own still a draft
        assertThrows(IllegalArgumentException.class, () -> ReleaseTag.check("1.1.2-rc.2", "v1.1.1", false));
        assertThrows(IllegalArgumentException.class, () -> ReleaseTag.check("1.1.2-rc.2", "v1.1.2-rc.3", false));
        assertThrows(IllegalArgumentException.class, () -> ReleaseTag.check("1.1.2-rc.2", "v1.1.2-rc.2", true));
        // A release's app takes a version only: never a candidate, a kit, a test card or a draft
        assertThrows(IllegalArgumentException.class, () -> ReleaseTag.check("1.1.1", "v1.1.2-rc.2", false));
        assertThrows(IllegalArgumentException.class, () -> ReleaseTag.check("1.1.1", "v1.1.2-kit.1", false));
        assertThrows(IllegalArgumentException.class, () -> ReleaseTag.check("1.1.1", "test/v1.1.2-r36s-test.1", false));
        assertThrows(IllegalArgumentException.class, () -> ReleaseTag.check("1.1.1", "v1.1.2", true));
    }
}
