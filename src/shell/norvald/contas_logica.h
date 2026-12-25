#pragma once

// Norvald OS (20/12/2026): texto e regras da tela "Contas conectadas" (Cofre e chaves), sem D-Bus nem desenho,
// para testar à parte. Frente G4.

#include "shell/norvald/contas_online.h"

#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  class ContasLogica {
  public:
    // "Google · fulano@gmail.com"; sem endereço, só o provedor
    static std::string rotulo(const ContaOnline& conta);
    // "Precisa entrar de novo" | "Usada em: Agenda, Tarefas" | "Conectada"
    static std::string subtitulo(const ContaOnline& conta);
    // só caminhos de conta das Contas on-line vão para o D-Bus (nada vindo de fora chama método em objeto alheio)
    static bool caminhoValido(std::string_view caminho);
    // o que a linha mostra depois de "Reconectar": o login pelo navegador é da janela do GNOME
    static std::string avisoReconexao(bool ok);
    // a janela do GNOME sai calada fora do GNOME (25/12/2026); a variável vale só para ela
    static std::vector<std::string> comandoJanela();
    static int contasComAtencao(const std::vector<ContaOnline>& contas);
  };

} // namespace norvald
