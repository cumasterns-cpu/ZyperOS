package com.zyperos.installer

import android.content.Context
import com.zyperos.installer.core.BootFat
import com.zyperos.installer.core.BootLines
import com.zyperos.installer.core.Cache
import com.zyperos.installer.core.ClosedLists
import com.zyperos.installer.core.CoreException
import com.zyperos.installer.core.ImageHead
import com.zyperos.installer.core.ImageSource
import com.zyperos.installer.core.InstallerData
import java.io.EOFException
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.io.RandomAccessFile
import java.security.MessageDigest

/** What preparing an image is doing, for its progress bar */
enum class Stage { DOWNLOAD, CHECK, READ, CLOSED, UNPACK }

typealias StageProgress = (Stage, Long, Long) -> Unit

/**
 * A card image ready for the writer: its first [headLen] bytes in [head], its boot partition
 * edited, and the rest read from [source] as it is written ([ImageProvider]). Nothing of it has
 * gone on a card yet.
 */
data class PreparedImage(
    val handheld: InstallerData.Handheld,
    val head: File,
    val headLen: Long,
    val size: Long,
    val source: SourceRef,
    /** The name the writer shows, and an update is known by (UpdateRegistry) */
    val name: String,
    /** The closed files put in its boot partition */
    val closedFiles: Int,
    /** The R36S's board written in it, or null for the card's own default */
    val board: InstallerData.Board?,
)

/**
 * Makes a card image ready for a handheld's card, as the desktop installer's install.rs does
 * before it opens the card: the image checked to be ZyperOS for that handheld; for a handheld
 * whose images list closed files, those its own lists name, fetched and checked (ClosedLists);
 * its boot partition unpacked from the image's first bytes, those files, the R36S's board lines
 * and the line naming a handheld another's image carries put in it (BootFat, BootLines), and all
 * of it read back from what was written. Only the
 * boot partition is unpacked on the phone: the rest of the image is read from the .xz as it is
 * written. When anything can't be had or isn't right, nothing is written, and the error says
 * which.
 */
object Preparer {
    fun workDir(context: Context) = File(context.cacheDir, "zyperos")

    /** Downloads and copies of the player's .img.xz */
    fun imagesDir(context: Context) = File(workDir(context), "images")

    /** The closed files, checked, kept for the next card */
    private fun closedDir(context: Context) = File(context.filesDir, "closed")

    fun sha256(file: File, progress: Bytes): String {
        val md = MessageDigest.getInstance("SHA-256")
        val total = file.length()
        var done = 0L
        file.inputStream().use { input ->
            val buf = ByteArray(1 shl 20)
            while (true) {
                val n = input.read(buf)
                if (n < 0) break
                md.update(buf, 0, n)
                done += n
                progress(done, total)
            }
        }
        return md.digest().joinToString("") { "%02x".format(it) }
    }

    fun prepare(
        context: Context,
        data: InstallerData,
        handheld: InstallerData.Handheld,
        ref: SourceRef,
        name: String,
        board: InstallerData.Board?,
        progress: StageProgress,
    ): PreparedImage {
        val image = ref.open(context)
        progress(Stage.READ, 0, -1)
        // ZyperOS for the handheld picked: its own image, or the one that carries it
        val found = ImageHead.deviceOf(image, data)
        if (found == null || found.id != data.imageOf(handheld).id) {
            throw CoreException(CoreException.Kind.WRONG_IMAGE, handheld.name)
        }
        val span = ImageHead.bootSpan(ImageHead.head(image))
        val bootAt = span[0]
        val headLen = span[1]

        // The closed files first: the network can fail, and then nothing is unpacked
        val closed = if (handheld.closed) ClosedLists.ofImage(image, data) else emptyList()
        val files = fetchClosed(context, closed, data, progress)

        // The R36S's board lines: a panel or a clone board and the handheld it names, and its parts
        // or a motor its owner added; nothing for the card's own default with no motor
        val picked = board?.takeIf { handheld.boards && (it.value() != null || it.parts != null) }
        val dir = workDir(context).apply { mkdirs() }
        val head = File(dir, "head-${System.currentTimeMillis()}.img")
        try {
            unpack(image, head, headLen, progress)
            RandomAccessFile(head, "rw").use { f ->
                val fat = BootFat.open(f, bootAt)
                if (files.isNotEmpty()) {
                    val folder = data.closed.folder
                    val need = fat.clustersNeeded(folder, files.map { it.first }, files.map { it.second })
                    if (need > fat.freeClusters()) {
                        throw CoreException(
                            CoreException.Kind.NO_ROOM,
                            "${need * fat.clusterBytes()} bytes needed, ${fat.freeClusters() * fat.clusterBytes()} free"
                        )
                    }
                    for ((n, b) in files) fat.put(folder, n, b)
                }
                if (picked != null) BootLines.board(fat, data.r36s, picked)
                if (handheld.carried()) BootLines.carriedHandheld(fat, data, handheld)
                fat.flush()
                f.fd.sync()
            }
            // Read back from the file as written: the writer compares the card with it after
            RandomAccessFile(head, "r").use { f ->
                val fat = BootFat.open(f, bootAt)
                for ((n, b) in files) {
                    if (!b.contentEquals(fat.read("${data.closed.folder}/$n"))) {
                        throw CoreException(CoreException.Kind.READ_BACK, n)
                    }
                }
                if (picked != null) BootLines.checkBoard(fat, data.r36s, picked)
                if (handheld.carried()) BootLines.checkCarriedHandheld(fat, data, handheld)
            }
        } catch (e: Exception) {
            head.delete()
            throw e
        }
        return PreparedImage(handheld, head, headLen, image.size(), ref, name, files.size, picked)
    }

