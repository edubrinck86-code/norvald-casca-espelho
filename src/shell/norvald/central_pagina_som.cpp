// Norvald OS (18/12/2026): Configurações › Som. Só os controles que o botão-a-botão manda entrar: volume e aparelho da
// saída, volume e aparelho da entrada, mudo do microfone e teste do microfone. O mudo da saída fica no painel rápido
// (não duplicar). A lógica está em SomAparelhos e TesteMicrofone; aqui só a tela.

#include "config/config_service.h"
#include "core/deferred_call.h"
#include "pipewire/pipewire_service.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/som_aparelhos.h"
#include "shell/norvald/teste_microfone.h"
#include "shell/panel/panel_manager.h"
#include "system/process.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"
#include "ui/controls/select.h"
#include "ui/controls/slider.h"
#include "ui/controls/toggle.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace e = norvald::estilo;

namespace {

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  // roda o processo fora da thread principal e devolve o código de saída já na principal (a tela só mexe nela)
  void executarEDevolver(std::vector<std::string> args, norvald::TesteMicrofone::Terminou fim) {
    process::RunCallbacks cb;
    cb.onExit = [fim](process::RunResult r) {
      const int codigo = r.exitCode;
      DeferredCall::callLater([fim, codigo] { fim(codigo); });
    };
    if (!process::runAsync(args, std::move(cb))) {
      DeferredCall::callLater([fim] { fim(127); });
    }
  }

  // um só para a sessão inteira: o teste continua mesmo se a Central trocar de página
  norvald::TesteMicrofone& testeDoMicrofone() {
    static norvald::TesteMicrofone teste(executarEDevolver);
    return teste;
  }

} // namespace

void NorvaldCentralPanel::paginaSom(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Som", "Volume e aparelhos de saída e de entrada."));

  PipeWireService* audio = m_svc.audio;
  if (audio == nullptr) {
    auto k = cartao();
    juntar(*k, linha("Som indisponível", "O serviço de som não respondeu"));
    c.addChild(std::move(k));
    return;
  }

  // trocar de aparelho reconstrói a página quando o serviço já respondeu (o mesmo atraso da página Dispositivo)
  const auto depois = [this] {
    m_depoisDaAcao.start(std::chrono::milliseconds(400), [this] {
      if (m_raiz != nullptr && m_secao == "sound") {
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }
    });
  };

  // barra de volume: aplica ao arrastar; o número ao lado acompanha sem reconstruir a página (senão o arrasto morre)
  const auto linhaVolume = [&](const std::string& nome, const AudioNode* no, bool saida) {
    auto l = linha(nome, no == nullptr ? "Nenhum aparelho" : "");
    if (no == nullptr) {
      return l;
    }
    // o rótulo nasce depois da barra: a barra guarda o ponteiro por um cesto compartilhado, não por referência local
    auto numero = std::make_shared<Label*>(nullptr);
    const std::uint32_t id = no->id;
    auto barra = ui::slider({.minValue = 0.0, .maxValue = 100.0, .step = 1.0,
                             .value = norvald::SomAparelhos::paraPorcento(no->volume), .width = 220 * s,
                             .onValueChanged = [this, id, saida, numero](double v) {
                               if (*numero != nullptr) (*numero)->setText(std::to_string(static_cast<int>(v)) + "%");
                               if (m_svc.audio == nullptr) return;
                               const float vol = norvald::SomAparelhos::dePorcento(v);
                               saida ? m_svc.audio->setSinkVolume(id, vol) : m_svc.audio->setSourceVolume(id, vol);
                             }});
    l->addChild(std::move(barra));
    l->addChild(ui::label({.out = numero.get(), .text = std::to_string(norvald::SomAparelhos::paraPorcento(no->volume)) + "%",
                           .fontSize = e::tCorpo * s,
                           .color = e::tinta2(), .width = 44 * s}));
    return l;
  };

  const auto linhaAparelho = [&](const std::string& nome, const norvald::ListaAparelhos& lista, bool saida) {
    auto l = linha(nome, lista.nomes.empty() ? "Nenhum aparelho encontrado" : "");
    if (lista.nomes.empty()) {
      return l;
    }
    std::optional<std::size_t> atual;
    if (lista.atual != norvald::ListaAparelhos::kNenhum) atual = lista.atual;
    l->addChild(ui::select({.options = lista.nomes, .selectedIndex = atual, .width = 280 * s,
                            .onSelectionChanged = [this, ids = lista.ids, saida, depois](std::size_t i, std::string_view) {
                              if (m_svc.audio == nullptr || i >= ids.size()) return;
                              saida ? m_svc.audio->setDefaultSink(ids[i]) : m_svc.audio->setDefaultSource(ids[i]);
                              depois();
                            }}));
    return l;
  };

  const auto& estado = audio->state();
  const auto saidas = norvald::SomAparelhos::montar(estado.sinks);
  const auto entradas = norvald::SomAparelhos::montar(estado.sources);

  auto saida = cartao();
  juntar(*saida, linhaVolume("Volume da saída", audio->defaultSink(), true));
  juntar(*saida, linhaAparelho("Aparelho de saída", saidas, true));
  c.addChild(std::move(saida));

  auto entrada = cartao();
  const AudioNode* mic = audio->defaultSource();
  juntar(*entrada, linhaVolume("Volume da entrada", mic, false));
  juntar(*entrada, linhaAparelho("Aparelho de entrada", entradas, false));
  if (mic != nullptr) {
    auto lm = linha("Microfone mudo", "Ligado: ninguém ouve você");
    const std::uint32_t id = mic->id;
    lm->addChild(ui::toggle({.checked = mic->muted, .toggleSize = ToggleSize::Small, .onChange = [this, id](bool mudo) {
                               if (m_svc.audio != nullptr) m_svc.audio->setSourceMuted(id, mudo);
                             }}));
    juntar(*entrada, std::move(lm));

    auto& teste = testeDoMicrofone();
    const auto fase = teste.fase();
    std::string sub = "Grava 3 segundos e toca de volta";
    if (fase == norvald::TesteMicrofone::Fase::Gravando) sub = "Gravando… fale agora";
    else if (fase == norvald::TesteMicrofone::Fase::Tocando) sub = "Tocando o que foi gravado";
    else if (!teste.erro().empty()) sub = teste.erro();
    auto lt = linha("Testar o microfone", sub);
    lt->addChild(ui::button(
        {.text = fase == norvald::TesteMicrofone::Fase::Parado ? "Testar" : "Aguarde", .fontSize = e::tLegenda * s,
         .customPalette = norvald::central::botao(false), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s,
         .onClick = [this] {
           // cada fase redesenha a página, desde que a pessoa ainda esteja nela
           testeDoMicrofone().iniciar([this, vivo = std::weak_ptr<bool>(m_vivo)] {
             const auto v = vivo.lock();
             if (v && *v && m_raiz != nullptr && m_secao == "sound") {
               m_paginaSuja = true;
               PanelManager::instance().refreshPanel("central");
             }
           });
         }}
    ));
    juntar(*entrada, std::move(lt));
  }
  c.addChild(std::move(entrada));
}
