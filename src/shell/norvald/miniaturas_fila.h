#pragma once

// 24/12/2026: a ordem em que as miniaturas são feitas. Uma pasta com centenas de PDFs abria um pdftoppm por
// arquivo, todos juntos, e a tela parava 2 a 3 s. Agora vão poucos por vez, e o pedido mais novo passa na frente
// (é o que está à vista depois de rolar). O que falhou não é tentado de novo na mesma sessão.

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace norvald {

  class MiniaturasFila {
  public:
    using Aviso = std::function<void()>;
    explicit MiniaturasFila(std::size_t porVez = 2) : m_porVez(porVez) {}

    void pedir(const std::string& id, Aviso aviso); // repetido: sobe na fila e soma o aviso
    [[nodiscard]] std::optional<std::string> proximo(); // vazio: nada a fazer ou já há o bastante rodando
    [[nodiscard]] std::vector<Aviso> terminou(const std::string& id, bool deuCerto); // quem avisar
    [[nodiscard]] std::size_t esperando() const noexcept { return m_fila.size(); }

  private:
    std::size_t m_porVez;
    std::vector<std::string> m_fila; // o último é o mais novo
    std::set<std::string> m_rodando, m_falhou;
    std::map<std::string, std::vector<Aviso>> m_avisos;
  };

} // namespace norvald
