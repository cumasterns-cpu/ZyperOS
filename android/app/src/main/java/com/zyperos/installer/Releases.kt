package com.zyperos.installer

import com.zyperos.installer.core.CoreException
import com.zyperos.installer.core.InstallerData
import com.zyperos.installer.core.Json
import com.zyperos.installer.core.ReleaseTag
import com.zyperos.installer.core.Sums
import eu.depau.etchdroid.BuildConfig
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest

data class ReleaseAsset(val name: String, val url: String, val size: Long)

/** A ZyperOS release: its tag and its files */
data class Release(val tag: String, val assets: List<ReleaseAsset>) {
    /** The handheld's card image: ZyperOS-v(version)-(id).img.xz */
    fun imageFor(handheld: InstallerData.Handheld): ReleaseAsset? {
        val re = Regex("ZyperOS-v[^/]*-" + Regex.escape(handheld.id) + "\\.img\\.xz")
        return assets.firstOrNull { re.matches(it.name) }
    }

    fun asset(name: String): ReleaseAsset? = assets.firstOrNull { it.name == name }
}

/** What a download is doing: bytes done of the total */
typealias Bytes = (Long, Long) -> Unit

/**
 * ZyperOS's releases on GitHub, as the desktop installer's release.rs reads them: the release
 * this app writes, its SHA256SUMS, and an image downloaded against it. An image is used only when
 * the sums name it and it is exactly its size and its sum: there is no unchecked image.
 */
object Releases {
    private val USER_AGENT = "ZyperOS-Installer-Android/" + BuildConfig.VERSION_NAME

    private fun open(url: String): HttpURLConnection =
        (URL(url).openConnection() as HttpURLConnection).apply {
            connectTimeout = 15_000
            readTimeout = 30_000
            instanceFollowRedirects = true
            setRequestProperty("User-Agent", USER_AGENT)
        }

    /** A small file's bytes (the release's answer, its sums, a closed file); more than [maxBytes] is refused */
    fun fetchBytes(url: String, maxBytes: Long, accept: String? = null): ByteArray {
        val conn = open(url)
        if (accept != null) conn.setRequestProperty("Accept", accept)
        try {
            if (conn.responseCode != 200) throw IOException("HTTP ${conn.responseCode}")
            val out = ByteArrayOutputStream()
            conn.inputStream.use { input ->
                val buf = ByteArray(1 shl 16)
                var total = 0L
                while (true) {
                    val n = input.read(buf)
                    if (n < 0) break
                    total += n
                    if (total > maxBytes) throw IOException("more than $maxBytes bytes")
                    out.write(buf, 0, n)
                }
            }
            return out.toByteArray()
        } finally {
            conn.disconnect()
        }
    }

    /**
     * The release this app writes (ReleaseTag): a release's app the repository's latest, the one
     * System Update and the desktop installer read too; a release candidate's or a test kit's app
     * its own release, as the desktop installer of that version does
     */
    fun mine(data: InstallerData): Release = forVersion(data, BuildConfig.VERSION_NAME)

    /** The release an app of [version] writes */
    fun forVersion(data: InstallerData, version: String): Release {
        val text = String(
            fetchBytes(ReleaseTag.url(data.repo, version), 4L shl 20, "application/vnd.github+json"),
            Charsets.UTF_8
        )
        val json = Json.obj(Json.parse(text), "the release")
        val tag = Json.str(json, "tag_name")
        ReleaseTag.check(version, tag, json["draft"] == true)
        val assets = Json.list(json["assets"], "assets").map {
            val a = Json.obj(it, "an asset")
            ReleaseAsset(Json.str(a, "name"), Json.str(a, "browser_download_url"), Json.num(a, "size"))
        }
        return Release(tag, assets)
    }

    /** The checksum the release's SHA256SUMS gives [asset]: none, and the image isn't used */
    fun sumFor(data: InstallerData, release: Release, asset: ReleaseAsset): String {
        val sums = release.asset(data.sumsName)
            ?: throw CoreException(CoreException.Kind.CHECKSUM, "ZyperOS ${release.tag} has no ${data.sumsName}")
        val text = String(fetchBytes(sums.url, 1L shl 20), Charsets.UTF_8)
        return Sums.sumFor(text, asset.name)
            ?: throw CoreException(CoreException.Kind.CHECKSUM, "ZyperOS ${release.tag}'s checksums don't name ${asset.name}")
    }

    /**
     * [asset] into [dest], checked as it comes: exactly its size, and [sha256]. A download that
     * isn't is deleted, and the error says which.
     */
    fun download(asset: ReleaseAsset, sha256: String, dest: File, progress: Bytes) {
        dest.parentFile?.mkdirs()
        val part = File(dest.parentFile, dest.name + ".part")
        val conn = open(asset.url)
        try {
            if (conn.responseCode != 200) throw IOException("HTTP ${conn.responseCode}")
            val md = MessageDigest.getInstance("SHA-256")
            var done = 0L
            conn.inputStream.use { input ->
                FileOutputStream(part).use { out ->
                    val buf = ByteArray(1 shl 20)
                    while (true) {
                        val n = input.read(buf)
                        if (n < 0) break
                        done += n
                        if (done > asset.size) break
                        md.update(buf, 0, n)
                        out.write(buf, 0, n)
                        progress(done, asset.size)
                    }
                    out.fd.sync()
                }
            }
            if (done != asset.size) {
                throw CoreException(CoreException.Kind.CHECKSUM, "${asset.name}: $done of ${asset.size} bytes")
            }
            val got = md.digest().joinToString("") { "%02x".format(it) }
            if (got != sha256) throw CoreException(CoreException.Kind.CHECKSUM, "${asset.name} didn't match its checksum")
            if (dest.exists() && !dest.delete()) throw IOException("Can't replace ${dest.name}")
            if (!part.renameTo(dest)) throw IOException("Can't keep ${dest.name}")
        } catch (e: Exception) {
            part.delete()
            throw e
        } finally {
            conn.disconnect()
        }
    }
}
