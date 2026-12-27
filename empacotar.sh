#!/bin/bash
# empacotar.sh <nome> <versão> <pasta-raiz> <descrição> [lib-própria]: faz um .deb com as dependências achadas nos binários
set -euo pipefail
nome=$1 versao=$2 raiz=$(realpath "$3") desc=$4 propria=${5:-}
mkdir -p /tmp/dep/debian; printf 'Source: %s\n\nPackage: %s\nArchitecture: amd64\n' "$nome" "$nome" > /tmp/dep/debian/control
mapfile -t bins < <(find "$raiz" -type f \( -perm /111 -o -name '*.so*' \) -exec sh -c 'file -b "$1" | grep -q "^ELF"' _ {} \; -print)
strip --strip-unneeded "${bins[@]}"
deps=$(cd /tmp/dep && dpkg-shlibdeps -O --ignore-missing-info ${propria:+-l"$raiz$propria"} "${bins[@]}" 2>/tmp/dep/aviso | sed -n 's/^shlibs:Depends=//p')
grep -iE 'error|not found' /tmp/dep/aviso || true
# o que vai dentro do pacote não é pedido ao sistema (27/12/2026: pedia uma libwayland que o Debian 13 não tem)
if [ -n "$propria" ]; then
  for so in $(for l in "$raiz$propria"/*.so*; do objdump -p "$l" 2>/dev/null | awk '/SONAME/{print $2}'; done | sort -u); do
    for p in $(dpkg -S "*/$so" 2>/dev/null | cut -d: -f1 | sort -u); do
      deps=$(tr ',' '\n' <<<"$deps" | sed 's/^ *//' | awk -v p="$p" '$1!=p' | paste -sd, | sed 's/,/, /g')
    done
  done
fi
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
