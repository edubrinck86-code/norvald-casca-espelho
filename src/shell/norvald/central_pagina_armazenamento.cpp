// Norvald OS (18/12/2026): Central › Armazenamento (nova). Espaço usado e livre, o que ocupa (Downloads, Documentos,
// Motor, Cache) e "Limpar cache" com confirmação. Sem partições, sistema de arquivos ou montagem: isso fica no
// terminal (decisão dele, 15/12). Recebe também a linha "Disco <ponto>" que saiu da página Máquina (obra M2/R11).

#include "core/deferred_call.h"
#include "shell/norvald/armazenamento_limpeza.h"
#include "shell/norvald/armazenamento_medidor.h"
#include "shell/norvald/armazenamento_pastas.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "render/core/render_styles.h"
#include "system/hardware_info.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <thread>

namespace e = norvald::estilo;

namespace {

  constexpr float kPagina = 688.0F;
  // não medir de novo a cada reconstrução da página (cada clique refaz); depois disto, ao reabrir, mede outra vez
  constexpr auto kValidade = std::chrono::seconds(30);

  // cor de cada categoria: a mesma no ponto da linha e no trecho da barra
  constexpr std::array<std::uint32_t, 4> kCores{0x8fb0d9, 0xdca774, 0xc0795c, 0x7fb88a};

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  RoundedRectStyle preenchido(Color cor, float raio) { return RoundedRectStyle{.fill = cor, .radius = Radii(raio)}; }

  // .c-lin com um ponto de cor antes do texto e o valor à direita
  std::unique_ptr<Flex> linhaDeUso(const std::string& texto, const std::string& sub, std::uint32_t cor,
                                   const std::string& valor, float s) {
    auto col = ui::column({.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F},
                          ui::label({.text = texto, .fontSize = e::tCorpo * s, .color = e::tinta()}));
    if (!sub.empty()) {
      col->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = norvald::central::terciario()}));
    }
    auto ponto = ui::box({.width = 10 * s, .height = 10 * s,
                          .configure = [=](Box& b) { b.setStyle(preenchido(e::rgb(cor), 5 * s)); }});
    auto l = ui::row({.align = FlexAlign::Center, .gap = e::rBloco * s, .paddingV = e::rBloco * s, .paddingH = 0.0F}, std::move(ponto),
                     std::move(col));
    l->addChild(ui::label({.text = valor, .fontSize = e::tCorpo * s, .color = e::tinta()}));
    return l;
  }

} // namespace

// Mede as quatro pastas numa thread: Documentos e o motor podem ter gigas, e a tela não pode congelar esperando.
void NorvaldCentralPanel::armazenamentoMedir() {
  if (m_armazenamento.medindo || m_armazenamento.limpando) {
    return;
  }
  m_armazenamento.medindo = true;
  const auto pastas = norvald::ArmazenamentoPastas::daConta();
  std::weak_ptr<bool> vivo = m_vivo;
  std::thread([this, vivo, pastas] {
    norvald::ArmazenamentoEstado r;
    r.downloads = norvald::ArmazenamentoMedidor::tamanho(pastas.downloads);
    r.documentos = norvald::ArmazenamentoMedidor::tamanho(pastas.documentos);
    r.motor = norvald::ArmazenamentoMedidor::tamanho(pastas.motor);
    r.cache = norvald::ArmazenamentoMedidor::tamanho(pastas.cache);
    const char* h = std::getenv("HOME");
    r.cacheApagavel = norvald::ArmazenamentoLimpeza::medirApagavel(pastas.cache, h != nullptr ? h : "");
    r.disco = norvald::ArmazenamentoMedidor::usoDoDisco(h != nullptr ? h : "/");
    DeferredCall::callLater([this, vivo, r] {
      const auto v = vivo.lock();
      if (!v || !*v) {
        return;
      }
      // o que é do clique (aviso, confirmação) não vem da thread
      auto novo = r;
      novo.medido = true;
      novo.quando = std::chrono::steady_clock::now();
      novo.aviso = m_armazenamento.aviso;
      novo.confirmaLimpar = m_armazenamento.confirmaLimpar;
      novo.limpando = m_armazenamento.limpando;
      m_armazenamento = std::move(novo);
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    });
  }).detach();
}

void NorvaldCentralPanel::armazenamentoLimpar() {
  if (m_armazenamento.limpando) {
    return;
  }
  m_armazenamento.limpando = true;
  m_armazenamento.confirmaLimpar = false;
  const auto pastas = norvald::ArmazenamentoPastas::daConta();
  const char* h = std::getenv("HOME");
  const std::string home = h != nullptr ? h : "";
  std::weak_ptr<bool> vivo = m_vivo;
  std::thread([this, vivo, pastas, home] {
    const std::uint64_t liberado = norvald::ArmazenamentoLimpeza::limpar(pastas.cache, home);
    DeferredCall::callLater([this, vivo, liberado] {
      const auto v = vivo.lock();
      if (!v || !*v) {
        return;
      }
      m_armazenamento.limpando = false;
      m_armazenamento.aviso = liberado > 0 ? "Liberou " + norvald::ArmazenamentoMedidor::formatar(liberado)
                                           : "Não havia nada para limpar";
      m_armazenamento.medido = false; // força nova medição para os números refletirem a limpeza
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    });
  }).detach();
}

