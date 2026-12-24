#pragma once

#include <optional>

// Norvald OS (14/12/2026): a Central de configurações do protótipo (#central), nativa. Vidro de 980 × 720 no meio:
// cabeçalho com a busca, navegação de 14 seções à esquerda e a página com título, uma linha de descrição e cartões.
// Troca a janela da Noctalia (11 mil linhas, abas e linhas geradas por registro), que não chegava perto do protótipo.

#include "core/timer_manager.h"
#include "shell/norvald/central_pagina_chaves.h"
#include "shell/norvald/central_pagina_cofre.h"
#include "shell/norvald/armazenamento_estado.h"
#include "shell/norvald/data_hora_estado.h"
#include "shell/norvald/contas_estado.h"
#include "dbus/network/network_secret_agent.h"
#include "dbus/network/network_types.h"
#include "shell/norvald/rede_formulario.h"
#include "shell/norvald/rede_oculta.h"
#include "shell/norvald/rede_tentativa.h"
#include "shell/control_center/control_center_services.h"
#include "shell/norvald/janela_padrao.h"
#include "shell/panel/panel.h"
#include "ui/style.h"
#include "shell/norvald/norvald_estilo.h"

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Button;
class Flex;
class Image;
class ScrollView;

namespace norvald {
  class ContasOnline;
  struct ContaOnline;
  class PapelDoDia;
} // namespace norvald

class NorvaldCentralPanel : public Panel {
public:
  NorvaldCentralPanel(ControlCenterServices services, norvald::ContasOnline* contas, norvald::PapelDoDia* papel);
  ~NorvaldCentralPanel() override;
  // 21/12 (UX v4): vidro de janela (.80) para o texto não se perder sobre janelas claras atrás
  std::optional<float> detachedBackgroundOpacityOverride() const noexcept override { return norvald::estilo::kAlfaVidro; }

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override { return scaled(980.0F); }
  float preferredHeight() const override { return scaled(720.0F); }
  // 21/12: janela xdg de verdade; o app_id casa com o norvald-configuracoes.desktop no dock
  bool isPersistent() const noexcept override { return true; }
  std::string_view janelaAppId() const noexcept override { return "norvald-configuracoes"; }
  std::string janelaTitulo() const override { return "Configurações"; }
  float janelaLarguraMinima() const override { return scaled(norvald::janela::kLarguraMinima); }
  float janelaAlturaMinima() const override { return scaled(520.0F); }
  float janelaAlturaArrastavel() const override { return scaled(norvald::janela::kAlturaBarra); }
  void onJanelaMaximizada(bool maximizada) override;
  bool isContextActive(std::string_view context) const override { return context == m_secao; }

private:
  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  void refazerNav();
  void refazerPagina();
  void ir(const std::string& secao);
  void executar(const std::string& comando);

  // pedaços da página (.cartao, .c-lin, h2 + .desc)
  std::unique_ptr<Flex> titulo(const std::string& h2, const std::string& desc);
  std::unique_ptr<Flex> cartao();
  std::unique_ptr<Flex> linha(const std::string& texto, const std::string& sub);

