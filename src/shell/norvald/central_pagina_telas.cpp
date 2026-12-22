// Norvald OS (18/12/2026): Configurações › Telas. Só o que o botão-a-botão manda entrar: escala, resolução, taxa de
// atualização, arranjo dos monitores e "usar com a tampa fechada". Espelhar não entrou (ver INTEGRACAO-telas-captura.md).
// Muda na hora pelo wlr-randr e grava o kanshi para valer da próxima vez (AplicadorTelas); a tampa fica com o logind
// (TampaLogind, a mesma classe que a Energia usa para a outra metade da decisão).

#include "shell/norvald/aplicador_telas.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/monitores.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tampa_logind.h"
#include "shell/panel/panel_manager.h"
#include "system/process.h"
#include "ui/builders.h"
#include "ui/controls/toggle.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <type_traits>
#include <cstdlib>
#include <memory>
#include <string>

namespace e = norvald::estilo;
namespace tl = norvald::telas;

namespace {

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  std::unique_ptr<Button> botao(const std::string& texto, bool principal, float s, std::function<void()> aoClicar) {
    return ui::button({.text = texto, .fontSize = e::tLegenda * s, .customPalette = norvald::central::botao(principal),
                       .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .radius = norvald::central::kRaioLinha * s, .onClick = std::move(aoClicar)});
  }

  // posição de v na lista (a atual), com tolerância para taxas e escalas
  template <typename T>
  int indiceDe(const std::vector<T>& lista, T v) {
    for (std::size_t i = 0; i < lista.size(); ++i) {
      if constexpr (std::is_floating_point_v<T>) {
        if (std::abs(lista[i] - v) < 0.005) {
          return static_cast<int>(i);
        }
      } else if (lista[i] == v) {
        return static_cast<int>(i);
      }
    }
    return -1;
  }

  // 22/12/2026: desenho dos monitores na posição real (x, y e tamanho lógicos do wlr-randr). Se dois se sobrepõem
  // (posição desconhecida ou espelhado), alinha lado a lado em vez de desenhar um por cima do outro.
  std::unique_ptr<Flex> desenhoMonitores(const std::vector<tl::Monitor>& monitores, float s) {
    struct Ret {
      const tl::Monitor* m;
      float x, y, w, h;
    };
    std::vector<Ret> rs;
    for (const auto& m : monitores) {
      if (m.ativo && m.larguraLogica() > 0 && m.alturaLogica() > 0) {
        rs.push_back({&m, static_cast<float>(m.x), static_cast<float>(m.y), static_cast<float>(m.larguraLogica()),
                      static_cast<float>(m.alturaLogica())});
      }
    }
    if (rs.empty()) {
      return nullptr;
    }
    bool sobrepoe = false;
    for (std::size_t i = 0; i < rs.size(); ++i) {
      for (std::size_t j = i + 1; j < rs.size(); ++j) {
        sobrepoe = sobrepoe || (rs[i].x < rs[j].x + rs[j].w && rs[j].x < rs[i].x + rs[i].w &&
                                rs[i].y < rs[j].y + rs[j].h && rs[j].y < rs[i].y + rs[i].h);
      }
    }
    if (sobrepoe) {
      float x = 0;
      for (auto& r : rs) {
        r.x = x;
        r.y = 0;
        x += r.w;
      }
    }
    float x0 = rs[0].x, y0 = rs[0].y, x1 = rs[0].x + rs[0].w, y1 = rs[0].y + rs[0].h;
    for (const auto& r : rs) {
      x0 = std::min(x0, r.x);
      y0 = std::min(y0, r.y);
      x1 = std::max(x1, r.x + r.w);
      y1 = std::max(y1, r.y + r.h);
    }
    constexpr float kLarg = 440.0F, kAlt = 150.0F, kNome = 20.0F; // área do desenho; faixa do nome embaixo
    const float escala = std::min(kLarg * s / (x1 - x0), (kAlt * s - kNome * s) / (y1 - y0));
    const float ox = (kLarg * s - (x1 - x0) * escala) / 2;
    const float oy = (kAlt * s - kNome * s - (y1 - y0) * escala) / 2;
    // o principal é o notebook; sem ele, o primeiro (o código não guarda "monitor principal")
    const tl::Monitor* principal = rs[0].m;
    for (const auto& r : rs) {
      if (r.m->interno()) {
        principal = r.m;
        break;
      }
    }
    auto area = ui::node({.width = kLarg * s, .height = kAlt * s});
    for (const auto& r : rs) {
      const bool prin = r.m == principal;
      const float rx = ox + (r.x - x0) * escala, ry = oy + (r.y - y0) * escala;
      const float rw = r.w * escala, rh = r.h * escala;
      area->addChild(ui::box({.fill = norvald::estilo::fio(0.08F, 0.10F),
                              .border = prin ? norvald::estilo::cobre() : norvald::estilo::linhaForte(),
                              .borderWidth = prin ? 2.0F : 1.0F, .radius = 4 * s, .width = rw, .height = rh,
                              .configure = [rx, ry](Box& b) { b.setPosition(rx, ry); }}));
      const std::string nome = r.m->descricao.empty() ? r.m->nome : r.m->descricao;
      area->addChild(ui::label({.text = r.m->interno() ? "Notebook" : nome, .fontSize = e::tLegenda * s, .color = e::tinta2(),
                                .maxWidth = std::max(rw, 60 * s), .maxLines = 1, .textAlign = TextAlign::Center,
                                .configure = [rx, ry, rh, s](Label& l) { l.setPosition(rx, ry + rh + 3 * s); }}));
    }
    auto col = ui::column({.align = FlexAlign::Center, .paddingV = e::rBloco * s, .paddingH = e::rBloco * s, .fill = e::cartao(),
                           .radius = 12 * s, .border = e::fioCartao(), .borderWidth = 1.0F});
    col->addChild(std::move(area));
    return col;
  }

} // namespace

