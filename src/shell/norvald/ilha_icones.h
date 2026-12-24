#pragma once

// 22/12/2026 (ele: "o clique no volume, no wifi e no bluetooth"): os ícones do sistema na faixa da hora da ilha espiada.
// Esquerdo abre o menu do ícone (a cafeína liga e desliga na hora; a energia abre
// desligar, reiniciar e suspender); direito abre a página em Configurações; rolar no som muda o volume.
// A bateria só aparece quando está acabando (bateriaPedeAtencao).

#include "shell/control_center/control_center_services.h"
#include "shell/norvald/ilha_cartoes.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

class Flex;
class Glyph;
class InputArea;

namespace norvald::ilha {

  class IconesDoSistema {
  public:
    explicit IconesDoSistema(const ControlCenterServices& servicos) : m_svc(servicos) {}

    std::unique_ptr<Flex> montar(float escala, const Gancho& gancho);
    bool sincronizar(); // devolve se algo mudou. Troca glifo e cor no lugar: refazer os nós com o ponteiro em cima perderia o hover
    void soltar();

  private:
    enum Qual : std::size_t { Energia, Cafeina, Bluetooth, WiFi, Som, Bateria, Quantos };
    void acao(Qual qual, std::uint32_t botao);
    void abrirMenu(Qual qual);
    void mostrar(Qual qual, const char* glifo, bool ligado, std::string dica);

    ControlCenterServices m_svc;
    std::array<Glyph*, Quantos> m_glifos{};
    std::array<InputArea*, Quantos> m_areas{};
    std::array<std::string, Quantos> m_dicas{};
    bool m_mudou = false;
  };

} // namespace norvald::ilha
