package com.zyperos.installer

import android.app.Application
import android.net.Uri
import android.provider.OpenableColumns
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.zyperos.installer.core.CoreException
import com.zyperos.installer.core.InstallerData
import com.zyperos.installer.core.ReleaseTag
import eu.depau.etchdroid.BuildConfig
import eu.depau.etchdroid.R
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.launch
import java.io.File
import java.io.FileOutputStream
import java.io.IOException

/** The installer's three ways, as the desktop installer has them */
enum class InstallMode { ERASE_INSTALL, UPDATE_CARD, IMAGE_FILE }

/** What went wrong, in the player's language: a sentence and what it names */
data class UiError(val res: Int, val args: List<String>) {
    constructor(res: Int, detail: String) : this(res, listOf(detail))
}

data class UiState(
    val handheld: InstallerData.Handheld? = null,
    val mode: InstallMode = InstallMode.ERASE_INSTALL,
    /** The R36S's board, or null for Not sure: the card's own default panel */
    val board: InstallerData.Board? = null,
    /** A rumble motor its owner added, ticked beside a board that can take one (motorFits) */
    val motor: Boolean = false,
    val stage: Stage? = null,
    val done: Long = 0,
    val total: Long = -1,
    val prepared: PreparedImage? = null,
    /** Open the writer as soon as the image is ready */
    val launch: Boolean = false,
    val error: UiError? = null,
) {
    val busy: Boolean get() = stage != null
}

/**
 * The installer's steps, as the desktop installer has them: the handheld, what to do (Erase and
 * install, Update card, Image file), the R36S's board, then the image made ready (Preparer) and
 * handed to the writer. The release's image is used only against its checksum; an image file
 * only when it is ZyperOS for the handheld picked.
 */
class ZyperViewModel(app: Application) : AndroidViewModel(app) {
    private val _state = MutableStateFlow(UiState())
    val state: StateFlow<UiState> = _state.asStateFlow()

    val data: InstallerData = ZyperData.get(app)

    private val progress: StageProgress = { stage, done, total ->
        _state.update { it.copy(stage = stage, done = done, total = total) }
    }

    fun selectHandheld(h: InstallerData.Handheld) =
        _state.update { it.copy(handheld = h, board = null, motor = false, prepared = null, error = null) }

    fun selectMode(m: InstallMode) = _state.update { it.copy(mode = m, prepared = null, error = null) }

    fun selectBoard(b: InstallerData.Board?) = _state.update { it.copy(board = b, prepared = null, error = null) }

    fun toggleMotor() = _state.update { it.copy(motor = !it.motor, prepared = null, error = null) }

    /** The board picked, or Not sure's row for none: the one whose motor row shows */
    fun boardShown(s: UiState): InstallerData.Board? = s.board ?: data.r36s.boards.firstOrNull { it.value() == null }

    /**
     * The board the write takes: the one picked (null for Not sure, which writes nothing), with the
     * motor its owner added when that is ticked on a board that can take one (r36s.rs's pick)
     */
    private fun picked(s: UiState): InstallerData.Board? {
        val shown = boardShown(s)
        return if (s.motor && shown != null && shown.motorFits()) shown.withMotor(data.r36s.motor) else s.board
    }

    fun consumeLaunch() = _state.update { it.copy(launch = false) }

    /** What earlier writes left in the cache (Preparer.clean: nothing while a write goes on) */
    fun clean() {
        val app = getApplication<Application>()
        viewModelScope.launch(Dispatchers.IO) { Preparer.clean(app) }
    }

    /** A card is being written: no other image is made ready or handed to the writer meanwhile */
    fun refuseWhileWriting(): Boolean {
        if (!Writes.busy.get()) return false
        _state.update { it.copy(error = UiError(R.string.zy_err_busy, "")) }
        return true
    }

    private fun start(work: () -> PreparedImage) {
        if (refuseWhileWriting()) return
        _state.update { it.copy(error = null, prepared = null, launch = false, stage = Stage.READ, done = 0, total = -1) }
        viewModelScope.launch(Dispatchers.IO) {
            try {
                val p = work()
                _state.update { it.copy(stage = null, prepared = p, launch = true) }
            } catch (e: IOException) {
                _state.update { it.copy(stage = null, error = uiError(e)) }
            } catch (e: IllegalArgumentException) {
                // GitHub's answer not what a release is
                _state.update { it.copy(stage = null, error = UiError(R.string.zy_err_other, e.message ?: "")) }
            } catch (e: SecurityException) {
                // The file picked can no longer be read
                _state.update { it.copy(stage = null, error = UiError(R.string.zy_err_other, e.message ?: "")) }
            }
        }
    }

