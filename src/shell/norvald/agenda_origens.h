#pragma once

// Norvald OS: de que documento um evento veio (link norvald:// do contrato v1 do motor). É dado só desta máquina,
// preso ao id do evento: o link leva nome de arquivo e trecho, então não vai para o Google. Nada aqui o resolve.

#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace norvald::agenda {

  class Origens {
  public:
    using Gravar = std::function<void(const std::string& json)>;

    [[nodiscard]] static bool valida(std::string_view link) noexcept { return link.starts_with("norvald://"); }

    void carregar(const std::string& json); // ilegível = vazio
    void aoGravar(Gravar g) { m_gravar = std::move(g); }

    // nullptr se o evento não tem origem
    [[nodiscard]] const std::string* de(const std::string& eventoId) const;
    // guarda o link como veio; o que não é norvald:// é ignorado
    void guardar(const std::string& eventoId, const std::string& link);
    [[nodiscard]] std::string serializar() const;

  private:
    std::map<std::string, std::string> m_porId;
    Gravar m_gravar;
  };

} // namespace norvald::agenda
