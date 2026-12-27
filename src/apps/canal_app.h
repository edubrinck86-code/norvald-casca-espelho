#pragma once

#include "apps/ficha_app.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

class SessionBus;
namespace sdbus {
  class IObject;
}

namespace norvald::apps {

  // Um app, uma janela: quem abre de novo só pede ao que já está rodando. O mesmo canal leva os pedidos da porta
  // (Secretária, Pessoas); o barramento acorda o app se ele estiver fechado.
  class CanalApp {
  public:
    using Opcoes = std::map<std::string, std::string>; // pedido, passe (xdg-activation), tela (WAYLAND_DISPLAY)
    struct Ganchos {
      std::function<void(const Opcoes&)> abrir;
      std::function<void(const std::string&, std::function<void(std::string)>)> porta;
    };

    CanalApp(const FichaApp& ficha, SessionBus& barramento);
    ~CanalApp();
    CanalApp(const CanalApp&) = delete;
    CanalApp& operator=(const CanalApp&) = delete;

    // false: já existe um rodando
    [[nodiscard]] bool assumir(Ganchos ganchos);

    // do lado de quem chama; sem valor = ninguém respondeu
    [[nodiscard]] static bool pedirParaAbrir(const FichaApp& ficha, const Opcoes& opcoes);
    [[nodiscard]] static std::optional<std::string> pedirPorta(const FichaApp& ficha, const std::string& pedido);

  private:
    FichaApp m_ficha;
    SessionBus& m_barramento;
    Ganchos m_ganchos;
    std::unique_ptr<sdbus::IObject> m_objeto;
    bool m_dono = false;
  };

} // namespace norvald::apps
