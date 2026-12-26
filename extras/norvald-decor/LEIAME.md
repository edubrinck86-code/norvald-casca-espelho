# norvald-decor

Plugin de decoração do Wayfire 0.9 com os botões da casca (22/12/2026). Cópia do `plugins/decor` do Wayfire 0.9.0
(Debian 0.9.0-5, licença MIT do Wayfire) com o desenho dos botões, o tamanho e a cor do título trocados.

- Compilar: `./build.sh` (precisa do `wayfire-dev`).
- Instalar: copiar `libnorvald-decor.so` para `~/.local/lib/wayfire/` e trocar `decoration` pelo caminho completo
  na linha `plugins` do `wayfire.ini`. A seção `[decoration]` continua valendo.
- Ao recarregar com a sessão aberta, use um nome de arquivo novo: o Wayfire não relê um .so que já carregou.
