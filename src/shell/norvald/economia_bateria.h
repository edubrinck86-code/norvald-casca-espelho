#pragma once

// Norvald OS (18/12/2026): "Economia de bateria" da página Energia. Com a opção ligada, abaixo de 20% e na bateria a casca
// põe o perfil de energia em Economia; ao ligar na tomada, devolve o perfil que estava. Se a pessoa trocar o perfil
// à mão enquanto está forçado, a casca respeita e não força de novo até a próxima carga. A escolha fica em
// ~/.config/norvald/energia.json; a decisão é pura (decidir) para dar para testar sem D-Bus.

#include <optional>
#include <string>

class UPowerService;
class PowerProfilesService;

namespace norvald {

  class EconomiaBateria {
  public:
    static constexpr int kLimite = 20;

    struct Entrada {
      bool ativa = false;
      bool presente = false;   // há bateria
      bool naBateria = false;  // fora da tomada
      double percentual = 100.0;
      std::string perfilAtivo;
      bool temEconomia = false; // o sistema oferece o perfil power-saver
    };

    static std::string caminhoPadrao();
    static bool lerAtiva(const std::string& arquivo = caminhoPadrao());
    static bool gravarAtiva(bool ativa, const std::string& arquivo = caminhoPadrao());

    // devolve o perfil a aplicar agora, se houver
    std::optional<std::string> decidir(const Entrada& e);

    // chamar quando a bateria muda e na partida (junto do BatteryWarningMonitor::evaluate)
    void avaliar(const UPowerService& upower, PowerProfilesService& perfis);

  private:
    bool m_forcou = false;
    bool m_confirmou = false; // o sistema já mostrou power-saver depois de forçado (a resposta do D-Bus demora)
    bool m_recusou = false;   // a pessoa trocou o perfil à mão: não força de novo até carregar
    std::string m_anterior;
  };

} // namespace norvald
