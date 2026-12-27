# Changelog

## 1.2.0

- Title music now plays at its last saved volume during **Press Any Button**. A setting of zero keeps it silent.
- Sound effects, including the confirmation sound, now follow their own volume setting. Voice volume is unchanged.
- Fixed full-volume playback when returning to the title screen with `open LV_Title`.
- QuietTitle remembers both levels in `audio.ini` using the loaded profile, so temporary fades never change the remembered settings. The mod leaves your save untouched.

**First launch after installing or upgrading**

If there is no `audio.ini`, music and effects stay silent until the game loads your profile. Future launches use the remembered levels immediately.

## 1.1.0

- Integrated QuietTitle. Title music stays silent on the first **Press Any Button** screen, even when the game starts at full music volume.
- Fixed the brief burst of music after pressing a button when music is set to 0%. The mod keeps the track paused while the game loads your volume setting.
- Added `QuietTitle=true` to `config.ini`. Set it to `false` to keep the visual effects and use the original startup audio. Existing configs default to enabled.

**Upgrading from standalone QuietTitle** — Disable the standalone mod before launching. The fix is now included in the DLL.

## 1.0.0

- Added mouse parallax, optional right-stick control, idle drift, breathing zoom and an entrance animation for the title background.
