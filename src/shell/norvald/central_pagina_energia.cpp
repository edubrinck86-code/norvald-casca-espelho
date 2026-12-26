// Norvald OS (18/12/2026): Configurações › Energia, reescrita só com os controles que o botão-a-botão manda entrar:
// ao fechar a tampa, economia de bateria e saúde da bateria (só leitura). Fica o modo de energia como escolha única
// (obra C10) e a linha de sessão (Bloquear a Desligar). Saíram "tempo restante", "consumo" e as regras de inatividade
// em texto: eram só leitura, e as regras avançadas já não têm janela (R13). Bateria: o kernel deste Mac não expõe limite
// de carga, então não há controle de limite.

#include "core/deferred_call.h"
#include "dbus/power/power_profiles_service.h"
#include "dbus/upower/upower_service.h"
#include "shell/norvald/bateria_saude.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/economia_bateria.h"
#include "shell/norvald/sessao_janelas.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/padroes.h"
#include "shell/norvald/tampa_logind.h"
#include "shell/panel/panel_manager.h"
#include "system/process.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace e = norvald::estilo;

namespace {

  // 22/12/2026: tempo em "2 h 10 min" / "35 min" para o rótulo do mini-painel da bateria
  std::string duracao(std::int64_t seg) {
    const auto min = seg / 60;
    if (min >= 60) return std::to_string(min / 60) + " h " + std::to_string(min % 60) + " min";
    return std::to_string(min) + " min";
  }

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  // botão de escolha única: o escolhido leva o destaque (como os passos do tamanho da interface)
  std::unique_ptr<Button> escolha(const std::string& texto, bool escolhido, float s, std::function<void()> aoClicar) {
    return ui::button(
        {.text = texto, .fontSize = e::tLegenda * s, .customPalette = norvald::central::botao(escolhido), .paddingV = e::rGrupo * s,
         .paddingH = e::rGrupo * s, .radius = norvald::central::kRaioLinha * s, .onClick = std::move(aoClicar)}
    );
  }

} // namespace

