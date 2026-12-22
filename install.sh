#!/usr/bin/env bash
set -euo pipefail

REPO_URL="https://github.com/yeahseven7/kwin-smooth-cursor.git"
EFFECT_ID="smoothcursor"

usage() {
    cat <<'EOF'
Usage: ./install.sh [--hide-cursor | --keep-cursor | --uninstall]

  --hide-cursor   Hide the native hardware cursor (default).
  --keep-cursor   Keep the native hardware cursor visible.
  --uninstall     Disable and remove the Smooth Cursor effect and KCM.
EOF
}

if [[ "$(id -u)" -eq 0 ]]; then
    echo "Error: do not run this script as root. Run it as your desktop user; it uses sudo only when needed." >&2
    exit 1
fi

HIDE_CURSOR=true
UNINSTALL=false
while (($#)); do
    case "$1" in
        --hide-cursor) HIDE_CURSOR=true ;;
        --keep-cursor) HIDE_CURSOR=false ;;
        --uninstall) UNINSTALL=true ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if [[ "$UNINSTALL" == true ]]; then
    if ! command -v kwriteconfig6 >/dev/null 2>&1; then
        echo "Error: kwriteconfig6 was not found. Run this from a KDE Plasma installation." >&2
        exit 1
    fi

    kwriteconfig6 --file kwinrc --group Effect-smoothcursor --key HideNativeCursor false
    kwriteconfig6 --file kwinrc --group Plugins --key smoothcursorEnabled false

    if command -v qdbus-qt6 >/dev/null 2>&1; then
        qdbus-qt6 org.kde.KWin /Effects org.kde.kwin.Effects.unloadEffect "$EFFECT_ID" >/dev/null 2>&1 || true
    fi

    sudo rm -f /usr/lib64/qt6/plugins/kwin/effects/plugins/smoothcursor.so
    sudo rm -f /usr/lib/qt6/plugins/kwin/effects/plugins/smoothcursor.so
    sudo rm -f /usr/lib64/qt6/plugins/kwin/effects/configs/smoothcursor_config.so
    sudo rm -f /usr/lib/qt6/plugins/kwin/effects/configs/smoothcursor_config.so
    sudo rm -rf /usr/share/kwin/effects/smoothcursor

    echo "Smooth Cursor has been disabled and its installed files removed."
    echo "Log out of KDE Plasma and log back in to complete removal from the running compositor."
    exit 0
fi

if [[ ! -r /etc/os-release ]]; then
    echo "Error: cannot identify this Linux distribution (/etc/os-release is missing)." >&2
    exit 1
fi
# shellcheck disable=SC1091
source /etc/os-release
DISTRO_ID="${ID:-}"
DISTRO_LIKE="${ID_LIKE:-}"

has_distro() {
    [[ " ${DISTRO_ID} ${DISTRO_LIKE} " == *" $1 "* ]]
}

if has_distro fedora; then
    sudo dnf install -y git cmake extra-cmake-modules gcc-c++ kwin-devel libdrm-devel libepoxy-devel qt6-qtbase-devel qt6-qtsvg-devel kf6-kconfig-devel kf6-kcoreaddons-devel kf6-kcmutils-devel kf6-kconfigwidgets-devel kf6-kwidgetsaddons-devel
elif has_distro arch; then
    sudo pacman -S --needed --noconfirm git base-devel cmake extra-cmake-modules kwin qt6-base qt6-svg kconfig kcoreaddons kcmutils kconfigwidgets kwidgetsaddons
elif has_distro debian || has_distro ubuntu; then
    sudo apt-get update
    sudo apt-get install -y git cmake extra-cmake-modules build-essential kwin-dev libdrm-dev qt6-base-dev qt6-svg-dev libkf6config-dev libkf6coreaddons-dev libkf6kcmutils-dev libkf6configwidgets-dev libkf6widgetsaddons-dev
else
    cat >&2 <<EOF
Error: unsupported distribution (ID='${DISTRO_ID}', ID_LIKE='${DISTRO_LIKE}').
Install these build dependencies manually, then rerun this script:
  git cmake extra-cmake-modules gcc-c++/build-essential kwin-devel/kwin-dev
  libdrm-devel/libdrm-dev libepoxy-devel/libepoxy-dev qt6-qtbase-devel/qt6-base-dev qt6-qtsvg-devel/qt6-svg-dev
  kf6-kconfig-devel/libkf6config-dev kf6-kcoreaddons-devel/libkf6coreaddons-dev
EOF
    exit 1
fi

SCRIPT_PATH=""
if [[ -n "${BASH_SOURCE:-}" && -n "${BASH_SOURCE[0]:-}" ]]; then
    SCRIPT_PATH="${BASH_SOURCE[0]}"
fi

SCRIPT_DIR=""
if [[ -n "$SCRIPT_PATH" ]]; then
    SCRIPT_DIR="$(cd -- "$(dirname -- "$SCRIPT_PATH")" && pwd -P 2>/dev/null || true)"
fi

if [[ -n "$SCRIPT_DIR" && -f "$SCRIPT_DIR/CMakeLists.txt" && -f "$SCRIPT_DIR/smoothcursor.cpp" ]]; then
    SOURCE_DIR="$SCRIPT_DIR"
    CLEANUP_SOURCE=false
else
    TEMP_DIR="$(mktemp -d)"
    trap 'rm -rf "$TEMP_DIR"' EXIT
    git clone --depth 1 "$REPO_URL" "$TEMP_DIR/source"
    SOURCE_DIR="$TEMP_DIR/source"
    CLEANUP_SOURCE=true
fi

cd "$SOURCE_DIR"
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
sudo cmake --install build

if ! command -v kwriteconfig6 >/dev/null 2>&1; then
    echo "Error: kwriteconfig6 was not found after installation. Is KDE Plasma installed?" >&2
    exit 1
fi
kwriteconfig6 --file kwinrc --group Plugins --key smoothcursorEnabled true
kwriteconfig6 --file kwinrc --group Effect-smoothcursor --key HideNativeCursor "$HIDE_CURSOR"

echo
echo "Smooth Cursor and its System Settings configuration module were built and installed."
echo "Open System Settings → Window Management → Desktop Effects and use the configure button next to Smooth Cursor."
echo "Native hardware cursor hiding: $HIDE_CURSOR"
echo "Log out of KDE Plasma and log back in so kwin_wayland loads the newly installed plugin."
