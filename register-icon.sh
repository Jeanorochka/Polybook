#!/usr/bin/env bash
# Register the packaged icon with the desktop without starting the app.
set -euo pipefail
cd -- "$(dirname -- "$0")"
app="$(pwd -P)"
[[ -x polybook && -s ui/icon.png ]] || { echo 'Не найдены polybook или ui/icon.png.' >&2; exit 1; }
# Use only literal paths in the desktop file. Guard reserved Exec field characters.
if [[ "$app" == *['"\$%`']* || "$app" == *$'\n'* || "$app" == *$'\r'* ]]; then
    echo 'Путь к папке содержит специальный символ. Ярлык не создан.' >&2
    exit 1
fi
menu="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
link="$menu/polybook.desktop"
mkdir -p -- "$menu"
if [[ ( -L "$link" || -e "$link" ) && ! "$link" -ef "$app/polybook.desktop" ]]; then
    echo "Существующий ярлык $link оставлен без изменений." >&2
    exit 0
fi
tmp="$(mktemp .polybook.desktop.XXXXXXXX)"
trap 'rm -f -- "$tmp"' EXIT
cat > "$tmp" <<EOF
[Desktop Entry]
Type=Application
Name=Polybook
GenericName=Order book
GenericName[ru]=Стакан заявок
Exec="$app/polybook"
Icon=$app/ui/icon.png
Terminal=false
Categories=Office;Finance;
StartupWMClass=polybook
EOF
chmod 644 "$tmp"
mv -fT -- "$tmp" polybook.desktop
if [[ ! -L "$link" && ! -e "$link" ]]; then
    ln -s -- "$app/polybook.desktop" "$link"
fi
