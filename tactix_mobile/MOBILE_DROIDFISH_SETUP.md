# Tactix Artist 3.0 — Mobile / DroidFish Setup Guide

Because DroidFish runs on Android (ARM64/ARMv7) rather than desktop Linux (`x86_64`), you need an Android binary built with either the **Android NDK** (in Colab/Codespaces) or **Termux** (directly on your phone).

Artist 3.0 is already mobile-safe by default:
- `Hash` defaults to `64 MB` (can be lowered to `16`–`32 MB` on older phones)
- `Threads` defaults to `1`
- `Use NNUE` defaults to `false` (no external file required to run)
- `Artist Mode=true`, `Creativity Window=45`, `Sacrifice Hunger=80`, `Prefer Underpromotions=true`, `Sharp Openings=true`, `Quiet Brilliance=true` are built-in defaults

---

## Option 1: Build in Google Colab / Codespaces (Android NDK)

1. Upload `tactix_artist_mobile_droidfish.zip` to your Colab/Codespaces terminal and run:
   ```bash
   unzip -q tactix_artist_mobile_droidfish.zip -d tactix_mobile
   cd tactix_mobile
   bash scripts/build_android_ndk.sh
   ```
2. Download `android_out/tactix-artist-arm64` (for almost all modern Android phones; use `tactix-artist-armv7` only for very old 32-bit devices).

---

## Option 2: Build directly on your phone (Termux)

1. Install **Termux** from F-Droid.
2. Run:
   ```bash
   pkg update && pkg install -y clang make unzip
   termux-setup-storage
   unzip ~/storage/downloads/tactix_artist_mobile_droidfish.zip -d tactix_mobile
   cd tactix_mobile
   bash scripts/build_termux.sh
   ```
3. This produces `tactix-artist-android` right on your phone.

---

## Installing into DroidFish

1. Copy the compiled binary (`tactix-artist-arm64` or `tactix-artist-android`) into:
   ```
   Internal Storage/DroidFish/uci/
   ```
2. Open **DroidFish** → **Menu** → **Manage Chess Engines** → **Select Engine** → **tactix-artist-arm64**.
3. Wait a moment for DroidFish to load the UCI options, then play!

### Android 10+ Permission Note
Modern Android versions block executing binaries placed directly in shared `/sdcard/DroidFish/uci/` storage on some devices. If DroidFish gives a *Permission denied* error:
- On DroidFish, use **Manage Chess Engines → External Engine** if available, **or**
- Use a chess GUI that supports Termux/SAF execution directly (like **Chess for Android** / **Acid Ape Chess** / **En Croissant** / Termux CLI), or check your DroidFish version's storage notes on importing `uci` binaries into the app's private directory.

*(Optional)* If you want to enable NNUE inside DroidFish, copy `tactix_v2.nnue` to your phone, set `EvalFile` to its full path, and turn `Use NNUE` to `true`. Note that Artist 3.0's `~2,800` creative play in our tests ran with `Use NNUE=false` (default).
