#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
config="${XDG_CONFIG_HOME:-$HOME/.config}"
base="$data/lumen"
unit=lumen-wallpaper.service
if [[ "${1:-}" == "--uninstall" ]]; then
    systemctl --user disable --now "$unit" || true
    rm -f "$config/systemd/user/$unit" "$data/applications/local.lumen.Studio.desktop" \
          "$data/icons/hicolor/scalable/apps/local.lumen.Studio.svg" "$base/lumen" "$base/studio.py" \
          "$base/examples/tide.lua" "$base/examples/spiral.glsl" "$base/assets/"{wave,rain,orbit,landscape,fjord,neon,singularity,metropolis,blossom,saturn,cat,dog}.png
    systemctl --user daemon-reload
    echo "Настройки и рисунки сохранены в $config/lumen"
    exit 0
fi
test -x build/lumen
install -d "$base"/{assets,examples} "$config/systemd/user" "$data/applications" "$data/icons/hicolor/scalable/apps"
install -m 755 build/lumen studio.py "$base/"
install -m 644 examples/{tide.lua,spiral.glsl} "$base/examples/"
install -m 644 assets/*.png "$base/assets/"
install -m 644 assets/lumen.svg "$data/icons/hicolor/scalable/apps/local.lumen.Studio.svg"
cat > "$config/systemd/user/$unit" <<UNIT
[Unit]
Description=Lumen live wallpaper for GNOME X11
PartOf=graphical-session.target
After=graphical-session-pre.target
ConditionEnvironment=XDG_SESSION_TYPE=x11

[Service]
Type=exec
ExecStart="$base/lumen" --desktop
ExecReload=/bin/kill -HUP \$MAINPID
ExecStopPost="$base/lumen" --restore-background
TimeoutStopSec=5
Nice=5

[Install]
WantedBy=graphical-session.target
UNIT
cat > "$data/applications/local.lumen.Studio.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=Lumen
GenericName=Live wallpapers
GenericName[ru]=Живые обои
Comment=Live wallpapers and ASCII editor
Comment[ru]=Анимированные обои и ASCII-редактор
Exec=/usr/bin/python3 "$base/studio.py"
Icon=local.lumen.Studio
Terminal=false
Categories=Graphics;
Keywords=wallpaper;ASCII;обои;
Actions=Start;Stop;

[Desktop Action Start]
Name=Start wallpapers
Name[ru]=Включить обои
Exec=systemctl --user start $unit

[Desktop Action Stop]
Name=Stop wallpapers
Name[ru]=Остановить обои
Exec=systemctl --user stop $unit
ENTRY
systemctl --user daemon-reload
systemctl --user try-restart "$unit"
echo "Lumen установлен в $base"
