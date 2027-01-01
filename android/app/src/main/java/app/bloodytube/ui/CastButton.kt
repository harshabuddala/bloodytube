package app.bloodytube.ui

import androidx.annotation.OptIn
import androidx.compose.material3.LocalContentColor
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.ui.graphics.Color
import androidx.media3.cast.MediaRouteButton
import androidx.media3.cast.rememberMediaRouteButtonState
import androidx.media3.common.util.UnstableApi

@OptIn(UnstableApi::class)
@Composable
internal fun CastButton(connected: Boolean, onChoosing: (Boolean) -> Unit = {}) {
    val state = rememberMediaRouteButtonState()
    // Keep the picker in composition even if playback would normally hide the controls.
    DisposableEffect(state.isPickerVisible) {
        onChoosing(state.isPickerVisible)
        onDispose { onChoosing(false) }
    }
    CompositionLocalProvider(LocalContentColor provides if (connected) Ink.Bright else Color.White) {
        MediaRouteButton(state = state)
    }
}
