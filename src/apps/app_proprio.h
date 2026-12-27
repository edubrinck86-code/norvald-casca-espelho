#pragma once

#include <functional>
#include <string>
#include <vector>

class PollSource;
struct KeyboardEvent;
struct PointerEvent;
struct wl_surface;

namespace norvald::apps {

  struct TelaApp;

  // O que cada app (Tarefas, Agenda, Cofre) entrega ao programa que o hospeda.
  class AppProprio {
  public:
    using Responder = std::function<void(std::string)>;

    AppProprio() = default;
    virtual ~AppProprio() = default;
    AppProprio(const AppProprio&) = delete;
    AppProprio& operator=(const AppProprio&) = delete;

    // a tela só é ligada na primeira vez que uma janela vai abrir
    virtual void ligarTela(TelaApp& tela) = 0;
    virtual void abrir(const std::string& pedido) = 0;
    [[nodiscard]] virtual bool aberta() const = 0;
    [[nodiscard]] virtual wl_surface* superficie() const = 0;
    virtual bool ponteiro(const PointerEvent& evento) = 0;
    virtual void tecla(const KeyboardEvent& evento) = 0;
    virtual void repintar() = 0; // as cores mudaram
    virtual void refazer() = 0;  // letra ou medidas mudaram

    [[nodiscard]] virtual std::vector<PollSource*> fontes() { return {}; }
    // com trabalho a terminar (gravação no Google), o programa espera antes de sair
    [[nodiscard]] virtual bool ocupado() const { return false; }
    // a Secretária e o app Pessoas perguntam por aqui; ver porta_casca.h
    virtual void porta(const std::string& pedido, Responder responder);
  };

} // namespace norvald::apps
