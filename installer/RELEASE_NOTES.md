## FNC Reborn 1.1

- **Last Champion Mode fight:** the boxers and the ring are no longer missing.
  Thanks to @birinightpagode (#40).
- **Fight speed:** fights should no longer run in slow motion when the game drops
  below 60 FPS. F1 now also shows the fight speed. Thanks to @titooo7 (#2).
- **More frame rates:** 165, 180 and 240 FPS in Settings > DISPLAY. Thanks to
  @HonzoNebro (#20).
- **Linux:** fixes for building the recompiler on a Linux PC. Thanks to
  @HonzoNebro (#19).
- **Building the game** uses less memory, so it should no longer run out on PCs
  with 16 GB of RAM. It can take a little longer.
- **Crash reports** now also cover crashes where the game stops itself.

Known issue: the last Champion Mode fight crashed once while testing, right after
skipping the cutscene before it. If that happens to you, please open an issue and
attach `FNCReborn_crash.txt` from the `dist` folder.

## Install or update

1. Download **FNCReborn-Setup.exe** below and run it.
2. New install: choose your Fight Night Champion (Xbox 360) disc image (.iso)
   or game folder and an install folder, then press **Install**.
   Update: choose your FNC Reborn folder and press **Update**. Only what
   changed is rebuilt; your saves and settings are kept.

Setup downloads everything else it needs (about 2.5 GB of build tools, kept
in the install folder; no Visual Studio needed). The first build takes 15-60
minutes depending on your CPU. Avoid installing inside a OneDrive folder;
syncing can break the build.
