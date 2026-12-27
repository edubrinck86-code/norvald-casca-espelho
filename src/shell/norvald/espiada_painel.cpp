#include "shell/norvald/espiada_painel.h"

#include "calendar/calendar_service.h"
#include "compositors/compositor_platform.h"
#include "core/deferred_call.h"
#include "dbus/mpris/mpris_art.h"
#include "notification/notification_manager.h"
#include "render/animation/animation_manager.h"
#include "render/scene/input_area.h"
#include "shell/norvald/espiada_controle.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::espiada {

  namespace {
    constexpr float kBolinha = 6.0F;
    constexpr float kBolinhaLonga = 16.0F;
    constexpr float kAlvo = 14.0F;
    constexpr float kRodape = 16.0F; // das bolinhas até a beira de baixo

    void abrirIlha(const char* pagina) {
      PanelManager::instance().openPanel(
          "control-center", PanelOpenRequest{.output = Controle::instancia().saida(), .context = pagina}
      );
    }

    // a sombra em volta ganha a cor do aviso que ainda não foi visto
    Color corDaSombra(Tom t) {
      switch (t) {
      case Tom::Urgente: return colorForRole(ColorRole::Error);
      case Tom::Zap: return rgba(0.145F, 0.647F, 0.341F, 1.0F);
      case Tom::Comum: break;
      }
      return colorForRole(ColorRole::Primary);
    }
  } // namespace

  Painel::Dados Painel::ler() const {
    Dados d;
    if (m_svc.calendar != nullptr && m_svc.calendar->hasData()) {
      d.proximo = proximo(m_svc.calendar->snapshot().events, std::chrono::system_clock::now());
    }
    if (const auto t = m_svc.mpris != nullptr ? m_svc.mpris->activePlayer() : std::nullopt; t.has_value()) {
      d.tocando = std::format(
          "{}|{}|{}|{}|{}|{}|{}{}|{}", t->busName, t->playbackStatus, t->title, mpris::joinArtists(t->artists),
          mpris::effectiveArtUrl(*t), t->loopStatus, t->canGoNext, t->canGoPrevious, tempo(0, t->lengthUs).total
      );
    }
    if (m_svc.notifications != nullptr) {
      for (const auto& h : m_svc.notifications->history()) {
        if (!h.seen) {
          d.aviso = &h.notification;
          d.tom = std::max(d.tom, tom(h.notification));
        }
      }
    }
    return d;
  }

  std::string Painel::assinatura(const Dados& d) {
    return std::format(
        "{}|{}{}|{}|{}|{}|{}|{}", d.proximo.titulo, d.proximo.numero, d.proximo.unidade, d.proximo.depois, d.tocando,
        d.aviso != nullptr ? d.aviso->id : 0U, d.aviso != nullptr ? d.aviso->summary + d.aviso->body : std::string{},
        static_cast<int>(d.tom)
    );
  }

  void Painel::create() {
    const r::Escopo relevo;
    const float s = contentScale();
    auto raiz = ui::column({.out = &m_raiz});
    auto corpo = ui::row({.out = &m_corpo, .participatesInLayout = false});
    corpo->setRadius(kRaio * s);
    corpo->setFill(r::bandeja());
    corpo->setBorder(e::aro(), Style::borderWidth);
    corpo->setHitTestVisible(false);
    raiz->addChild(std::move(corpo));
    raiz->addChild(ui::inputArea({
        .out = &m_area,
        .x = 0.0F,
        .y = 0.0F,
        .width = preferredWidth(),
        .height = preferredHeight(),
        .participatesInLayout = false,
        .onClick =
            [](const InputArea::PointerData&) {
              DeferredCall::callLater([] { PanelManager::instance().closePanelById(kPainel); });
            },
        .onAxisHandler =
            [this](const InputArea::PointerData& d) {
              const float passo = d.scrollSteps();
              const auto desde = std::chrono::steady_clock::now() - m_apertou;
              if (passo == 0.0F || !rodaVale(std::chrono::duration_cast<std::chrono::milliseconds>(desde).count())) {
                return true;
              }
              if (d.scrollStepStartsGesture()) { // um assunto por gesto, por mais que o dedo ande
                if (passo > 0.0F) {
                  irPara(m_indice + 1);
                } else if (m_indice > 0) {
                  irPara(m_indice - 1);
                }
              }
              return true;
            },
    }));
    setRoot(std::move(raiz));
    m_folhas.clear();
    m_bolinhas = nullptr;
    m_suja = true;
  }

  void Painel::agirNoAviso(std::uint32_t id, const std::string& chave) {
    if (m_svc.notifications == nullptr) {
      return;
    }
    // a autorização de subir a janela sai na hora do clique
    const std::string senha =
        m_svc.platform != nullptr ? m_svc.platform->requestActivationToken(m_svc.platform->lastPointerSurface()) : "";
    (void)m_svc.notifications->invokeAction(id, chave, senha, true);
    PanelManager::instance().closePanelById(kPainel);
  }

  void Painel::refazer() {
    m_suja = false;
    if (m_area == nullptr) {
      return;
    }
    const r::Escopo relevo;
    const float s = contentScale();
    const Dados d = ler();
    m_assinatura = assinatura(d);
    m_corpo->setBackgroundFinish([temAviso = d.aviso != nullptr, qual = d.tom, s](RoundedRectStyle& st) {
      r::subir(st);
      if (temAviso) {
        st.relief.glow = corDaSombra(qual);
        st.relief.glow.a = 0.55F;
        st.relief.glowBlur = 13.0F * s;
      }
    });
    // refazer não tira ninguém do assunto em que está
    const std::optional<Assunto> antes = m_folhas.empty() ? std::nullopt : std::optional{m_folhas[m_indice].qual};
    if (m_animations != nullptr) {
      m_animations->cancelForOwner(m_area);
    }
    m_barra = {};
    m_capa = {};
    m_folhas.clear();
    while (!m_area->children().empty()) {
      (void)m_area->removeChild(m_area->children().back().get());
    }
    m_bolinhas = nullptr;
    const auto por = [&](Assunto qual, Tamanho t, std::unique_ptr<InputArea> pagina) {
      m_folhas.push_back({qual, t, static_cast<InputArea*>(m_area->addChild(std::move(pagina)))});
    };

    if (d.aviso != nullptr) {
      const std::uint32_t id = d.aviso->id;
      const bool vivo = m_svc.notifications->hasPendingDBusClose(id);
      Acoes acoes;
      for (std::size_t i = 0; vivo && i + 1 < d.aviso->actions.size() && acoes.size() < 3; i += 2) {
        if (d.aviso->actions[i] != "default" && d.aviso->actions[i] != "inline-reply") {
          acoes.emplace_back(d.aviso->actions[i], d.aviso->actions[i + 1]);
        }
      }
      const bool leva = vivo && std::ranges::contains(d.aviso->actions, "default");
      por(Assunto::Aviso, tamanho(Assunto::Aviso, !acoes.empty()),
          paginaAviso(
              *d.aviso, acoes, s,
              [this, id, leva] { leva ? agirNoAviso(id, "default") : abrirIlha("notifications"); },
              [this, id](const std::string& chave) { agirNoAviso(id, chave); }
          ));
    }
    if (const auto t = m_svc.mpris != nullptr ? m_svc.mpris->activePlayer() : std::nullopt; t.has_value()) {
      m_capa.caminho = mpris::resolveArtworkSource(
          m_svc.httpClient, m_capasBaixando, mpris::effectiveArtUrl(*t),
          [this] {
            m_suja = true;
            PanelManager::instance().refreshPanel(kPainel);
          },
          m_vivo
      );
      por(Assunto::Tocando, tamanho(Assunto::Tocando),
          paginaTocando(*m_svc.mpris, s, m_capa, m_barra, [] { abrirIlha("media"); }, [this] {
            m_apertou = std::chrono::steady_clock::now();
          }));
    }
    if (d.proximo.ha || m_folhas.empty()) {
      const Proximo ficha = d.proximo.ha
          ? d.proximo
          : Proximo{.titulo = "Nada marcado", .numero = "0", .unidade = "avisos", .horario = "Sem compromissos por vir"};
      por(Assunto::Proximo, tamanho(Assunto::Proximo), paginaProximo(ficha, s, [] { abrirIlha("home"); }));
    }

    const auto onde = std::ranges::find_if(m_folhas, [&](const Folha& f) { return antes == f.qual; });
    m_indice = onde == m_folhas.end() ? 0 : static_cast<std::size_t>(onde - m_folhas.begin());
    m_posicao = static_cast<float>(m_indice);
    m_tamanho = m_folhas[m_indice].tamanho;
    refazerBolinhas();
    posicionar();
  }

  void Painel::refazerBolinhas() {
    const float s = contentScale();
    auto linha = ui::row({.out = &m_bolinhas, .align = FlexAlign::Center, .participatesInLayout = false});
    if (m_folhas.size() > 1) {
      for (std::size_t i = 0; i < m_folhas.size(); ++i) {
        auto alvo = ui::inputArea({
            .width = (kBolinhaLonga + kBolinha) * s,
            .height = kAlvo * s,
            .onClick = [this, i](const InputArea::PointerData&) { irPara(i); },
        });
        alvo->addChild(ui::row({.out = &m_folhas[i].bolinha, .height = kBolinha * s, .participatesInLayout = false}));
        m_folhas[i].bolinha->setRadius(kBolinha * 0.5F * s);
        linha->addChild(std::move(alvo));
      }
    }
    m_area->addChild(std::move(linha));
  }

  void Painel::irPara(std::size_t indice) {
    if (indice >= m_folhas.size() || indice == m_indice || m_animations == nullptr) {
      return;
    }
    m_indice = indice;
    const float de = m_posicao;
    const auto antes = m_tamanho;
    m_animations->cancelForOwner(m_area);
    m_animations->animate(
        0.0F, 1.0F, kMolaMs, Easing::Linear,
        [this, de, antes](float t) {
          const float p = mola(t);
          m_posicao = de + (static_cast<float>(m_indice) - de) * p;
          m_tamanho = entre(antes, m_folhas[m_indice].tamanho, p);
          posicionar();
          PanelManager::instance().requestRedraw();
        },
        {}, m_area
    );
    PanelManager::instance().requestFrameTick();
  }

  // só o assunto da vez recebe o ponteiro; o que saiu fica invisível e não gasta desenho
  void Painel::posicionar() {
    const float s = contentScale();
    const float meio = kSombra + kMaior.largura * 0.5F;
    const Tamanho corpo = entre(kPilula, m_tamanho, m_nascido);
    m_corpo->setPosition((meio - corpo.largura * 0.5F) * s, kSombraTopo * s);
    m_corpo->setSize(corpo.largura * s, corpo.altura * s);
    // o texto só aparece quando o corpo já tem lugar para ele
    const float nitido = std::clamp((m_nascido - 0.45F) / 0.45F, 0.0F, 1.0F);
    for (std::size_t i = 0; i < m_folhas.size(); ++i) {
      auto& f = m_folhas[i];
      const float longe = static_cast<float>(i) - m_posicao;
      f.area->setPosition((meio - f.tamanho.largura * 0.5F + longe * kPasso) * s, (kSombraTopo + kTopo) * s);
      f.area->setOpacity(opacidade(longe) * nitido);
      f.area->setHitTestVisible(i == m_indice);
      if (f.bolinha != nullptr) {
        const float viva = std::clamp(1.0F - std::abs(longe), 0.0F, 1.0F);
        const float w = kBolinha + (kBolinhaLonga - kBolinha) * viva;
        f.bolinha->setSize(w * s, kBolinha * s);
        f.bolinha->setPosition((kBolinhaLonga + kBolinha - w) * 0.5F * s, (kAlvo - kBolinha) * 0.5F * s);
        f.bolinha->setFill(i == m_indice ? colorSpecFromRole(ColorRole::Primary) : e::fioForte());
      }
    }
    if (m_bolinhas != nullptr) {
      const float w = static_cast<float>(m_folhas.size()) * (kBolinhaLonga + kBolinha);
      m_bolinhas->setPosition((meio - w * 0.5F) * s, (kSombraTopo + m_tamanho.altura - kRodape) * s);
      m_bolinhas->setOpacity(nitido);
    }
  }

  void Painel::onOpen(std::string_view /*contexto*/) {
    m_suja = true;
    m_nascido = 0.0F;
    if (m_animations != nullptr) {
      m_animations->animate(
          0.0F, 1.0F, kMolaMs, Easing::Linear,
          [this](float t) {
            m_nascido = mola(t);
            if (m_corpo != nullptr) {
              posicionar();
            }
            PanelManager::instance().requestRedraw();
          },
          {}, m_corpo
      );
    } else {
      m_nascido = 1.0F;
    }
    // o player e os avisos mudam sem avisar o painel: olha a cada 300 ms, só enquanto aberta, e só redesenha se mudou
    m_relogio.startRepeating(std::chrono::milliseconds(300), [this] {
      if (m_area != nullptr && assinatura(ler()) != m_assinatura) {
        PanelManager::instance().refreshPanel(kPainel);
      } else if (m_svc.mpris != nullptr && m_barra.andar(*m_svc.mpris)) {
        PanelManager::instance().requestLayout();
      }
    });
  }

  void Painel::onClose() {
    m_relogio.stop();
    m_raiz = m_corpo = m_bolinhas = nullptr;
    m_area = nullptr;
    m_folhas.clear();
    m_indice = 0;
    m_capa = {};
    m_barra = {};
    m_assinatura.clear();
    clearReleasedRoot();
    Controle::instancia().painelFechou();
  }

  void Painel::onPonteiro(bool dentro) {
    dentro ? Controle::instancia().painelEntrou() : Controle::instancia().painelSaiu();
  }

  void Painel::doLayout(Renderer& renderer, float largura, float altura) {
    if (m_raiz == nullptr) {
      return;
    }
    m_raiz->setSize(largura, altura);
    m_raiz->layout(renderer);
    m_area->layout(renderer); // fora do fluxo da raiz
    if (m_bolinhas != nullptr) {
      m_bolinhas->layout(renderer);
    }
    posicionar();
  }

  void Painel::doUpdate(Renderer& renderer) {
    if (m_raiz == nullptr) {
      return;
    }
    if (m_suja || assinatura(ler()) != m_assinatura) {
      refazer();
    }
    if (m_capa.imagem != nullptr && !m_capa.pronta && !m_capa.caminho.empty()) {
      m_capa.pronta = m_capa.imagem->setSourceFile(
          renderer, m_capa.caminho,
          {.targetSize = static_cast<int>(kCapa * contentScale()), .mipmap = true, .centerSquareCrop = true}
      );
    }
  }

} // namespace norvald::espiada
