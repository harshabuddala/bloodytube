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

   `scripts/test-macos` needs a Mac. On Windows, write `python` instead of `python3`, and run `scripts/test-windows` in Git Bash in place of `blood test`; it runs the C checks and the tests. On Linux, `scripts/quality` runs the whole set in the dev container.
4. Open a pull request that says what changes for the person using the app. Add a picture if it changes how something looks.

`./out/bloodytube-gui --shot out/shots home stage tube` saves pictures of the screens with sample data. `scripts/live-check` plays a few seconds of a real song without sound, which shows whether YouTube changed something.

## House rules

- Blood and C code carries no comments; clear names do that job.
- A change in behavior comes with a test.
- Samples in `fixtures` are made up. Never commit real account data, real thumbnails or real covers.
- Keep it light: memory and download size matter here.

By contributing you agree that your work is shared under the [MIT license](LICENSE).
