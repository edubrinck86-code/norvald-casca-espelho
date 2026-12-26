#pragma once

// Norvald OS (18/12/2026): o que a tela Teclado lê e grava. O layout do sistema é o `norvald` (xkb próprio,
// teclado Mac GB; ver /usr/share/X11/xkb/symbols/norvald), então a tela não oferece lista de layouts.

#include "shell/norvald/wayfire_ini.h"

#include <string>

namespace norvald {

  class TecladoAjustes {
  public:
    explicit TecladoAjustes(WayfireIni& ini) : m_ini(ini) {}

    // xkb_layout de agora (o padrão do Wayfire é "us" quando a chave falta)
    std::string layoutAtual() const;

    // "norvald" -> "Norvald GB Mac"; código desconhecido volta como veio
    static std::string nomeDoLayout(const std::string& codigo);

    // Volta layout e repetição de tecla ao que o Norvald entrega. Devolve false se não gravou.
    bool restaurar();

    // Frase sobre o que Command e Option fazem, lida do keyd (/etc/keyd é do root: a tela só mostra).
    // Sem arquivo ou sem as linhas conhecidas, descreve o padrão do Wayfire.
    static std::string descricaoCommand(const std::string& arquivoKeyd);
    static std::string descricaoOption(const std::string& arquivoKeyd);

  private:
    WayfireIni& m_ini;
  };

} // namespace norvald
