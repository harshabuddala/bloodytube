# Third-party software

BloodyTube's own code is under the [MIT license](LICENSE). It is built on [Bloodym](https://github.com/gusquadri/bloodym) by Gustavo Quadri, under the same license. The app also contains the following work by others.

| Part | License | Text |
| --- | --- | --- |
| [Blood](https://github.com/anomalyco/blood) runtime and packages | MIT, with its own notices | `assets/licenses` |
| [FFmpeg](https://ffmpeg.org) 9.1, in the Mac and Linux downloads | LGPL 2.1 or later | `FFmpeg-LGPL.txt` in the app, or in `/usr/share/doc/bloodytube` |
| [wgpu-native](https://github.com/gfx-rs/wgpu-native), in the Linux download only | MIT or Apache 2.0 | `linux/wgpu-native-LICENSE.txt` |
| [smear](https://github.com/alecharmon/smear) video decoders | MIT, with its own notices | `vendor/smear` |
| [yt-dlp/ejs](https://github.com/yt-dlp/ejs), with meriyah and astring | Unlicense, ISC and MIT | `assets/solver` |
| [Geist](https://github.com/vercel/geist-font) font | SIL Open Font License 1.1 | `assets/fonts/Geist-OFL.txt` |
| [Grenze Gotisch](https://github.com/Omnibus-Type/Grenze-Gotisch) font | SIL Open Font License 1.1 | `assets/fonts/GrenzeGotisch-OFL.txt` |
| [AndroidX and Jetpack Compose](https://developer.android.com/jetpack/androidx), [Media3](https://github.com/androidx/media), [Coil](https://github.com/coil-kt/coil) and Kotlin coroutines, in the Android app only | Apache 2.0 | In the app, under Settings, Licences |
| [Google Cast SDK](https://developers.google.com/cast/docs/android_sender), in the Android app only | Android Software Development Kit License | [Terms](https://developer.android.com/studio/terms.html) |

## FFmpeg

The Mac app uses unmodified FFmpeg as four separate libraries in `BloodyTube.app/Contents/Frameworks`. The Linux package keeps the same four in `/usr/lib/bloodytube/lib`. The source code is attached to every Mac release next to the download, and `scripts/ffmpeg` is the exact script that builds it. You may replace these libraries with your own build; on a Mac, sign the app again afterwards with `codesign --force --deep --sign - BloodyTube.app`.