void NorvaldCentralPanel::paginaTelas(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Telas", "Tamanho do texto, resolução e a posição de cada monitor."));

  const tl::AplicadorTelas aplicador;
  const auto monitores = aplicador.ler();
  const bool temExterno = std::ranges::any_of(monitores, [](const tl::Monitor& m) { return m.ativo && !m.interno(); });

  if (auto desenho = desenhoMonitores(monitores, s); desenho != nullptr) {
    c.addChild(std::move(desenho));
  }

  if (monitores.empty()) {
    auto k = cartao();
    juntar(*k, linha("Monitores", "O sistema não informou os monitores (wlr-randr indisponível)"));
    c.addChild(std::move(k));
  }

  // aplica depois do clique: o wlr-randr leva alguns décimos e não pode rodar dentro do evento
  const auto mudar = [this, aplicador, monitores](tl::Mudanca m) {
    papelDepois([aplicador, monitores, m = std::move(m)] { (void)aplicador.aplicar(monitores, m); });
  };

  for (const auto& m : monitores) {
    if (!m.ativo || m.modoAtual() == nullptr) {
      continue;
    }
    const tl::Modo& atual = *m.modoAtual();
    auto k = cartao();
    const std::string nome = m.descricao.empty() ? m.nome : m.descricao;
    juntar(*k, linha(nome + (m.interno() ? " (tela do notebook)" : ""),
                     tl::rotuloResolucao(atual.largura, atual.altura) + " · " + tl::rotuloTaxa(atual.hz) +
                         " · texto e itens a " + tl::rotuloEscala(m.escala)));

    // escala: quatro passos, como o tamanho da interface em Dispositivo
    {
      auto l = linha("Tamanho do texto e dos itens", "Maior deixa tudo maior na tela");
      for (const double passo : tl::escalasOferecidas()) {
        const bool escolhido = std::abs(m.escala - passo) < 0.01;
        l->addChild(botao(tl::rotuloEscala(passo), escolhido, s, [mudar, n = m.nome, passo] {
          tl::Mudanca mu;
          mu.nome = n;
          mu.escala = passo;
          mudar(std::move(mu));
        }));
      }
      juntar(*k, std::move(l));
    }

    // resolução: ‹ anterior | atual | próxima ›, da maior para a menor
    const auto res = tl::resolucoes(m);
    if (res.size() > 1) {
      const int i = indiceDe(res, std::pair<int, int>{atual.largura, atual.altura});
      auto l = linha("Resolução", "A nativa deixa o texto mais nítido");
      const auto ir = [mudar, n = m.nome, res](int alvo) {
        if (alvo < 0 || alvo >= static_cast<int>(res.size())) {
          return;
        }
        tl::Mudanca mu;
        mu.nome = n;
        mu.resolucao = res[static_cast<std::size_t>(alvo)];
        mudar(std::move(mu));
      };
      l->addChild(botao("‹", false, s, [ir, i] { ir(i - 1); }));
      l->addChild(ui::label({.text = tl::rotuloResolucao(atual.largura, atual.altura), .fontSize = e::tCorpo * s,
                             .color = e::tinta()}));
      l->addChild(botao("›", false, s, [ir, i] { ir(i + 1); }));
      juntar(*k, std::move(l));
    }

    // taxa de atualização: só aparece quando o monitor oferece mais de uma nesta resolução
    const auto tx = tl::taxas(m, atual.largura, atual.altura);
    if (tx.size() > 1) {
      const int i = indiceDe(tx, atual.hz);
      auto l = linha("Taxa de atualização", "Mais alta deixa o movimento mais suave");
      const auto ir = [mudar, n = m.nome, tx](int alvo) {
        if (alvo < 0 || alvo >= static_cast<int>(tx.size())) {
          return;
        }
        tl::Mudanca mu;
        mu.nome = n;
        mu.hz = tx[static_cast<std::size_t>(alvo)];
        mudar(std::move(mu));
      };
      l->addChild(botao("‹", false, s, [ir, i] { ir(i - 1); }));
      l->addChild(ui::label({.text = tl::rotuloTaxa(atual.hz), .fontSize = e::tCorpo * s, .color = e::tinta()}));
      l->addChild(botao("›", false, s, [ir, i] { ir(i + 1); }));
      juntar(*k, std::move(l));
    }
    c.addChild(std::move(k));
  }

  // arranjo: onde fica o monitor externo em relação à tela do notebook
  if (temExterno) {
    auto k = cartao();
    const tl::Monitor* interno = nullptr;
    const tl::Monitor* externo = nullptr;
    for (const auto& m : monitores) {
      if (!m.ativo) {
        continue;
      }
      if (m.interno() && interno == nullptr) {
        interno = &m;
      } else if (!m.interno() && externo == nullptr) {
        externo = &m;
      }
    }
    tl::Lado lado = tl::Lado::Direita;
    if (interno != nullptr && externo != nullptr) {
      lado = tl::ladoAtual({interno->x, interno->y, interno->larguraLogica(), interno->alturaLogica()},
                           {externo->x, externo->y, externo->larguraLogica(), externo->alturaLogica()});
    }
    auto l = linha("Posição do monitor externo", "Onde ele fica em relação à tela do notebook");
    for (const tl::Lado alvo : {tl::Lado::Esquerda, tl::Lado::Direita, tl::Lado::Acima, tl::Lado::Abaixo}) {
      l->addChild(botao(tl::rotuloLado(alvo), alvo == lado, s, [mudar, alvo] {
        tl::Mudanca mu;
        mu.lado = alvo;
        mudar(std::move(mu));
      }));
    }
    juntar(*k, std::move(l));
    c.addChild(std::move(k));
  }

  // tampa fechada: aqui só a opção "com monitor"; "suspender ao fechar" é da Energia (mesma TampaLogind)
  {
    auto k = cartao();
    const norvald::TampaLogind logind;
    const norvald::ConfigTampa cfg = logind.ler();
    auto l = linha("Usar com a tampa fechada quando há monitor",
                   "Com um monitor ligado, fechar a tampa não suspende. Pede a sua senha para mudar.");
    l->addChild(ui::toggle({.checked = cfg.comMonitor == norvald::AcaoTampa::Ignorar, .toggleSize = ToggleSize::Small,
                            .onChange = [this, logind, cfg](bool on) {
                              norvald::ConfigTampa nova = cfg;
                              nova.comMonitor = on ? norvald::AcaoTampa::Ignorar : norvald::AcaoTampa::Suspender;
                              const char* rt = std::getenv("XDG_RUNTIME_DIR");
                              const auto cmd = logind.prepararAplicacao(nova, rt != nullptr ? rt : "/tmp");
                              if (!cmd.empty()) {
                                (void)process::runAsync(cmd);
                              }
                              // o logind só muda depois da senha; relê a página e mostra o que de fato ficou
                              m_depoisDaAcao.start(std::chrono::milliseconds(2500), [this] {
                                if (m_raiz != nullptr && m_secao == "screens") {
                                  m_paginaSuja = true;
                                  PanelManager::instance().refreshPanel("central");
                                }
                              });
                            }}));
    juntar(*k, std::move(l));
    c.addChild(std::move(k));
  }
}
