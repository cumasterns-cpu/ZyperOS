package com.zyperos.installer

import android.content.Context
import android.content.Intent
import android.graphics.Color as AColor
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.systemBarsPadding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Info
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.zyperos.installer.core.InstallerData
import com.zyperos.installer.core.ReleaseTag
import com.zyperos.installer.ui.Design
import com.zyperos.installer.ui.Lexend
import com.zyperos.installer.ui.ZyColors
import com.zyperos.installer.ui.zyColorScheme
import com.zyperos.installer.ui.zyTypography
import eu.depau.etchdroid.BuildConfig
import eu.depau.etchdroid.R
import eu.depau.etchdroid.ui.AboutActivity
import eu.depau.etchdroid.ui.MainActivity

/**
 * The installer's home, the desktop installer's steps on a phone: the handheld, what to do, the
 * R36S's board, then the write. In ZyperOS's design (DESIGN.md): Beard or Salt & Pepper as the
 * phone's theme says, Lexend, lime for the choice that is on and the action, warning for what
 * erases and what went wrong.
 */
class ZyperHomeActivity : ComponentActivity() {
    private val vm: ZyperViewModel by viewModels()

    private val pickImage =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
            if (uri != null) vm.fromFile(uri)
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge(
            statusBarStyle = SystemBarStyle.auto(AColor.TRANSPARENT, AColor.TRANSPARENT),
            navigationBarStyle = SystemBarStyle.auto(AColor.TRANSPARENT, AColor.TRANSPARENT),
        )
        super.onCreate(savedInstanceState)
        // A first start: what earlier writes left (never while a write goes on, never the image
        // handed to the writer). The writer itself says when a card is written (Writes,
        // Preparer.written): never an intent, which another app could send
        if (savedInstanceState == null) vm.clean()
        setContent {
            val dark = isSystemInDarkTheme()
            MaterialTheme(colorScheme = zyColorScheme(dark), typography = zyTypography()) {
                val state by vm.state.collectAsState()
                Screen(state, if (dark) ZyColors.Dark else ZyColors.Light)
            }
        }
    }

    /** The prepared image to the writer: the card reader to pick, then the check, then the write */
    private fun write(p: PreparedImage, mode: InstallMode) {
        if (vm.refuseWhileWriting()) return
        if (mode == InstallMode.UPDATE_CARD) {
            UpdateRegistry.arm(UpdateJob(p.name, p.handheld.updateSkip, vm.data.updateThrough, p.handheld.bootLabel))
        } else {
            UpdateRegistry.clear()
        }
        // A reader kept from the last write goes back to the writer, which claims it itself
        CardHold.release()
        val uri = ImageProvider.serve(this, ImageProvider.Served(p.head, p.headLen, p.size, p.name, p.source))
        startActivity(
            Intent(Intent.ACTION_VIEW)
                .setClass(this, MainActivity::class.java)
                .setData(uri)
        )
    }

    // ---- the screen ---------------------------------------------------------------------------

    @Composable
    private fun Screen(s: UiState, z: ZyColors) {
        LaunchedEffect(s.launch, s.prepared) {
            val p = s.prepared
            if (s.launch && p != null) {
                vm.consumeLaunch()
                write(p, s.mode)
            }
        }
        Box(
            Modifier
                .fillMaxSize()
                .background(z.ground)
        ) {
            Column(
                Modifier
                    .fillMaxSize()
                    .systemBarsPadding()
                    .verticalScroll(rememberScrollState())
                    .padding(horizontal = 16.dp, vertical = 12.dp),
                verticalArrangement = Arrangement.spacedBy(16.dp),
            ) {
                Header(z)
                Text(stringResource(R.string.zy_intro), color = z.textSoft, fontFamily = Lexend, fontSize = Design.TYPE_MENU.sp)
                HandheldStep(s, z)
                if (s.handheld != null) ActionStep(s, z)
                val h = s.handheld
                if (h != null && h.boards && s.mode != InstallMode.IMAGE_FILE) BoardStep(s, z, h)
                if (h != null) WriteStep(s, z, h)
                Text(
                    stringResource(R.string.zy_credit),
                    color = z.textDim, fontFamily = Lexend, fontSize = Design.TYPE_META.sp,
                    modifier = Modifier.fillMaxWidth().padding(vertical = 8.dp),
                )
            }
        }
    }

    @Composable
    private fun Header(z: ZyColors) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Image(
                painter = painterResource(R.drawable.zyper_lockup),
                contentDescription = "ZyperOS",
                contentScale = ContentScale.Fit,
                modifier = Modifier.height(40.dp),
            )
            Text(
                stringResource(R.string.zy_product),
                color = z.textDim, fontFamily = Lexend, fontSize = Design.TYPE_LABEL.sp,
                modifier = Modifier.padding(start = 12.dp, top = 6.dp).weight(1f),
            )
            IconButton(onClick = { startActivity(Intent(this@ZyperHomeActivity, AboutActivity::class.java)) }) {
                Icon(Icons.Outlined.Info, contentDescription = stringResource(R.string.about), tint = z.textSoft)
            }
        }
    }

    /** A step: its heading, then its panel */
    @Composable
    private fun Step(title: String, z: ZyColors, content: @Composable () -> Unit) {
        Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Text(title, color = z.text, fontFamily = Lexend, fontWeight = FontWeight.SemiBold, fontSize = Design.TYPE_LABEL.sp)
            Column(
                Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(Design.RADIUS_PANEL.dp))
                    .background(z.surface)
                    .border(BorderStroke(Design.FRAME.dp, z.edge), RoundedCornerShape(Design.RADIUS_PANEL.dp))
                    .padding(6.dp),
                verticalArrangement = Arrangement.spacedBy(2.dp),
            ) { content() }
        }
    }

    /** A row of a list: the one that is on is lime, as a focused row is on the handheld */
    @Composable
    private fun Choice(z: ZyColors, on: Boolean, title: String, line: String? = null, enabled: Boolean = true, onClick: () -> Unit) {
        Column(
            Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(Design.RADIUS_ROW.dp))
                .background(if (on) z.accent else Color.Transparent)
                .clickable(enabled = enabled, onClick = onClick)
                .heightIn(min = 48.dp)
                .padding(horizontal = 12.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.Center,
        ) {
            Text(
                title, fontFamily = Lexend, fontWeight = FontWeight.SemiBold, fontSize = Design.TYPE_MENU.sp,
                color = if (on) z.onAccent else if (enabled) z.text else z.textDim,
            )
            if (line != null) {
                Text(line, fontFamily = Lexend, fontSize = Design.TYPE_META.sp, color = if (on) z.onAccent else z.textDim)
            }
        }
    }

    @Composable
    private fun HandheldStep(s: UiState, z: ZyColors) {
        Step(stringResource(R.string.zy_step_handheld), z) {
            for (h in vm.data.released()) {
                Choice(z, s.handheld?.id == h.id, h.name, enabled = !s.busy) { vm.selectHandheld(h) }
            }
        }
    }

    @Composable
    private fun ActionStep(s: UiState, z: ZyColors) {
        Step(stringResource(R.string.zy_step_action), z) {
            // A release candidate's or a test kit's app writes its own version, not the latest (ReleaseTag)
            val version = BuildConfig.VERSION_NAME
            val own = ReleaseTag.own(version) != null
            for ((mode, title, line) in listOf(
                Triple(
                    InstallMode.ERASE_INSTALL, R.string.zy_mode_erase,
                    if (own) stringResource(R.string.zy_mode_erase_desc_own, version) else stringResource(R.string.zy_mode_erase_desc),
                ),
                Triple(
                    InstallMode.UPDATE_CARD, R.string.zy_mode_update,
                    if (own) stringResource(R.string.zy_mode_update_desc_own, version) else stringResource(R.string.zy_mode_update_desc),
                ),
                Triple(InstallMode.IMAGE_FILE, R.string.zy_mode_image, stringResource(R.string.zy_mode_image_desc)),
            )) {
                Choice(z, s.mode == mode, stringResource(title), line, enabled = !s.busy) { vm.selectMode(mode) }
            }
        }
    }

    /** The R36S's boards, as the desktop installer lists them: the most common first, then the rest, the clone boards, and each panel */
    @Composable
    private fun BoardStep(s: UiState, z: ZyColors, h: InstallerData.Handheld) {
        val r = vm.data.r36s
        Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Text(stringResource(R.string.zy_step_board), color = z.text, fontFamily = Lexend, fontWeight = FontWeight.SemiBold, fontSize = Design.TYPE_LABEL.sp)
            Text(stringResource(R.string.zy_board_hint, h.name), color = z.textSoft, fontFamily = Lexend, fontSize = Design.TYPE_META.sp)
            for ((group, boards) in r.boards.groupBy { it.group }) {
                val heading = when (group) {
                    "common" -> R.string.zy_board_group_common
                    "other" -> R.string.zy_board_group_other
                    "clone" -> R.string.zy_board_group_clone
                    else -> R.string.zy_board_group_panel
                }
                Step(stringResource(heading), z) {
                    if (group == "clone") {
                        Text(
                            stringResource(R.string.zy_board_clone_hint), color = z.textDim, fontFamily = Lexend,
                            fontSize = Design.TYPE_META.sp, modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp),
                        )
                    }
                    for (b in boards) {
                        val value = b.value()
                        val on = if (value == null) s.board?.value() == null else s.board?.id == b.id
                        val (title, line) = when {
                            value == null -> stringResource(R.string.zy_board_not_sure) to
                                stringResource(R.string.zy_board_not_sure_desc, r.defaultPanel)
                            // A panel by its own name: the short ones in the player's words
                            b.group == "panel" -> (if (b.name == "Panel " + b.panel) stringResource(R.string.zy_board_panel, b.panel)
                                else b.name) to null
                            b.clone != null -> b.name to stringResource(
                                if (b.tested) R.string.zy_board_clone_tested else R.string.zy_board_clone_untested
                            )
                            else -> b.name to stringResource(R.string.zy_board_panel, b.panel ?: "")
                        }
                        Choice(z, on, title, line, enabled = !s.busy) { vm.selectBoard(if (value == null) null else b) }
                    }
                }
            }
            // A rumble motor its owner added, beside a board that can take one (r36s.rs's MOTOR)
            if (vm.boardShown(s)?.motorFits() == true) {
                Step(stringResource(R.string.zy_board_group_motor), z) {
                    Choice(
                        z, s.motor, stringResource(R.string.zy_motor_title),
                        stringResource(if (s.motor) R.string.zy_motor_on else R.string.zy_motor_off), enabled = !s.busy,
                    ) { vm.toggleMotor() }
                }
            }
        }
    }

    @Composable
    private fun WriteStep(s: UiState, z: ZyColors, h: InstallerData.Handheld) {
        Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
            if (h.closed) {
                Text(stringResource(R.string.zy_closed_note, h.name), color = z.textSoft, fontFamily = Lexend, fontSize = Design.TYPE_META.sp)
            }
            val erases = s.mode != InstallMode.UPDATE_CARD
            val label = when (s.mode) {
                InstallMode.ERASE_INSTALL -> R.string.zy_btn_erase_write
                InstallMode.UPDATE_CARD -> R.string.zy_btn_update
                InstallMode.IMAGE_FILE -> R.string.zy_btn_pick_image
            }
            Action(z, stringResource(label), erases, enabled = !s.busy) {
                if (s.mode == InstallMode.IMAGE_FILE) pickImage.launch(arrayOf("*/*")) else vm.fromRelease()
            }
            s.stage?.let { stage ->
                val what = when (stage) {
                    Stage.DOWNLOAD -> R.string.zy_stage_download
                    Stage.CHECK -> R.string.zy_stage_check
                    Stage.READ -> R.string.zy_stage_read
                    Stage.CLOSED -> R.string.zy_stage_closed
                    Stage.UNPACK -> R.string.zy_stage_unpack
                }
                Text(stringResource(what), color = z.text, fontFamily = Lexend, fontSize = Design.TYPE_META.sp)
                if (s.total > 0) {
                    LinearProgressIndicator(
                        progress = { (s.done.toFloat() / s.total).coerceIn(0f, 1f) },
                        modifier = Modifier.fillMaxWidth().height(6.dp).clip(RoundedCornerShape(3.dp)),
                        color = z.accentInk, trackColor = z.track,
                    )
                } else {
                    LinearProgressIndicator(
                        modifier = Modifier.fillMaxWidth().height(6.dp).clip(RoundedCornerShape(3.dp)),
                        color = z.accentInk, trackColor = z.track,
                    )
                }
            }
            val p = s.prepared
            if (p != null && !s.busy && p.head.isFile) {
                Text(
                    stringResource(R.string.zy_prepared, p.name, p.size / (1024 * 1024)),
                    color = z.textSoft, fontFamily = Lexend, fontSize = Design.TYPE_META.sp,
                )
                Action(z, stringResource(R.string.zy_btn_write_again), erases) { write(p, s.mode) }
            }
            s.error?.let { e ->
                Text(
                    stringResource(e.res, *e.args.toTypedArray()),
                    color = z.warning, fontFamily = Lexend, fontSize = Design.TYPE_META.sp,
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(Design.RADIUS_PANEL.dp))
                        .background(z.surface)
                        .border(BorderStroke(Design.FRAME.dp, z.warning), RoundedCornerShape(Design.RADIUS_PANEL.dp))
                        .padding(14.dp),
                )
            }
        }
    }

    /** The step's action: lime with dark text, or warning's color when it erases the card */
    @Composable
    private fun Action(z: ZyColors, text: String, erases: Boolean, enabled: Boolean = true, onClick: () -> Unit) {
        val fill = when {
            !enabled -> z.raised
            erases -> z.warning
            else -> z.accent
        }
        val ink = when {
            !enabled -> z.textDim
            erases -> if (isSystemInDarkTheme()) z.ground else z.surface
            else -> z.onAccent
        }
        Box(
            Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(Design.RADIUS_ROW.dp))
                .background(fill)
                .clickable(enabled = enabled, onClick = onClick)
                .heightIn(min = 52.dp)
                .padding(horizontal = 20.dp),
            contentAlignment = Alignment.Center,
        ) {
            Text(text, color = ink, fontFamily = Lexend, fontWeight = FontWeight.SemiBold, fontSize = Design.TYPE_MENU.sp)
        }
    }

    companion object {
        /** The home, on top of the writer's screens: after a card is written, or to start again */
        fun intent(ctx: Context): Intent =
            Intent(ctx, ZyperHomeActivity::class.java).apply {
                flags = Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP
            }
    }
}
