#pragma once

// 22/12/2026 (ele: "os botões do aviso têm que fazer o que se propõem"): o clique chegava ao app, mas os apps do GNOME
// perdem a autorização de subir a janela, e "Abrir" não abria nada. Se o app não subiu sozinho, a casca sobe.

#include "core/timer_manager.h"

#include <functional>
#include <span>
#include <string>
#include <string_view>

class CompositorPlatform;
struct DesktopEntry;
struct Notification;
struct NotificationRequest;

namespace norvald {

  // O botão promete mostrar o app? O clique no aviso ("default") sempre; os outros, pelo que está escrito neles.
  bool avisoPedeJanela(std::string_view chave, std::string_view rotulo);

  // Quem procurar entre as janelas: o .desktop do aviso, ou o nome do app. Vazio para o navegador: ele sobe a aba
  // certa sozinho, e daqui não dá para saber em qual janela ela está.
  std::string appDoAviso(const Notification& aviso);

  // O site instalado como app a que este endereço pertence ("web.whatsapp.com" → "WhatsApp Web"), ou nullptr.
  const DesktopEntry* appDoSite(std::string_view endereco, std::span<const DesktopEntry> apps);

  // O Chrome assina tudo como "Google Chrome" e põe o endereço do site na primeira linha do texto. Se o site está
  // instalado como app, o aviso passa a ser dele: nome certo, sem o endereço, e o clique sabe para onde ir.
  void vestirAvisoDeSite(NotificationRequest& aviso, std::span<const DesktopEntry> apps);

  // Avisos da própria casca: o comando que abre a tela de onde saíram. Vazio se não há tela.
  std::string comandoDoAviso(const Notification& aviso);

  class AvisoJanela {
  public:
    using Executar = std::function<void(const std::string& comando)>;
    using Abrir = std::function<void(const DesktopEntry& app)>;

    AvisoJanela(CompositorPlatform& platform, Executar executar, Abrir abrir)
        : m_platform(platform), m_executar(std::move(executar)), m_abrir(std::move(abrir)) {}
    void acaoFeita(const Notification& aviso, const std::string& chave);
    // O clique num aviso sem ação própria (ou cujo app já não escuta): sobe a janela da origem, ou abre o app.
    [[nodiscard]] bool temOrigem(const Notification& aviso) const;
    void abrirOrigem(const Notification& aviso);

  private:
    CompositorPlatform& m_platform;
    Executar m_executar;
    Abrir m_abrir;
    Timer m_espera;
  };

} // namespace norvald