void NorvaldCentralPanel::paginaEnergia(Flex& c) {
  const float s = contentScale();
  std::string desc = "Sem bateria";
  const bool temBateria = m_svc.upower != nullptr && m_svc.upower->state().isPresent;
  if (temBateria) {
    const auto& b = m_svc.upower->state();
    desc = "Bateria " + std::to_string(static_cast<int>(std::lround(b.percentage))) + "%";
    if (b.state == BatteryState::Charging) {
      desc += ", carregando";
    }
  }
  c.addChild(titulo("Energia", desc));

  // 22/12/2026: bateria e saúde viram painel (número grande + medidor) e pares, em vez de linha cinza de texto
  if (temBateria) {
    const auto& b = m_svc.upower->state();
    const float fracao = std::clamp(static_cast<float>(b.percentage) / 100.0F, 0.0F, 1.0F);
    std::string rotulo = "";
    switch (b.state) {
    case BatteryState::Charging:
      rotulo = "Carregando";
      if (b.timeToFull > 0) rotulo += " · " + duracao(b.timeToFull) + " para encher";
      break;
    case BatteryState::Discharging:
      rotulo = "Na bateria";
      if (b.timeToEmpty > 0) rotulo += " · " + duracao(b.timeToEmpty) + " restantes";
      break;
    case BatteryState::FullyCharged: rotulo = "Carga completa"; break;
    case BatteryState::Empty: rotulo = "Vazia"; break;
    default: rotulo = "Na tomada"; break;
    }
    auto topo = ui::row({.align = FlexAlign::Start, .gap = e::rBloco * s});
    topo->addChild(norvald::padroes::miniPainel(std::to_string(static_cast<int>(std::lround(b.percentage))) + "%", rotulo,
                                                fracao, 280 * s, s, norvald::padroes::tomDaFracao(fracao)));
    std::vector<std::pair<std::string, std::string>> pares;
    const auto saude = norvald::BateriaSaude::ler();
    if (saude.saudePorcento) pares.emplace_back("Saúde", std::to_string(*saude.saudePorcento) + "%");
    if (saude.ciclos) pares.emplace_back("Ciclos", std::to_string(*saude.ciclos));
    if (b.energyRate > 0.05) {
      char w[24];
      std::snprintf(w, sizeof w, "%.1f W", b.energyRate);
      pares.emplace_back("Potência", w);
    }
    if (!pares.empty()) topo->addChild(norvald::padroes::chaveValor(pares, s, 240 * s));
    c.addChild(std::move(topo));
  }

  const auto refazer = [this] {
    m_paginaSuja = true;
    PanelManager::instance().refreshPanel("central");
  };

  // modo de energia: um sempre ativo (C10)
  if (m_svc.powerProfiles != nullptr && !m_svc.powerProfiles->profiles().empty()) {
    struct Perfil {
      const char* id;
      const char* nome;
    };
    constexpr Perfil perfis[] = {{"power-saver", "Economia"}, {"balanced", "Equilibrado"}, {"performance", "Desempenho"}};
    const std::string ativo = m_svc.powerProfiles->activeProfile();
    const auto& lista = m_svc.powerProfiles->profiles();
    auto k = cartao();
    auto l = linha("Modo de energia", "Economia dura mais; Desempenho gasta mais");
    for (const auto& p : perfis) {
      if (std::ranges::find(lista, std::string(p.id)) == lista.end()) continue;
      const std::string id = p.id;
      l->addChild(escolha(p.nome, ativo == id, s, [this, id, refazer] {
        if (m_svc.powerProfiles != nullptr) (void)m_svc.powerProfiles->setActiveProfile(id);
        refazer();
      }));
    }
    juntar(*k, std::move(l));
    c.addChild(std::move(k));
  }

  // tampa: o logind decide, com permissão do administrador (aparece a janela de senha do sistema)
  {
    const norvald::TampaLogind tampa;
    const norvald::ConfigTampa atual = tampa.ler();
    const auto aplicar = [this, tampa, atual, refazer](norvald::AcaoTampa nova) {
      if (nova == atual.aoFechar) return;
      norvald::ConfigTampa cfg = atual;
      cfg.aoFechar = nova;
      const char* run = std::getenv("XDG_RUNTIME_DIR");
      const auto args = tampa.prepararAplicacao(cfg, run != nullptr && *run != '\0' ? run : "/tmp");
      if (args.empty()) return;
      process::RunCallbacks cb;
      // a página relê o arquivo: se a pessoa cancelou a senha, o botão volta ao que estava valendo
      cb.onExit = [vivo = std::weak_ptr<bool>(m_vivo), this, refazer](process::RunResult) {
        DeferredCall::callLater([vivo, this, refazer] {
          const auto v = vivo.lock();
          if (v && *v && m_raiz != nullptr && m_secao == "power") refazer();
        });
      };
      (void)process::runAsync(args, std::move(cb));
    };
    auto k = cartao();
    auto l = linha("Ao fechar a tampa", "Quando não há monitor ligado. Com monitor, veja Telas");
    l->addChild(escolha("Suspender", atual.aoFechar == norvald::AcaoTampa::Suspender, s,
                        [aplicar] { aplicar(norvald::AcaoTampa::Suspender); }));
    l->addChild(escolha("Não fazer nada", atual.aoFechar == norvald::AcaoTampa::Ignorar, s,
                        [aplicar] { aplicar(norvald::AcaoTampa::Ignorar); }));
    juntar(*k, std::move(l));
    c.addChild(std::move(k));
  }

  // bateria: economia automática e saúde (só em máquina com bateria)
  if (temBateria) {
    auto k = cartao();
    const bool automatica = norvald::EconomiaBateria::lerAtiva();
    auto l = linha("Economia de bateria",
                   "Abaixo de " + std::to_string(norvald::EconomiaBateria::kLimite) + "% passa para o modo Economia");
    l->addChild(escolha("Nunca", !automatica, s, [refazer] {
      (void)norvald::EconomiaBateria::gravarAtiva(false);
      refazer();
    }));
    l->addChild(escolha("Automática", automatica, s, [refazer] {
      (void)norvald::EconomiaBateria::gravarAtiva(true);
      refazer();
    }));
    juntar(*k, std::move(l));
    c.addChild(std::move(k));
  }

  // sessão: os mesmos comandos do painel de desligar (a janela de confirmação é da obra C1)
  auto botoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  struct Acao {
    const char* texto;
    const char* comando;
    bool principal;
  };
  constexpr Acao acoes[] = {
      {"Bloquear", "session lock", false}, {"Suspender", "session suspend", false},
      {"Reiniciar", "session reboot", false}, {"Sair", "session logout", false},
      {"Desligar", "session shutdown", true},
  };
  for (const auto& a : acoes) {
    const std::string cmd = a.comando;
    botoes->addChild(ui::button(
        {.text = a.texto, .fontSize = e::tCorpo * s, .customPalette = norvald::central::botao(a.principal),
         .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s, .onClick = [this, cmd] {
           PanelManager::instance().closePanelById("central");
           executar(cmd);
         }}
    ));
  }
  auto k2 = cartao();
  auto l2 = linha("Sessão", "");
  l2->addChild(std::move(botoes));
  juntar(*k2, std::move(l2));
  auto l3 = linha("Reabrir os apps ao entrar", "Volta com o que estava aberto, cada um no seu espaço");
  l3->addChild(ui::toggle({.checked = norvald::SessaoJanelas::lerAtiva(), .toggleSize = ToggleSize::Small,
                           .scale = s, .onChange = [refazer](bool ligada) {
                             (void)norvald::SessaoJanelas::gravarAtiva(ligada);
                             refazer();
                           }}));
  juntar(*k2, std::move(l3));
  c.addChild(std::move(k2));
}