void NorvaldCentralPanel::paginaArmazenamento(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Armazenamento", "Quanto espaço sobra e o que está ocupando."));

  auto& st = m_armazenamento;
  const bool velho = st.medido && std::chrono::steady_clock::now() - st.quando > kValidade;
  if ((!st.medido || velho) && !st.medindo && !st.limpando) {
    armazenamentoMedir();
  }

  using M = norvald::ArmazenamentoMedidor;
  const std::string medindo = "Medindo…";
  auto valor = [&](std::uint64_t b) { return st.medido ? M::formatar(b) : medindo; };

  // disco: barra com as quatro categorias e o resto; a linha "Disco <ponto>" é a que saiu da página Máquina
  auto kd = cartao();
  const auto discos = physicalDiskMountPoints();
  if (st.medido && st.disco.total > 0) {
    const double total = static_cast<double>(st.disco.total);
    auto l = linha("Livre no disco", M::formatar(st.disco.usado()) + " em uso de " + M::formatar(st.disco.total));
    l->addChild(ui::label({.text = M::formatar(st.disco.livre), .fontSize = e::tTitulo * s,
                           .fontFamily = std::string(norvald::central::kSerifa), .color = st.disco.fracaoUsada() >= 0.9 ? e::ambar() : e::tinta()}));
    juntar(*kd, std::move(l));

    const float w = (kPagina - 24) * s;
    const float h = 10 * s;
    auto barra = ui::node({.width = w, .height = h});
    barra->addChild(ui::box({.width = w, .height = h, .configure = [=](Box& b) {
                               b.setPosition(0, 0);
                               b.setStyle(preenchido(e::porModoCor(e::rgb(0xe2eeda, 0.12F), e::rgb(e::kLinhaClara, 0.10F)), 5 * s));
                             }}));
    const std::array<std::uint64_t, 4> partes{st.downloads, st.documentos, st.motor, st.cache};
    float x = 0;
    for (std::size_t i = 0; i < partes.size(); ++i) {
      // o trecho nunca passa do fim da barra, mesmo que a soma das pastas passe do "em uso" (pasta em outro disco)
      const float lw = std::min(w - x, static_cast<float>(static_cast<double>(partes[i]) / total) * w);
      if (lw < 1.0F) continue;
      barra->addChild(ui::box({.width = lw, .height = h, .configure = [=, cor = kCores[i]](Box& b) {
                                 b.setPosition(x, 0);
                                 b.setStyle(preenchido(e::rgb(cor), 3 * s));
                               }}));
      x += lw;
    }
    auto folga = ui::column({.align = FlexAlign::Stretch, .paddingV = e::rGrupo * s, .paddingH = 0.0F}, std::move(barra));
    kd->addChild(std::move(folga));
  } else {
    juntar(*kd, linha("Livre no disco", medindo));
  }
  for (const auto& ponto : discos) {
    juntar(*kd, linha("Disco " + ponto, diskUsageLabel(ponto)));
  }
  c.addChild(std::move(kd));

  auto ku = cartao();
  juntar(*ku, linhaDeUso("Downloads", "Arquivos baixados", kCores[0], valor(st.downloads), s));
  juntar(*ku, linhaDeUso("Documentos", "Seus arquivos e pastas de trabalho", kCores[1], valor(st.documentos), s));
  juntar(*ku, linhaDeUso("Motor", "Trabalhos e índices dos documentos", kCores[2], valor(st.motor), s));
  const std::string subCache = st.medido && st.cacheApagavel < st.cache
                                   ? "Cópias temporárias dos apps; " + M::formatar(st.cacheApagavel) + " podem ser limpos aqui"
                                   : std::string("Cópias temporárias dos apps; podem ser apagadas");
  juntar(*ku, linhaDeUso("Cache", subCache, kCores[3], valor(st.cache), s));
  c.addChild(std::move(ku));

  // limpar só o cache: Downloads e Documentos são seus e ficam no Arquivos, com a lixeira
  auto kl = cartao();
  const bool conf = st.confirmaLimpar && !st.limpando;
  std::string sub = "Apaga a cópia temporária dos apps; eles refazem o que precisarem";
  if (st.limpando) sub = "Limpando…";
  else if (conf) sub = "Isto apaga " + valor(st.cacheApagavel) + " de cache e não tem como desfazer";
  else if (!st.aviso.empty()) sub = st.aviso;
  auto l = linha("Limpar cache", sub);
  if (conf) {
    l->addChild(ui::button({.text = "Cancelar", .fontSize = e::tLegenda * s, .customPalette = norvald::central::botao(false),
                            .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s, .onClick = [this] {
                              m_armazenamento.confirmaLimpar = false;
                              m_paginaSuja = true;
                              PanelManager::instance().refreshPanel("central");
                            }}));
  }
  l->addChild(ui::button({.text = conf ? "Confirmar limpar" : "Limpar", .fontSize = e::tLegenda * s,
                          .customPalette = norvald::central::botao(conf), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s,
                          .radius = norvald::central::kRaioLinha * s, .onClick = [this] {
                            if (m_armazenamento.limpando) return;
                            if (!m_armazenamento.confirmaLimpar) {
                              m_armazenamento.confirmaLimpar = true;
                              m_armazenamento.aviso.clear();
                              m_paginaSuja = true;
                              PanelManager::instance().refreshPanel("central");
                            } else {
                              // roda depois do clique: a página se reconstrói e o botão atual morre
                              DeferredCall::callLater([this, vivo = std::weak_ptr<bool>(m_vivo)] {
                                const auto v = vivo.lock();
                                if (v && *v) armazenamentoLimpar();
                              });
                            }
                          }}));
  juntar(*kl, std::move(l));
  c.addChild(std::move(kl));
}
