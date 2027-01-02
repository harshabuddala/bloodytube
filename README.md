https://github.com/user-attachments/assets/b81a98ff-a4c3-4892-9982-f49cdd74d5ab

<h1 align="center"><img src="docs/images/logo.png" width="72" alt=""><br>BloodyTube</h1>

<p align="center"><b>YouTube and YouTube Music in one small, fast app.</b><br>No browser, no Electron, and a lot of blood.</p>

<p align="center">
  <a href="https://github.com/harshabuddala/bloodytube/releases/latest"><img src="https://img.shields.io/badge/Android-9%2B-e0122f?style=for-the-badge&logo=android&logoColor=white" alt="Android 9 or newer"></a>
  <a href="https://github.com/harshabuddala/bloodytube/releases/tag/mac-v1.0.0"><img src="https://img.shields.io/badge/macOS-15%2B-e0122f?style=for-the-badge&logo=apple&logoColor=white" alt="macOS 15 or newer"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-e0122f?style=for-the-badge" alt="MIT license"></a>
  <a href="https://blood-lang.org"><img src="https://img.shields.io/badge/written_in-Blood-e0122f?style=for-the-badge" alt="Written in Blood"></a>
</p>

<p align="center">
  <a href="https://github.com/harshabuddala/bloodytube/releases/latest/download/BloodyTube.apk"><b>Download for Android</b></a> &nbsp;·&nbsp;
  <a href="https://github.com/harshabuddala/bloodytube/releases/download/mac-v1.0.0/BloodyTube.dmg"><b>Download for Mac</b></a> &nbsp;·&nbsp;
  <a href="#build-from-source"><b>Build it yourself</b></a>
</p>

![BloodyTube on a laptop and a phone](docs/images/devices.jpg)

## What it does

| | |
| --- | --- |
| **Videos** | Home, search with filters, channels, playlists, comments, chapters, captions, speed and quality |
| **Shorts** | A full-height player with comments and description beside it |
| **Live streams** | Up to 1080p, with a bar to go back in time |
| **Music** | Your YouTube Music home, playlists and likes, with lyrics that follow the song |
| **Downloads** | Videos and songs kept on your device, in separate sections |
| **Picture in picture** | Keep watching in a corner while you do something else |
| **Sign in, or don't** | Works as a guest. Signed in, you get your own playlists and subscriptions |
| **Small** | The Mac download is about 7 MB and the Android one about 8 MB |

## Screenshots

![The home page, floating in a dark studio](docs/images/home.jpg)

| Watch | Now Playing |
| --- | --- |
| ![The video player with recommendations beside it](docs/images/watch.jpg) | ![A record turns beside the lyrics while sparks fly off the screen](docs/images/record.jpg) |

| Music | Downloads |
| --- | --- |
| ![The music home page](docs/images/music.jpg) | ![Videos kept on the computer, in playlists](docs/images/downloads.jpg) |

![Shorts, a playlist with its lyrics, and the command palette](docs/images/shorts-lyrics-search.jpg)

![The Android app: search suggestions, results and search filters](docs/images/phone.jpg)

These pictures show the app's own screens, placed in a 3D studio. Their videos, covers, songs and names are samples made for this page.

## Install

### Android

