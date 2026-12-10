#!/bin/sh
# Installa Diet Lumina per l'utente corrente, senza root:
#   ~/.local/opt/dietlumina, voce nel menu, comandi "dietlumina" e "dlumina" in ~/.local/bin.
# Per disinstallare: ./install.sh --remove
set -e
SRC=$(cd "$(dirname "$0")" && pwd)
DEST=$HOME/.local/opt/dietlumina
DATA=${XDG_DATA_HOME:-$HOME/.local/share}
if [ "${1:-}" = "--remove" ]; then
  rm -f "$HOME/.local/bin/dietlumina" "$HOME/.local/bin/dlumina" "$DATA/applications/dietlumina.desktop"
  find "$DATA/icons/hicolor" -name 'dietlumina.*' -delete 2>/dev/null || true
  rm -rf "$DEST"
  echo "Diet Lumina rimossa (le impostazioni restano in ~/.config/dietlumina)"; exit 0
fi
mkdir -p "$DEST"
if [ "$SRC" != "$DEST" ]; then cp -R "$SRC"/. "$DEST"/; fi
mkdir -p "$HOME/.local/bin" "$DATA/applications"
ln -sf "$DEST/bin/dietlumina" "$HOME/.local/bin/dietlumina"
ln -sf "$DEST/bin/dlumina" "$HOME/.local/bin/dlumina"
cp -R "$DEST/share/icons" "$DATA/"
sed "s|^Exec=.*|Exec=$DEST/bin/dietlumina %F|" "$DEST/share/applications/dietlumina.desktop" > "$DATA/applications/dietlumina.desktop"
command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q "$DATA/icons/hicolor" 2>/dev/null || true
command -v update-desktop-database >/dev/null && update-desktop-database -q "$DATA/applications" 2>/dev/null || true
echo "Installata in $DEST"
echo "Avvio: dal menu (Diet Lumina) oppure con il comando: dietlumina   (riga di comando: dlumina)"
