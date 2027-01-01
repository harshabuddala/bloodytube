# Contributing

Thank you for helping. Small, focused changes are the easiest to review.

## Report a bug

Open an issue and say what you did, what happened and what you expected. Never paste cookies, stream addresses or anything from your account. Security problems go through [SECURITY.md](SECURITY.md) instead.

## Change the code

1. Fork the repository and make a branch.
2. Build it as the [README](README.md#build-from-source) describes.
3. Run the checks:

   ```sh
   blood check
   blood test --skip-tag sound
   python3 scripts/no_comments.py packages
   scripts/test-macos
   ```

   `scripts/test-macos` needs a Mac. On Linux, `scripts/quality` runs the whole set in the dev container.
4. Open a pull request that says what changes for the person using the app. Add a picture if it changes how something looks.

`./out/bloodytube-gui --shot out/shots home stage tube` saves pictures of the screens with sample data. `scripts/live-check` plays a few seconds of a real song without sound, which shows whether YouTube changed something.

## Android Cast tests

With the [Android build tools](README.md#android-1) installed, run `./gradlew :app:testDebugUnitTest` from `android` for the JVM checks.

The [Android Cast workflow](.github/workflows/android-cast.yml) also runs playback tests on pull requests. To run them locally, install Node.js 20 or later, FFmpeg with libx264 and libopus, and Google Chrome. Set `CHROME_BIN` to use a specific Chrome executable. From the repository root run

```sh
blood pkg fetch
cd android
npm ci --prefix cast-test --ignore-scripts
./gradlew :app:assembleDebug :app:testDebugUnitTest -PcastHeadless
```

FFmpeg generates short clips locally. Shaka Player in headless Chrome loads the app's DASH manifests through its HTTP relay and checks decoding, pause, seek and resume for H.264 with AAC or Opus and for both audio formats alone. These tests need no account or YouTube access. Use a physical receiver to check discovery, session transfer and remote controls.

## House rules

- Blood and C code carries no comments; clear names do that job.
- A change in behavior comes with a test.
- Samples in `fixtures` are made up. Never commit real account data, real thumbnails or real covers.
- Keep it light: memory and download size matter here.

By contributing you agree that your work is shared under the [MIT license](LICENSE).
