#!/bin/bash
# empacotar.sh <nome> <versão> <pasta-raiz> <descrição> [lib-própria]: faz um .deb com as dependências achadas nos binários
set -euo pipefail
nome=$1 versao=$2 raiz=$(realpath "$3") desc=$4 propria=${5:-}
mkdir -p /tmp/dep/debian; printf 'Source: %s\n\nPackage: %s\nArchitecture: amd64\n' "$nome" "$nome" > /tmp/dep/debian/control
mapfile -t bins < <(find "$raiz" -type f \( -perm /111 -o -name '*.so*' \) -exec sh -c 'file -b "$1" | grep -q "^ELF"' _ {} \; -print)
strip --strip-unneeded "${bins[@]}"
deps=$(cd /tmp/dep && dpkg-shlibdeps -O --ignore-missing-info ${propria:+-l"$raiz$propria"} "${bins[@]}" 2>/tmp/dep/aviso | sed -n 's/^shlibs:Depends=//p')
grep -iE 'error|not found' /tmp/dep/aviso || true
mkdir -p "$raiz/DEBIAN"
cat > "$raiz/DEBIAN/control" <<C
Package: $nome
Version: $versao
Architecture: amd64
Maintainer: Norvald <noreply@norvald.com.br>
Depends: $deps${EXTRA:+, $EXTRA}
Section: x11
Priority: optional
Description: $desc
C
cat "$raiz/DEBIAN/control"; mkdir -p saida
dpkg-deb --root-owner-group -b "$raiz" "saida/${nome}_${versao}_amd64.deb"; dpkg-deb -c saida/*.deb | awk '{print $1,$3,$6,$7,$8}' | grep -v '/$' | head -90
