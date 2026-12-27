#pragma once

#include "apps/app_proprio.h"
#include "apps/avisos_sistema.h"
#include "apps/janela_cofre.h"
#include "apps/vigia_bloqueio.h"
#include "shell/norvald/cofre_pedidos.h"
#include "shell/norvald/contas_online.h"

#include <memory>

namespace norvald::apps {

  struct NucleoApp;

  // residente: também fica de plantão, mostrando os pedidos de chave dos apps e trancando o cofre com a tela
  class AppCofre final : public AppProprio {
  public:
    AppCofre(NucleoApp& nucleo, bool residente);

    void ligarTela(TelaApp& tela) override { m_janela.ligarTela(tela); }
    void abrir(const std::string& pedido) override { m_janela.abrir(pedido); }
    [[nodiscard]] bool aberta() const override { return m_janela.aberta(); }
    [[nodiscard]] wl_surface* superficie() const override { return m_janela.superficie(); }
    bool ponteiro(const PointerEvent& evento) override { return m_janela.ponteiro(evento); }
    void tecla(const KeyboardEvent& evento) override { m_janela.tecla(evento); }
    void repintar() override { m_janela.repintar(); }
    void refazer() override { m_janela.refazer(); }
    [[nodiscard]] std::vector<PollSource*> fontes() override;
    // quem hospeda abre a janela por aqui (liga a tela, se preciso)
    std::function<void(const std::string& aba, const std::string& passe)> pedirJanela;

  private:
    void iniciarPlantao();

    ContasOnline m_contas;
    JanelaCofre m_janela;
    AvisosSistema m_avisos;
    std::string m_passe; // xdg-activation do último botão clicado
    std::unique_ptr<CofrePedidos> m_pedidos;
    std::unique_ptr<VigiaBloqueio> m_bloqueio;
  };

} // namespace norvald::apps
