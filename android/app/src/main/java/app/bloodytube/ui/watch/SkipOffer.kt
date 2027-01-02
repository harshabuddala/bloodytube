package app.bloodytube.ui.watch

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.rounded.Undo
import androidx.compose.material.icons.rounded.SkipNext
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import app.bloodytube.play.Marks
import app.bloodytube.play.Now
import app.bloodytube.play.Skips
import app.bloodytube.ui.Type
import app.bloodytube.ui.press
import kotlinx.coroutines.delay

private const val OFFER_MS = 6000L

/** A button to skip the part that plays, or to take back a skip. The offer goes after a while and comes back with the [controls]. */
@Composable
internal fun SkipOffer(now: Now, controls: Boolean, modifier: Modifier) {
    val all by Skips.marks.collectAsState()
    val marks = if (all.id == now.item?.id) all else Marks()
    var fresh by remember { mutableStateOf(true) }
    LaunchedEffect(marks.ask) { fresh = true; delay(OFFER_MS); fresh = false }
    val skipped = marks.skipped
    val ask = marks.ask
    when {
        skipped != null -> Offer("Skipped: ${skipped.kind.title}", Icons.AutoMirrored.Rounded.Undo, "Play it after all", modifier, true, Skips::undo)
        ask != null -> Offer("Skip: ${ask.kind.title}", Icons.Rounded.SkipNext, "Skip", modifier, fresh || controls, Skips::skip)
    }
}

@Composable
private fun Offer(words: String, icon: ImageVector, does: String, modifier: Modifier, shown: Boolean, onPress: () -> Unit) {
    AnimatedVisibility(shown, modifier, fadeIn(tween(140)), fadeOut(tween(200))) {
        Box(Modifier.heightIn(min = 48.dp).semantics { liveRegion = LiveRegionMode.Polite }.press(does, 0.95f, onPress), Alignment.Center) {
            Row(Modifier.clip(CircleShape).background(Color.Black.copy(alpha = 0.72f)).padding(horizontal = 14.dp, vertical = 8.dp), Arrangement.spacedBy(6.dp), Alignment.CenterVertically) {
                Text(words, Modifier.widthIn(max = 170.dp), style = Type.Label, color = Color.White, maxLines = 1, overflow = TextOverflow.Ellipsis)
                Icon(icon, null, Modifier.size(20.dp), Color.White)
            }
        }
    }
}
