package com.zyperos.installer.core;

/**
 * Which ZyperOS release the app writes, by the app's own version, as the desktop installer's
 * release.rs (kit_tag) picks it. A release's app (1.1.2) writes the repository's latest release,
 * the one System Update reads too. A release candidate's or a test kit's app (1.1.2-rc.2,
 * 1.0.6-kit.2) writes its own release, tagged v and its version: GitHub never makes a pre-release
 * the latest, so the latest is the release before it, whose images can lack what the app offers
 * (a board's parts). A test card's tag (test/v...) is never read: no version gives one.
 */
public final class ReleaseTag {
    private static final String API = "https://api.github.com/repos/";

    private ReleaseTag() {
    }

    /** The tag an app of {@code version} writes, or null for the repository's latest release */
    public static String own(String version) {
        return version.contains("-") ? "v" + version : null;
    }

    /** GitHub's address of the release an app of {@code version} writes, in {@code repo} */
    public static String url(String repo, String version) {
        String tag = own(version);
        return API + repo + "/releases/" + (tag == null ? "latest" : "tags/" + tag);
    }

    /**
     * GitHub's answer held to what was asked: the app's own tag, never a draft; for the latest, a
     * version and nothing more (v and three numbers), never a kit's or a test card's tag.
     */
    public static void check(String version, String tag, boolean draft) {
        String want = own(version);
        if (want != null) {
            if (!want.equals(tag)) throw new IllegalArgumentException("GitHub answered " + tag + " for " + want);
            if (draft) throw new IllegalArgumentException("ZyperOS " + version + " is not out yet");
        } else if (draft || !tag.matches("v\\d+\\.\\d+\\.\\d+")) {
            throw new IllegalArgumentException("GitHub's latest release is " + tag + ", not a ZyperOS version");
        }
    }
}