    /** The closed files of [list], each from the app's own copy when it is still the one the list names, else fetched and checked */
    private fun fetchClosed(
        context: Context,
        list: List<ClosedLists.ClosedFile>,
        data: InstallerData,
        progress: StageProgress,
    ): List<Pair<String, ByteArray>> {
        if (list.isEmpty()) return emptyList()
        val cache = closedDir(context).apply { mkdirs() }
        val total = list.sumOf { it.size }
        var done = 0L
        return list.map { f ->
            progress(Stage.CLOSED, done, total)
            val kept = File(cache, f.name)
            val bytes = if (kept.isFile && kept.length() == f.size && ClosedLists.sha256(kept.readBytes()) == f.sha256) {
                kept.readBytes()
            } else {
                val got = try {
                    Releases.fetchBytes(f.url, data.closed.maxBytes)
                } catch (e: IOException) {
                    throw CoreException(CoreException.Kind.CLOSED_GET, "${f.name} (${f.host()}): ${e.message}", e)
                }
                ClosedLists.check(f, got)
                val part = File(cache, f.name + ".part")
                part.writeBytes(got)
                if (!part.renameTo(kept)) throw IOException("Can't keep ${f.name}")
                got
            }
            done += f.size
            f.name to bytes
        }.also { progress(Stage.CLOSED, total, total) }
    }

    /** The image's first [length] bytes into [head]: its table, its bootloader and its boot partition */
    private fun unpack(image: ImageSource, head: File, length: Long, progress: StageProgress) {
        image.openAt(0).use { input ->
            FileOutputStream(head).use { out ->
                val buf = ByteArray(1 shl 20)
                var left = length
                while (left > 0) {
                    val n = input.read(buf, 0, minOf(buf.size.toLong(), left).toInt())
                    if (n < 0) throw EOFException("The image ended early.")
                    out.write(buf, 0, n)
                    left -= n
                    progress(Stage.UNPACK, length - left, length)
                }
                out.fd.sync()
            }
        }
    }

    /** The image handed to the writer: its head, and its .xz in the cache when it is one */
    private fun served(context: Context): Set<File> {
        val s = ImageProvider.served(context) ?: return emptySet()
        val keep = mutableSetOf(s.head.absoluteFile)
        (s.source as? SourceRef.Xz)?.let { keep += File(it.path).absoluteFile }
        return keep
    }

    /**
     * What earlier writes left in the cache: never while a write is going on (Writes), and never
     * the image handed to the writer, which a retry reads again (core.Cache)
     */
    fun clean(context: Context) {
        for (f in Cache.deletable(workDir(context), served(context), Writes.busy.get())) {
            if (!f.delete()) android.util.Log.w("ZyperOS", "Can't delete ${f.path}")
        }
    }

    /**
     * A card written and read back, said by the writer itself when it ends (WorkerService): the
     * image is handed to no one any more, and the cache is emptied, as the desktop installer
     * deletes its download after a write
     */
    fun written(context: Context) {
        ImageProvider.clear(context)
        clean(context)
    }
}
