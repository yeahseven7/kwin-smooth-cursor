# Smooth Cursor for KWin 6.8+

A native C++ KWin effect that brings the spring-driven cursor movement, directional rotation, click bounce, and radial click sparks of [danMoksh/smooth-cursor](https://github.com/danMoksh/smooth-cursor) to KDE Plasma.

## Overview and attribution

This project is a KWin port inspired by the upstream **GNOME Shell extension** [danMoksh/smooth-cursor](https://github.com/danMoksh/smooth-cursor). It follows the upstream spring physics model and interaction behaviour, while replacing GNOME Shell APIs with KWin's compositor-native interfaces.

The custom cursor and spark rays are rendered as KWin `ImageItem` objects in `WorkspaceScene::overlayItem()`. This uses KWin's scene renderer rather than a private OpenGL drawing path. The native pointer is hidden and restored through `effects->hideCursor()` / `effects->showCursor()`, allowing the effect to work with KWin's Wayland and X11 compositor backends.

The project is licensed under GPL-3.0-or-later. The upstream project is credited as the source of the cursor artwork and physics/interaction design; this repository contains the native KWin implementation.

## Features

- Spring-damped pointer tracking with a 7 ms timer interval (approximately 143 Hz while animation is active).
- Movement-based velocity estimation and directional cursor rotation.
- Optional rotation reset after pointer movement stops.
- Click bounce scaling, with configurable spring parameters and extra scale.
- Radial click sparks with configurable colour, count, size, radius, and duration.
- SVG cursor artwork by default, with custom SVG or Qt-supported raster image paths.
- Native cursor visibility control; the native cursor remains visible by default until explicitly disabled.

## Quick install

Run the installer directly from GitHub. It is non-interactive by default and hides the native hardware cursor:

```sh
curl -fsSL https://raw.githubusercontent.com/yeahseven7/kwin-smooth-cursor/main/install.sh | bash
```

To keep the native hardware cursor visible:

```sh
curl -fsSL https://raw.githubusercontent.com/yeahseven7/kwin-smooth-cursor/main/install.sh | bash -s -- --keep-cursor
```

To uninstall the effect:

```sh
curl -fsSL https://raw.githubusercontent.com/yeahseven7/kwin-smooth-cursor/main/install.sh | bash -s -- --uninstall
```

The script detects Fedora, Arch-based, and Debian/Ubuntu-based distributions, installs build dependencies, builds and installs the effect, then enables it. `--hide-cursor` explicitly selects the default cursor-hiding behaviour; `--keep-cursor` leaves the native pointer visible. The installer does not ask a cursor-preference question. `sudo` may still request authentication depending on your system configuration. The uninstall option disables the effect, resets native cursor hiding, unloads it when possible, and removes its installed plugin and data files.

## Build dependencies

### Fedora 45+ (KDE Plasma 6.8+)

```sh
sudo dnf install -y cmake extra-cmake-modules gcc-c++ kwin-devel qt6-qtbase-devel qt6-qtsvg-devel kf6-kconfig-devel kf6-kcoreaddons-devel libdrm-devel libepoxy-devel
```

### Arch Linux (KDE Plasma 6)

```sh
sudo pacman -S --needed cmake extra-cmake-modules gcc kwin qt6-base qt6-svg kconfig kcoreaddons
```

## Build, install, and enable

From the repository root:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && sudo cmake --install build
```

Enable the effect and its custom cursor visibility setting:

```sh
kwriteconfig6 --file kwinrc --group Plugins --key smoothcursorEnabled true
kwriteconfig6 --file kwinrc --group Effect-smoothcursor --key HideNativeCursor true
```

**Log out of Plasma and log back in after installing or updating.** KWin loads effect shared libraries into the running `kwin_wayland` / `kwin_x11` process; a fresh compositor process ensures it loads the newly installed `.so` rather than retaining an older in-memory build.

To check whether KWin loaded the effect:

```sh
qdbus-qt6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded smoothcursor
```

To reload configuration after changing settings:

```sh
qdbus-qt6 org.kde.KWin /Effects reconfigureEffect smoothcursor
```

## Configuration reference

Settings are stored in `~/.config/kwinrc` under the `[Effect-smoothcursor]` group. Defaults and supported ranges are clamped by the effect.

| Key | Default | Description |
|---|---:|---|
| `HideNativeCursor` | `false` | Hide KWin's native pointer after the overlay is available. |
| `CursorSize` | `50` | Logical cursor image size in pixels. |
| `SpringDamping` | `45` | Position spring damping. |
| `SpringStiffness` | `400` | Position spring stiffness. |
| `SpringMass` | `1` | Position spring mass. |
| `BounceDamping` | `25` | Click-scale spring damping. |
| `BounceStiffness` | `500` | Click-scale spring stiffness. |
| `BounceMass` | `1` | Click-scale spring mass. |
| `RotateOnMove` | `true` | Rotate the cursor according to pointer movement direction. |
| `RotateResetOnStop` | `false` | Return the cursor to an upright orientation after movement stops. |
| `RotationSensitivity` | `0.15` | Minimum pointer velocity (pixels per millisecond) for movement rotation/scale response. |
| `ExtraScale` | `1.0` | Multiplier applied to the click-press scale target. |
| `SparkColor` | `#ffffff` | Click spark colour, as a Qt colour string. |
| `SparkSize` | `25` | Initial spark ray length in pixels. |
| `SparkRadius` | `45` | Outward spark travel distance in pixels. |
| `SparkCount` | `8` | Number of rays emitted per click. Set to `0` to disable sparks. |
| `SparkDuration` | `400` | Spark lifetime in milliseconds. |
| `CustomCursorPath` | *(empty)* | Optional path to a custom SVG or image supported by Qt's image readers. |

Example:

```ini
[Effect-smoothcursor]
HideNativeCursor=true
CursorSize=50
SpringDamping=45
SpringStiffness=400
SpringMass=1
BounceDamping=25
BounceStiffness=500
BounceMass=1
RotateOnMove=true
RotateResetOnStop=false
RotationSensitivity=0.15
ExtraScale=1.0
SparkColor=#ffffff
SparkSize=25
SparkRadius=45
SparkCount=8
SparkDuration=400
CustomCursorPath=
```

Apply configuration changes without restarting KWin:

```sh
qdbus-qt6 org.kde.KWin /Effects reconfigureEffect smoothcursor
```

## Implementation notes

- Position springs use the upstream explicit integration model: `force = -stiffness * (value - target) - damping * velocity`, followed by acceleration, velocity, and position updates.
- Rotation is derived from pointer velocity and accumulates wrapped angle differences; the optional upright reset uses a 150 ms idle delay.
- A left-button press targets `0.7 * ExtraScale`; release targets `1.0`. Pointer movement above the configured sensitivity briefly targets `0.95` scale.
- Spark rays use quadratic ease-out expansion and fade over their configured lifetime. Their scene Z-order is below the cursor overlay so the rays do not cover the pointer tip.
- The animation timer runs only while springs or sparks are active; it stops when the effect settles.
- This effect supplies one custom cursor graphic. It does not dynamically replace the graphic for text, resize, or other application cursor shapes.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
