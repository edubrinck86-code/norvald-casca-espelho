#pragma once

#include "shell/entrada/sessao_entrada.h"

#include <filesystem>
#include <string_view>
#include <vector>

namespace norvald::entrada {

  class SessoesEntrada {
  public:
    // pastas em ordem de prioridade: o primeiro id visto vale
    [[nodiscard]] static std::vector<Sessao> listar(const std::vector<std::filesystem::path>& pastas);
    [[nodiscard]] static std::size_t preferida(const std::vector<Sessao>& sessoes, std::string_view id);
    // variáveis que o GDM punha na sessão; sem XDG_SESSION_TYPE o logind a registra como texto
    [[nodiscard]] static std::vector<std::string> ambiente(const Sessao& sessao);
  };

} // namespace norvald::entrada