    /** The image of the release this app writes, for the handheld, downloaded against its checksum, made ready */
    fun fromRelease() {
        val s = _state.value
        val h = s.handheld ?: return
        val board = picked(s)
        val app = getApplication<Application>()
        start {
            val release = Releases.mine(data)
            // A handheld another's image carries (the Brick Pro) is written with that image
            val asset = release.imageFor(data.imageOf(h)) ?: throw NoImage(h.name)
            val sum = Releases.sumFor(data, release, asset)
            val file = File(Preparer.imagesDir(app), asset.name)
            // One already here from an earlier try is used when it is still this image
            val kept = file.isFile && file.length() == asset.size &&
                Preparer.sha256(file) { d, t -> progress(Stage.CHECK, d, t) } == sum
            if (!kept) Releases.download(asset, sum, file) { d, t -> progress(Stage.DOWNLOAD, d, t) }
            Preparer.prepare(app, data, h, SourceRef.Xz(file.path), asset.name.removeSuffix(".xz"), board, progress)
        }
    }

    /**
     * The player's image file, for the handheld picked: an .img.xz is copied into the app's cache
     * and read from there as a download is; a plain .img is read where it is
     */
    fun fromFile(uri: Uri) {
        val s = _state.value
        val h = s.handheld ?: return
        val board = picked(s)
        val app = getApplication<Application>()
        start {
            var name: String? = null
            var size = -1L
            app.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE), null, null, null)?.use { c ->
                if (c.moveToFirst()) {
                    if (!c.isNull(0)) name = c.getString(0)
                    if (!c.isNull(1)) size = c.getLong(1)
                }
            }
            val n = name ?: throw NotAnImage("?")
            when {
                n.endsWith(".img.xz", ignoreCase = true) -> {
                    val file = File(Preparer.imagesDir(app), "picked.img.xz")
                    copy(uri, file, size)
                    Preparer.prepare(app, data, h, SourceRef.Xz(file.path), n.dropLast(3), board, progress)
                }
                n.endsWith(".img", ignoreCase = true) && size > 0 ->
                    Preparer.prepare(app, data, h, SourceRef.Plain(uri.toString(), size), n, board, progress)
                else -> throw NotAnImage(n)
            }
        }
    }

    private fun copy(uri: Uri, dest: File, size: Long) {
        val app = getApplication<Application>()
        dest.parentFile?.mkdirs()
        val input = app.contentResolver.openInputStream(uri) ?: throw IOException("The image file can't be opened")
        input.use { i ->
            FileOutputStream(dest).use { o ->
                val buf = ByteArray(1 shl 20)
                var done = 0L
                while (true) {
                    val k = i.read(buf)
                    if (k < 0) break
                    o.write(buf, 0, k)
                    done += k
                    progress(Stage.DOWNLOAD, done, size)
                }
                o.fd.sync()
            }
        }
    }

    /** The release has no image for the handheld */
    class NoImage(name: String) : IOException(name)

    /** The file picked is not a card image this reads */
    class NotAnImage(name: String) : IOException(name)

    private fun uiError(e: IOException): UiError = when (e) {
        is CoreException -> UiError(
            when (e.kind) {
                CoreException.Kind.IMAGE -> R.string.zy_err_image
                CoreException.Kind.WRONG_IMAGE -> R.string.zy_err_wrong_image
                CoreException.Kind.CLOSED_LIST -> R.string.zy_err_closed_list
                CoreException.Kind.CLOSED_GET -> R.string.zy_err_closed_get
                CoreException.Kind.CLOSED_WRONG -> R.string.zy_err_closed_wrong
                CoreException.Kind.NO_ROOM -> R.string.zy_err_no_room
                CoreException.Kind.NO_OVERLAY -> R.string.zy_err_no_overlay
                CoreException.Kind.OLDER -> R.string.zy_err_older
                CoreException.Kind.READ_BACK -> R.string.zy_err_read_back
                CoreException.Kind.CHECKSUM -> R.string.zy_err_checksum
                null -> R.string.zy_err_other
            },
            e.detail,
        )
        is NoImage -> ReleaseTag.own(BuildConfig.VERSION_NAME)
            ?.let { UiError(R.string.zy_err_no_image_own, listOf(BuildConfig.VERSION_NAME, e.message ?: "")) }
            ?: UiError(R.string.zy_err_no_image, e.message ?: "")
        is NotAnImage -> UiError(R.string.zy_err_not_an_image, e.message ?: "")
        else -> UiError(R.string.zy_err_other, e.message ?: e.javaClass.simpleName)
    }
}
