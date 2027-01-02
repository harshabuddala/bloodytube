package app.bloodytube.ui.settings

import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.dp
import app.bloodytube.data.Deed
import app.bloodytube.data.PartKind
import app.bloodytube.data.Settings
import app.bloodytube.ui.Ink
import app.bloodytube.ui.Type

/** What to do with each kind of part that SponsorBlock knows. */
@Composable
internal fun SkipRows(onKind: (PartKind) -> Unit) {
    val web = LocalUriHandler.current
    SwitchRow("Skip sponsors and other parts", "Uses SponsorBlock, where viewers mark them. It is not told which video you watch", Settings.skips)
    val on by Settings.skips.flow.collectAsState()
    if (on) {
        PartKind.entries.forEach { kind -> KindRow(kind) { onKind(kind) } }
        SwitchRow("Count my skips", "Thanks the people who mark parts, but tells SponsorBlock which video you watched", Settings.countSkips)
    }
    PlainRow("About SponsorBlock", "sponsor.ajay.app") { runCatching { web.openUri("https://sponsor.ajay.app") } }
}

@Composable
internal fun DislikeRows() {
    val web = LocalUriHandler.current
    SwitchRow("Show dislikes", "Uses Return YouTube Dislike. It learns which videos you open, and gets your likes and dislikes under a random name", Settings.dislikes)
    PlainRow("About Return YouTube Dislike", "returnyoutubedislike.com") { runCatching { web.openUri("https://returnyoutubedislike.com") } }
}

@Composable
private fun KindRow(kind: PartKind, onPress: () -> Unit) {
    val deed by Settings.deeds.getValue(kind).flow.collectAsState()
    Row(Modifier.fillMaxWidth().clickable(role = Role.Button, onClick = onPress).heightIn(min = 56.dp).padding(horizontal = 20.dp, vertical = 10.dp), Arrangement.spacedBy(14.dp), Alignment.CenterVertically) {
        Box(Modifier.size(12.dp).background(Color(kind.color), CircleShape))
        RowWords(kind.title, deed.title)
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
internal fun DeedSheet(kind: PartKind, onClose: () -> Unit) {
    val setting = Settings.deeds.getValue(kind)
    val now by setting.flow.collectAsState()
    ModalBottomSheet(onClose, containerColor = Ink.Raised) {
        LazyColumn(contentPadding = PaddingValues(bottom = 16.dp)) {
            item("title", "title") { SheetTitle(kind.title, kind.note) }
            items(Deed.entries, { it.key }, { "deed" }) { deed ->
                Row(
                    Modifier.fillMaxWidth().heightIn(min = 56.dp).selectable(deed == now, role = Role.RadioButton) { setting.set(deed); onClose() }.padding(horizontal = 20.dp, vertical = 6.dp),
                    Arrangement.spacedBy(16.dp), Alignment.CenterVertically,
                ) {
                    RadioButton(deed == now, null)
                    Column { Text(deed.title, style = Type.Head); Text(deed.note, style = Type.Small) }
                }
            }
        }
    }
}