1. On your phone, download [BloodyTube.apk](https://github.com/harshabuddala/bloodytube/releases/latest/download/BloodyTube.apk).
2. Open the file and allow the installation.

It needs Android 9 or newer on a 64-bit phone. After that the app tells you when a new version is out and installs it for you.

### Mac

<img src="docs/images/installer.jpg" width="440" align="right" alt="The installer window: drag BloodyTube onto Applications">

1. Download [BloodyTube.dmg](https://github.com/harshabuddala/bloodytube/releases/download/mac-v1.0.0/BloodyTube.dmg) and open it.
2. Drag **BloodyTube** onto **Applications**.
3. Open BloodyTube. The first time, macOS says it cannot check the app. Close that message.
4. Go to **System Settings → Privacy & Security**, scroll down, and press **Open Anyway** next to BloodyTube. You do this once.

It needs macOS 15 or newer on a Mac with Apple silicon.

**Why the warning?** Apple removes it only for developers who pay for a yearly membership, and this is a free project without one. If you would rather not trust a download, compare its checksum with the one on the release page, or [build it from source](#build-from-source).

<br clear="right">

### Windows

There is no ready-made download yet. [Build it from source](#windows-1) on Windows 10 or 11 with a 64-bit Intel or AMD processor. Guest mode is the default. An optional sign-in helper adds experimental account support.

### Linux

There is no ready-made download yet. [Build it from source](#linux-1), which also covers the version for the terminal. Linux and Windows get less testing than Android and the Mac.

## YouTube and Music side by side

![The YouTube and Music switch, with blood running from one side to the other](docs/images/switch.jpg)

The desktop app opens on YouTube. The **YouTube | Music** switch at the top right, or `Y`, goes to the other side. Each side keeps its place, and a song plays on until you start a video. Going back to Music picks the song up where it stopped.

- Recommendations grow from what you watch here. History, likes, subscriptions and the autoplay choice stay on your computer, in `~/.config/bloodytube/youtube.json` (`%APPDATA%\bloodytube\youtube.json` on Windows).
- One sign in serves both sides. Signed in, the left column of the YouTube side lists your playlists and subscribed channels. `guide_rows` in `settings.json` sets how many show before "Show more".
- Signed in, likes and subscriptions are also sent to your account. What you watch here is not added to YouTube's own history.
- The gear on the picture holds speed, quality, captions, loop and autoplay. Hold `Space` or the mouse button on the picture to play at double speed; let go to return.
- Times in a description or a comment jump to that moment, and three or more of them in the description become chapters.
- A dislike is kept on your computer only.
- Live streams play up to 1080p. `LIVE` is red at the newest moment; drag the bar to go back as far as the channel allows, and press `LIVE` to return. They cannot be downloaded.

| Key | On a video |
| --- | --- |
| `Space` / `K` | Play / pause; hold `Space` for double speed |
| `←` / `→`, `J` / `L` | 5 or 10 seconds back / forward |
| `↑` / `↓`, `M` | Volume / mute |
| `0` to `9`, `Home` / `End` | Jump to that tenth, the start or the end |
| `Shift` `>` / `<` | Faster / slower |
| `C` | Captions |
| `N`, `Shift` `N` | Next video |
| `I` | Picture in picture |
| `T` / `F` | Theatre / full screen |
| `/` | Search |

### Settings

The gear in the header, or `⌘,` (`Ctrl+,`), opens the settings. They are kept in `~/.config/bloodytube/settings.json`, or `%APPDATA%\bloodytube\settings.json` on Windows, which is read on each start. The file holds the keys, the window size, the tallest video to fetch (`tallest_video`), whether the video chip is used, and:

- `start_side`: `"youtube"` or `"music"`, the side the app opens on.
- `blood_effects`: `false` stops the dripping blood on the switch and the logo. It also stops with `low_memory` and with the Mac's Reduce Motion or with animation effects off in Windows.
- `skip_seconds`: how far the left and right arrow keys jump, on both sides.
- `hover_previews`: `false` stops the short silent preview of the video under the pointer.
- `low_memory`: keeps fewer pictures and turns the previews off.
- `equalizer`, `bass_boost`, `reverb`, `stereo`, `night_mode`: the sound settings. The Sound and Equalizer tabs of the settings set them.
- `check_updates`: looks for a new version on GitHub. It works only in a build that includes the updater; the download here does not. The Windows installer has its own tick box for this.

## Speed

Measured on an Apple M4 with `scripts/perf-desktop`, the middle of three runs:

| | |
| --- | --- |
| Start the app, draw the home page and save a picture of it | 103 ms |
| First sound of a song, from a server 40 ms away | 53 ms |
| Engine stopped after a skip or stop | 0.13 ms |
| Jump to another part of the song, from the same server | 122 ms |
| Memory while opening, at its highest | 116 MB |

The test uses local samples and a simulated sound device, so YouTube's response time and the delay of your speakers come on top.

## The audio engine

BloodyTube does not hand playback to a browser or a media player. Its engine is under 2,000 lines of C: FFmpeg decodes, and everything around it is written for streaming music.

- **Plays early, then reads ahead.** Sound starts while the song is still arriving. After that it keeps up to 2 MB ready, about a minute at Premium's 256 kbps.
- **Looks up the next song early**, so its address is ready when this one ends.
- **Survives a bad network.** A lost connection resumes at the exact byte with growing pauses between tries, while the music already loaded keeps playing.
- **Survives a lost speaker.** If the sound output fails, it opens the output again and replays from the last moment you heard.
- **Never waits for the network to obey.** Pause, skip and seek interrupt whatever it is doing.
- **Keeps honest time.** The clock subtracts the delay of your sound device, so lyrics match what you hear.

It plays straight to AudioToolbox on the Mac, WASAPI on Windows and PulseAudio or PipeWire on Linux. The tests break streams, stall servers and take sound devices away on purpose.

## Build from source

The Mac, Windows and Linux apps are written in [Blood](https://blood-lang.org) `0.0.29`. The Android app has its own interface in Kotlin and shares the Blood code that talks to YouTube.

### Mac

Install Blood, the Xcode Command Line Tools and FFmpeg (`brew install ffmpeg`), then:

```sh
blood build gui.main --opt 3 -o out/bloodytube-gui && ./out/bloodytube-gui
blood build bloodytube.main --opt 3 -o out/bloodytube && ./out/bloodytube
```

The first line is the desktop app, the second the terminal one. Signing in needs the packaged app: `scripts/package-macos` makes `out/BloodyTube.dmg`, the same installer as the download.

### Windows

Install these, then open Git Bash in the repository:

- Blood
- the Visual Studio Build Tools with **Desktop development with C++**
- [LLVM](https://github.com/llvm/llvm-project/releases), with its `bin` folder on your `PATH`
- [Git for Windows](https://gitforwindows.org)

```sh
scripts/ffmpeg-windows
powershell.exe -NoProfile -File scripts/signin-windows.ps1 -Test
blood build gui.main --opt 3 -o out/bloodytube-gui && ./out/bloodytube-gui
blood build bloodytube.main --opt 3 -o out/bloodytube && ./out/bloodytube
```

The first line builds FFmpeg with only the codecs the app needs and puts its DLLs (about 6 MB) next to the apps. The first run takes a few minutes; later runs reuse that build. Keep the DLLs with the apps if you move them to another folder.

The second line builds the optional sign-in helper with the .NET Framework compiler and tests it with synthetic data. It needs Google Chrome, Microsoft Edge or Brave. Keep `bloodytube-signin.exe` alongside the desktop app. Skip this step for a guest-only build.

`VERSION=1.0.0 scripts/package-windows` makes `out/BloodyTube-Setup.exe`, an installer with everything the app needs. The first time it also downloads [Inno Setup](https://jrsoftware.org/isinfo.php) into `out`. The installer needs no administrator rights and installs for the current user only. The installed app looks for new releases on GitHub unless you untick that while installing. Running a newer one updates the app. Removing the app in Windows' settings keeps your settings, history, downloads and saved session, so sign out first if you want the session gone. The installer is not signed, so Windows may warn about it when it was downloaded.

Choose **Sign in** and sign in to Google in the browser window that opens. It uses a temporary profile, separate from your own browsing, and closes when YouTube Music appears. If it stays open after you have signed in, close it yourself. Closing it earlier cancels. The temporary profile is then deleted. The session is encrypted for the current Windows user and restored on startup for up to 30 days. YouTube can revoke it earlier. Either way the account section then says that the session expired. Signing out removes the saved session from this PC; to end it at Google as well, use **Your devices** in your Google account.

### Android

Install Blood, Android Studio and the Android NDK `27.1.12297006`, then:

```sh
cd android
./engine.sh
./gradlew :app:assembleRelease
```

The app lands in `android/app/build/outputs/apk/release`. It is signed with your own debug key, so remove the published app from your phone before you install yours.

### Linux

The dev container has everything needed:

```sh
devcontainer up --workspace-folder .
devcontainer exec --workspace-folder . blood build gui.main --opt 3 -o out/bloodytube-gui
devcontainer exec --workspace-folder . ./out/bloodytube-gui
```

Use `bloodytube.main` and `out/bloodytube` for the terminal version.

Signing in needs `bloodytube-signin` next to the desktop app, and a desktop session with a keyring, so run the app outside the container. Premium's 256 kbps streams need `bloodytube-unlock` next to it too:

```sh
sudo apt install python3-gi gir1.2-gtk-3.0 gir1.2-webkit2-4.1 gir1.2-secret-1
install -m 755 linux/bloodytube-signin linux/bloodytube-unlock out/
./out/bloodytube-gui
```

The package names are for Ubuntu and Debian. The session is kept in your keyring. Without `bloodytube-signin` the app opens as a guest.

If [yt-dlp](https://github.com/yt-dlp/yt-dlp) is installed, BloodyTube falls back to it for songs it cannot open itself.

### Try it offline

`--demo fixtures` opens either interface with sample data. `./out/bloodytube --search "clair de lune"` prints search results and exits.

## Keys

In the desktop app, `⌘` on a Mac is `Ctrl` on Windows and Linux:

| Key | Action |
| --- | --- |
| `⌘K` / `⌘L` | Command palette / search |
| `⌘1` / `⌘2` | Home / Liked Songs |
| `⌘[` / `⌘]` | Back / forward |
| `I` | Now Playing page |
| `Q` / `L` | Queue / lyrics drawer |

On Windows, `Alt+←` / `Alt+→` and a mouse's back and forward buttons also go back and forward. `F11` is full screen, `Esc` leaves it, and `Ctrl+F` searches. Media keys, the media panel, the lock screen and the buttons under the taskbar preview control what plays, and the taskbar button shows how far it is. The screen stays on while a video plays. When other windows hide the app completely, or the PC is locked, the picture stops after ten seconds and the sound goes on. Opening the app again brings up the copy that is already running. The window opens where you left it; a new `window_width` or `window_height` in the settings counts again once.

`Space`, `N`, `P`, `S`, `R`, `M`, `F` and `B` work as in the terminal:

| Key | Action |
| --- | --- |
| `Ctrl+K` | Command palette |
| `/` | Search YouTube Music |
| `j` / `k` or `↑` / `↓` | Move selection |
| `Enter` | Play the selected track, or open the selected playlist, album or artist |
| `Esc` | Close the search box or palette, or go back to Home |
| `Space` | Play / pause |
| `n` / `p` | Next / previous track |
| `←` / `→` | Seek ±5s |
| `+` / `-` / `m` | Volume ±5% / mute |
| `s` / `r` | Shuffle / repeat |
| `f` / `F` | Like current / selected track |
| `a` | Add selected track to queue |
| `1` / `3` | Home / Liked |
| `P` / `Q` / `L` | Now Playing / Queue / Lyrics drawer |
| `b` | Compact sidebar |
| `q` | Quit |

## Contributing

Bug reports, ideas and pull requests are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md), and see [how the parts fit together](docs/architecture.md). Please report security problems [privately](SECURITY.md).

## Credits

BloodyTube is inspired by and built on **[Bloodym](https://github.com/gusquadri/bloodym)**, the YouTube Music player by **[Gustavo Quadri](https://github.com/gusquadri)**. The audio engine, the music side and the blood come from there. Thank you, Gustavo.

It also stands on [Blood](https://github.com/anomalyco/blood), [FFmpeg](https://ffmpeg.org), [smear](https://github.com/alecharmon/smear), [yt-dlp/ejs](https://github.com/yt-dlp/ejs), and the fonts [Geist](https://github.com/vercel/geist-font) and [Grenze Gotisch](https://github.com/Omnibus-Type/Grenze-Gotisch). [THIRD-PARTY.md](THIRD-PARTY.md) has the full list with licenses.

<p align="center"><img src="docs/images/title.jpg" alt="BloodyTube. Written in Blood. Free. Open source."></p>

## License

[MIT](LICENSE): free to use, change and share, as long as the copyright notice stays.

## Not affiliated with YouTube

BloodyTube is an independent project. It is not made, endorsed or supported by YouTube or Google, and YouTube and YouTube Music are trademarks of Google LLC. It uses YouTube's private interfaces, which can change or stop working at any time. Using it may go against YouTube's terms of service, so decide for yourself. Download only what you have the right to keep, and support the people whose work you enjoy.
