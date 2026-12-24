#!/bin/sh
# Confere a sintaxe de um .cpp com as mesmas flags do build, sem rodar o ninja (agentes em paralelo, 22/12)
# uso: ./conferir.sh src/shell/norvald/arquivo.cpp
cd "$(dirname "$0")"
python3 - "$1" <<'P'
import json,sys,shlex,subprocess,os
alvo=os.path.abspath(sys.argv[1])
for c in json.load(open('build-wf/compile_commands.json')):
    if os.path.abspath(os.path.join(c['directory'],c['file']))==alvo:
        args=shlex.split(c['command']); i=args.index('-o'); del args[i:i+2]
        args=[a for a in args if a not in('-c',)]+['-fsyntax-only']
        sys.exit(subprocess.call(args,cwd=c['directory']))
print('arquivo fora do build (registre no meson.build):',alvo); sys.exit(2)
P
