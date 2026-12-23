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
- Native cursor visibility control.
- A native KDE Plasma 6 System Settings KCM with sliders, spin boxes, checkboxes, a color picker, and a custom cursor file browser.

## Quick install

Run the installer directly from GitHub. It is non-interactive by default and hides the native hardware cursor:

```sh
curl -fsSL https://raw.githubusercontent.com/yeahseven7/kwin-smooth-cursor/main/install.sh | bash
```

To keep the native hardware cursor visible:

```sh
curl -fsSL https://raw.githubusercontent.com/yeahseven7/kwin-smooth-cursor/main/install.sh | bash -s -- --keep-cursor
```

To uninstall the effect and its System Settings module:

```sh
curl -fsSL https://raw.githubusercontent.com/yeahseven7/kwin-smooth-cursor/main/install.sh | bash -s -- --uninstall
```

The script detects Fedora, Arch-based, and Debian/Ubuntu-based distributions, installs build dependencies, builds and installs both plugins, then enables the effect. `--hide-cursor` explicitly selects the cursor-hiding behaviour; `--keep-cursor` leaves the native pointer visible. The installer does not ask a cursor-preference question. `sudo` may still request authentication depending on your system configuration. The uninstall option disables the effect, resets native cursor hiding, unloads it when possible, and removes both plugin libraries and the bundled cursor data.

## System Settings configuration

After installing and logging back into Plasma, open **System Settings → Window Management → Desktop Effects**. The configure gear next to **Smooth Cursor** opens the native **Smooth Cursor Settings** KCM. All effect options are available there, including cursor visibility and size, rotation, both spring systems, spark appearance, and the custom cursor image path.

Press **Apply** or **OK** to save settings to `~/.config/kwinrc` under `[Effect-smoothcursor]`. The KCM refreshes its `kwinrc` configuration before loading, writes the effect group, and synchronizes the file to disk before asking KWin to reconfigure the `smoothcursor` effect over session D-Bus. This ensures the compositor reloads the saved values rather than a stale in-memory snapshot. The Desktop Effects page manages whether the effect is enabled in the separate `[Plugins]` group; toggling or applying that page should not reset `[Effect-smoothcursor]` values.

## Build dependencies

### Fedora 45+ (KDE Plasma 6.8+)

```sh
sudo dnf install -y cmake extra-cmake-modules gcc-c++ kwin-devel qt6-qtbase-devel qt6-qtsvg-devel kf6-kconfig-devel kf6-kcoreaddons-devel kf6-kcmutils-devel kf6-kconfigwidgets-devel kf6-kwidgetsaddons-devel libdrm-devel libepoxy-devel
```

### Arch Linux (KDE Plasma 6)

```sh
sudo pacman -S --needed cmake extra-cmake-modules base-devel kwin qt6-base qt6-svg kconfig kcoreaddons kcmutils kconfigwidgets kwidgetsaddons
```

### Debian / Ubuntu

```sh
sudo apt-get install -y cmake extra-cmake-modules build-essential kwin-dev qt6-base-dev qt6-svg-dev libkf6config-dev libkf6coreaddons-dev libkf6kcmutils-dev libkf6configwidgets-dev libkf6widgetsaddons-dev
```

## Build, install, and enable

From the repository root:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && sudo cmake --install build
```

Enable the effect and its native cursor visibility setting:

```sh
kwriteconfig6 --file kwinrc --group Plugins --key smoothcursorEnabled true
kwriteconfig6 --file kwinrc --group Effect-smoothcursor --key HideNativeCursor true
```

**Log out of Plasma and log back in after installing or updating.** KWin loads effect shared libraries into the running `kwin_wayland` / `kwin_x11` process; a fresh compositor process ensures it loads the newly installed effect library. The KCM can be opened from System Settings after installation.

To check whether KWin loaded the effect:

```sh
qdbus-qt6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded smoothcursor
```

To reload configuration after changing settings outside the KCM:

```sh
qdbus-qt6 org.kde.KWin /Effects reconfigureEffect smoothcursor
```

## Configuration reference

Settings are stored in `~/.config/kwinrc` under the `[Effect-smoothcursor]` group. Defaults and supported ranges are clamped by the effect.

| Key | Default | Description |
|---|---:|---|
| `HideNativeCursor` | `false` | Hide KWin's native pointer after the overlay is available. |
| `CursorSize` | `50` | Logical cursor image size in pixels (20–200). |
| `SpringDamping` | `45` | Position spring damping (0–2000). |
| `SpringStiffness` | `400` | Position spring stiffness (0–5000). |
| `SpringMass` | `1` | Position spring mass (1–500). |
| `BounceDamping` | `25` | Click-scale spring damping (0–2000). |
| `BounceStiffness` | `500` | Click-scale spring stiffness (0–5000). |
| `BounceMass` | `1` | Click-scale spring mass (1–500). |
| `RotateOnMove` | `true` | Rotate the cursor according to pointer movement direction. |
| `RotateResetOnStop` | `false` | Return the cursor to an upright orientation after movement stops. |
| `RotationSensitivity` | `0.15` | Minimum pointer velocity (0.01–10.0 pixels per millisecond) for movement rotation/scale response. |
| `ExtraScale` | `1.0` | Multiplier applied to the click-press scale target (0.0–2.0). |
| `SparkColor` | `#ffffff` | Click spark colour, as a Qt colour string. |
| `SparkSize` | `25` | Initial spark ray length in pixels (1–100). |
| `SparkRadius` | `45` | Outward spark travel distance in pixels (1–500). |
| `SparkCount` | `8` | Number of rays emitted per click (0–30). Set to `0` to disable sparks. |
| `SparkDuration` | `400` | Spark lifetime in milliseconds (50–5000). |
| `CustomCursorPath` | *(empty)* | Optional path to a custom SVG or PNG image. |

The KCM exposes all of these settings through native controls and saves them to the same group.

## Implementation notes

- Position springs use the upstream explicit integration model: `force = -stiffness * (value - target) - damping * velocity`, followed by acceleration, velocity, and position updates.
- Rotation is derived from pointer velocity and accumulates wrapped angle differences; the optional upright reset uses a 150 ms idle delay.
- A left-button press targets `0.7 * ExtraScale`; release targets `1.0`. Pointer movement above the configured sensitivity briefly targets `0.95` scale.
- Spark rays use quadratic ease-out expansion and fade over their configured lifetime. Their scene Z-order is below the cursor overlay so the rays do not cover the pointer tip.
- The animation timer runs only while springs or sparks are active; it stops when the effect settles.
- This effect supplies one custom cursor graphic. It does not dynamically replace the graphic for text, resize, or other application cursor shapes.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