  void paginaRede(Flex& c);
  // meia tela do Mac (640): sobra ~350 para a página. 0 = ainda não medida
  [[nodiscard]] bool paginaEstreita(float largura) const { return largura > 0.0F && largura < 480.0F * contentScale(); }
  void redeEnviar();
  void redeConferirTentativa();
  void redeConcluir(norvald::RedeTentativa::Fim fim);
  void redePedidoDoSistema(const NetworkSecretAgent::SecretRequest& pedido);
  void redeRegistrarAgente();
  void redeSoltarAgente();
  void redeAtualizarDepois(int ms);
  std::unique_ptr<Flex> redeCartaoFormulario(float s);
  void redeLinhaDaRede(Flex& redes, const AccessPointInfo& ap, float s);
  void paginaSistema(Flex& c);
  void lerSistema(bool redesenharSempre);
  void paginaBluetooth(Flex& c);
  void paginaDispositivo(Flex& c);
  void paginaPapel(Flex& c);
  // pedaços da página de papel (central_pagina_papel.cpp)
  std::unique_ptr<Node> papelMiniatura(const std::string& caminho, float largura, float altura, float raio,
                                       float desfoque = 0.0F);
  std::unique_ptr<Flex> papelPrevia(float largura);
  std::unique_ptr<Flex> papelInterface();
  std::unique_ptr<Flex> papelTema();
  std::unique_ptr<Flex> papelCores();
  std::unique_ptr<Flex> papelColecoes(float largura);
  void papelDepois(std::function<void()> acao);
  void paginaAparencia(Flex& c);
  void paginaLancador(Flex& c);
  void paginaMotor(Flex& c);
  void paginaCopiados(Flex& c);
  void paginaCelular(Flex& c);
  void paginaEnergia(Flex& c);
  void paginaCofre(Flex& c);
  void paginaSobre(Flex& c);
  // telas novas de 18/12, uma por arquivo (central_pagina_*.cpp)
  void paginaTelas(Flex& c);
  void paginaCaptura(Flex& c);
  void paginaSom(Flex& c);
  void paginaMouse(Flex& c);
  void paginaTouchpad(Flex& c);
  void paginaTeclado(Flex& c);
  void paginaAtalhos(Flex& c);
  void atalhosPreencher(Flex& lista);
  void paginaArmazenamento(Flex& c);
  void armazenamentoMedir();
  void armazenamentoLimpar();
  void paginaPrivacidade(Flex& c);

  std::string m_atalhosBusca;
  norvald::RedeFormulario m_rede;
  norvald::RedeOculta m_redeOculta;
  Timer m_redeRelogio;
  norvald::DataHoraEstado m_dataHora;
  std::string m_atalhosAviso;
  Flex* m_atalhosLista = nullptr;
  std::string m_tecladoAviso;
  norvald::ArmazenamentoEstado m_armazenamento;
  ControlCenterServices m_svc;
  norvald::ContasOnline* m_contas = nullptr;
  norvald::PapelDoDia* m_papel = nullptr;
  // papel: coleção aberta ("" = a grade de coleções) e o período mostrado na prévia (-1 = o de agora)
  std::string m_colAberta;
  int m_horaVer = -1;
  struct ImagemPendente {
    Image* imagem = nullptr;
    std::string caminho;
    int alvo = 0;
    float desfoque = 0.0F;
    bool pronto = false;
  };
  std::vector<ImagemPendente> m_imagens;

  std::string m_secao = "network";
  std::string m_busca;
  std::vector<norvald::ContaOnline> m_contasLidas;
  float m_larguraPagina = 0.0F; // largura útil da página na janela atual
  bool m_contasProntas = false;
  norvald::ContasEstado m_contasEstado;
  norvald::CofrePagina m_cofre;
  norvald::ChavesPagina m_chaves;
  std::string m_abaCofre = "chave"; // chave, senha, app, historico, contas ou sistema
  bool m_navSuja = true;
  bool m_paginaSuja = true;

  // reconstrói Rede, Bluetooth e Dispositivo pouco depois de uma ação, quando o serviço já respondeu
  Timer m_depoisDaAcao;
  // Motor e atividade: último /trabalhos lido (nome, pasta); o pedido é assíncrono e não repete em menos de 5 s
  bool m_motorLido = false;
  bool m_motorNoAr = false;
  bool m_motorEmVoo = false;
  std::chrono::steady_clock::time_point m_motorQuando{};
  std::vector<std::pair<std::string, std::string>> m_motorTrabalhos;
  // Área de transferência: "Limpar histórico" pede um segundo clique
  bool m_copiadosConfirma = false;
  // callbacks do motor não podem tocar no painel depois que ele morre
  std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);

  Button* m_botaoMaximizar = nullptr;
  Flex* m_raiz = nullptr;
  Flex* m_nav = nullptr;
  ScrollView* m_corpo = nullptr;
};
