#!/bin/bash
# montar.sh <pasta com os binários> <versão>: põe Tarefas, Agenda e Cofre num .deb só
# Os três ficam em /usr/lib/norvald-apps com os recursos deles, para não pegarem os da casca que estiver instalada.
set -euo pipefail
aqui=$(dirname "$(readlink -f "$0")"); bins=$(readlink -f "$1"); versao=$2; fonte=$(dirname "$aqui")
r=$(mktemp -d /tmp/norvald-apps.XXXX); trap 'rm -rf "${r:?}"' EXIT
casa=$r/usr/lib/norvald-apps
install -Dm755 -t "$casa/bin" "$bins"/norvald-{tarefas,agenda,cofre} "$bins"/noctalia-pam-helper
mkdir -p "$casa/assets" "$r/usr/bin"
cp -r "$fonte"/assets/{translations,emoji.json,unicode.json,noctalia.svg} "$fonte/lib/assets/fonts" "$casa/assets/"
for a in tarefas agenda cofre; do
  ln -s ../lib/norvald-apps/bin/norvald-$a "$r/usr/bin/norvald-$a"
  install -Dm644 -t "$r/usr/share/applications" "$aqui/dados/norvald-$a.desktop"
  install -Dm644 -t "$r/usr/share/icons/hicolor/scalable/apps" "$aqui/dados/norvald-$a.svg"
done
install -Dm644 -t "$r/usr/share/icons/Norvald-Claro/scalable/apps" "$aqui/dados/claro/norvald-cofre.svg" # os outros claros já estão no sistema
install -Dm644 -t "$r/usr/share/dbus-1/services" "$aqui"/dbus/*.service
install -Dm644 -t "$r/usr/lib/systemd/user" "$aqui"/systemd/*.service
mkdir -p "$r/usr/lib/systemd/user/umbriel-session.target.wants"
ln -s ../norvald-cofre.service "$r/usr/lib/systemd/user/umbriel-session.target.wants/norvald-cofre.service"
find "$r" -type d -exec chmod 755 {} +; find "$casa/assets" -type f -exec chmod 644 {} +
cd "$aqui" && "${EMPACOTAR:-$HOME/norvald-casca-src/janelas/empacotar.sh}" norvald-apps "$versao" "$r" "Tarefas, Agenda e Cofre do Norvald"
