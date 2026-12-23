# X4C dessen apps

Clock, calendar, weather, a Today dashboard, and 2048 for an Xteink X4C running CrossPoint with dessen enabled.

These are sandboxed RISC-V apps. Copy each plugin folder onto the SD card; the firmware does not need a rebuild.

## Apps

| Folder | What it does |
|---|---|
| `clock` | Local time, date, seconds, battery. Confirm refreshes. |
| `calendar` | Month grid. Prev/Next change month, Confirm jumps to today. |
| `weather` | Open-Meteo forecast. On first launch the reader asks for a location. |
| `glance` | Clock, calendar and weather on one screen. Can be chosen as Home Launcher. |
| `2048` | Slide tiles with Up/Down and Left/Right. Confirm starts a new game. |

Weather location:

1. Open **Weather**.
2. Type a city name, for example `Hyderabad`, or coordinates as `lat,lon`, for example `17.38,78.48`.
3. Confirm **Refresh** to fetch again. Choose **Location** or hold Confirm to change it.

The Today screen uses the same saved location. Choose **Place** to enter it there.

## Build

Needs `dessen/` and `freeink-sdk/` next to this Makefile, Python 3, a C++17 compiler, and PlatformIO's RISC-V GCC.

```sh
git clone https://github.com/Free-Ink/dessen.git
git clone https://github.com/Free-Ink/freeink-sdk.git
git -C freeink-sdk checkout 9d5bba3ef02a1c35363ecadbb50ad0e1ac279653
make runner
make test
make sd
```

`make sd` writes `build/sd/plugins/<app>/` with `app.bin` and `manifest.json`.

## Install on the X4C

1. Enable **Settings → Connectivity → Plugins**.
2. Open **File Transfer → USB Drive** and copy each folder into `/plugins/` on the card.
3. Open **Home → Plugins**.
4. Hold Back for one second to leave an app.

To use Today as the home screen, choose it under **Settings → Display → Home Launcher**.

Hold Back leaves a home launcher as well.
