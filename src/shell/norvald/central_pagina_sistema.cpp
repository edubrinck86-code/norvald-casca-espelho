// Norvald OS (20/12/2026): Configurações › Data, hora e idioma (frente F5). Hora e se está sincronizada, "acertar a hora
// sozinho", relógio de 24 h, fuso (busca) e idioma/formato regional. As escritas vão ao timedated e ao localed, que
// pedem a senha pelo polkit; a página relê o sistema depois, então se a pessoa cancelar a senha a chave volta ao que
// estava valendo. Fica de fora (de propósito, "só o essencial"): fuso automático por IP, data e hora à mão, idioma por app.

#include "config/config_service.h"
#include "core/deferred_call.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/data_hora.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/padroes.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/glyph.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"
#include "ui/controls/toggle.h"

#include <ctime>
#include <string>
#include <utility>

namespace e = norvald::estilo;

namespace {

  constexpr size_t kMaxFusos = 7;

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  std::unique_ptr<Button> escolha(const std::string& texto, bool escolhido, float s, std::function<void()> aoClicar) {
    return ui::button(
        {.text = texto, .fontSize = e::tLegenda * s, .customPalette = norvald::central::botao(escolhido), .paddingV = e::rGrupo * s,
         .paddingH = e::rGrupo * s, .radius = norvald::central::kRaioLinha * s, .onClick = std::move(aoClicar)}
    );
  }

  std::string horaAgora() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[16];
    std::strftime(buf, sizeof buf, "%H:%M:%S", &tm);
    return buf;
  }

} // namespace

// quatro comandos no fundo; quando o último responde, a página se redesenha se algo mudou
void NorvaldCentralPanel::lerSistema(bool redesenharSempre) {
  auto& st = m_dataHora;
  st.redesenhar = st.redesenhar || redesenharSempre;
  if (st.lendo > 0) return;
  const auto guardar = [this, vivo = std::weak_ptr<bool>(m_vivo)](auto campo) {
    ++m_dataHora.lendo;
    return [this, vivo, campo](auto valor) {
      const auto v = vivo.lock();
      if (!v || !*v) return;
      auto& e2 = m_dataHora;
      if (!(e2.*campo == valor)) {
        e2.*campo = std::move(valor);
        e2.redesenhar = true;
      }
      if (--e2.lendo > 0 || !std::exchange(e2.redesenhar, false)) return;
      e2.fresco = true;
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    };
  };
  using E = norvald::DataHoraEstado;
  norvald::DataHora::ler(guardar(&E::hora));
  norvald::IdiomaSistema::ler(guardar(&E::locale));
  if (st.fusos.empty()) norvald::DataHora::listarFusos(guardar(&E::fusos));
  if (st.idiomas.empty()) norvald::IdiomaSistema::listar(guardar(&E::idiomas));
}

void NorvaldCentralPanel::paginaSistema(Flex& c) {
  const float s = contentScale();
  auto& st = m_dataHora;
  if (!std::exchange(st.fresco, false)) lerSistema(false);
  const auto hora = st.hora;
  const auto locale = st.locale;

  c.addChild(titulo("Data, hora e idioma", "Hora, fuso e idioma do sistema."));
  // 22/12/2026: a hora vira herói (Caslon 34), com a data em itálico e o estado do relógio como legenda
  {
    static constexpr const char* kSemana[] = {"domingo", "segunda-feira", "terça-feira", "quarta-feira",
                                              "quinta-feira", "sexta-feira", "sábado"};
    static constexpr const char* kMeses[] = {"janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho",
                                             "agosto", "setembro", "outubro", "novembro", "dezembro"};
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    auto heroi = ui::column({.align = FlexAlign::Start, .gap = e::rColado * s, .paddingV = e::rBloco * s, .paddingH = e::rBloco * s,
                             .fill = e::cartao(), .radius = 12 * s, .border = e::fioCartao(), .borderWidth = 1.0F});
    heroi->addChild(ui::label({.text = horaAgora(), .fontSize = e::tHeroi * s, .fontFamily = e::fonteSerifa,
                               .color = e::tinta(), .maxLines = 1}));
    heroi->addChild(ui::label({.text = std::string("<span font_family=\"Libre Caslon Text\" style=\"italic\">") +
                                       kSemana[tm.tm_wday] + ", " + std::to_string(tm.tm_mday) + " de " +
                                       kMeses[tm.tm_mon] + " de " + std::to_string(tm.tm_year + 1900) + "</span>",
                               .fontSize = e::tSubtitulo * s, .color = e::tinta2(), .maxLines = 1,
                               .configure = [](Label& l) { l.setUseMarkup(true); }}));
    if (hora.lido) {
      heroi->addChild(ui::label({.text = hora.sincronizado ? "relógio sincronizado" : "relógio sem sincronizar",
                                 .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
    }
    c.addChild(std::move(heroi));
    if (!hora.fuso.empty()) {
      c.addChild(norvald::padroes::chaveValor({{"Fuso horário", norvald::DataHora::nomeDoFuso(hora.fuso)}}, s));
    }
  }
  if (!st.aviso.empty()) {
    c.addChild(ui::label({.text = st.aviso, .fontSize = e::tCorpo * s, .color = e::ambar()}));
  }

  // depois de escrever, a página relê o sistema; a falha vira aviso (senha cancelada, sem agente polkit)
  const auto aplicar = [this](const std::vector<std::string>& cmd, const char* falha) {
    m_dataHora.aviso.clear();
    norvald::DataHora::aplicar(cmd, [this, vivo = std::weak_ptr<bool>(m_vivo), falha](bool ok, std::string) {
      DeferredCall::callLater([this, vivo, ok, falha] {
        const auto v = vivo.lock();
        if (!v || !*v) return;
        m_dataHora.aviso = ok ? std::string{} : std::string(falha);
        lerSistema(true);
      });
    });
  };

  // hora: sincronização e relógio de 24 h
  auto hr = cartao();
  if (hora.ntpDisponivel) {
    auto l = linha("Acertar a hora sozinho", "Pela internet");
    l->addChild(ui::toggle({.checked = hora.ntpLigado, .toggleSize = ToggleSize::Small, .onChange = [aplicar](bool on) {
                              aplicar(norvald::DataHora::comandoNtp(on), "Não consegui mudar a hora automática.");
                            }}));
    juntar(*hr, std::move(l));
  } else if (hora.lido) {
    juntar(*hr, linha("Acertar a hora sozinho", "O serviço de hora não está instalado neste sistema"));
  }
  if (m_svc.config != nullptr) {
    const auto& ws = m_svc.config->config().widgets;
    const auto it = ws.find("clock");
    const bool h24 = it == ws.end() || norvald::DataHora::e24h(it->second.getString("format"));
    auto l = linha("Relógio de 24 horas", "Na barra de cima");
    l->addChild(ui::toggle({.checked = h24, .toggleSize = ToggleSize::Small, .onChange = [this](bool on) {
                              if (m_svc.config != nullptr) {
                                (void)m_svc.config->setOverride({"widget", "clock", "format"}, norvald::DataHora::formatoRelogio(on));
                              }
                            }}));
    juntar(*hr, std::move(l));
  }
  c.addChild(std::move(hr));

  // fuso: o atual e a busca; só lista depois de digitar
  auto fu = cartao();
  juntar(*fu, linha("Fuso horário", hora.fuso.empty() ? (st.lendo > 0 ? "Lendo…" : "Não informado") : norvald::DataHora::nomeDoFuso(hora.fuso)));
  auto busca = ui::row(
      {.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = 2 * s, .paddingH = e::rBloco * s, .fill = norvald::central::vela(0.06F),
       .radius = 999.0F, .border = norvald::central::linhaV4(), .borderWidth = 1.0F},
      ui::glyph({.glyph = "search", .glyphSize = e::iTexto * s, .color = norvald::central::terciario()}),
      ui::input({.value = st.busca, .placeholder = "Buscar cidade ou região", .fontSize = e::tCorpo * s, .controlHeight = 30 * s,
                 .horizontalPadding = 0.0F, .clearButtonEnabled = false, .frameVisible = false, .flexGrow = 1.0F,
                 .onChange = [this](const std::string& texto) {
                   // reconstruir a página tira o foco do campo: só muda a busca e redesenha depois do evento
                   m_dataHora.busca = texto;
                   papelDepois([] {});
                 }})
  );
  auto linhaBusca = ui::row({.align = FlexAlign::Center, .paddingV = e::rBloco * s, .paddingH = 0.0F}, std::move(busca));
  juntar(*fu, std::move(linhaBusca));
  const auto achados = norvald::DataHora::filtrarFusos(st.fusos, st.busca, kMaxFusos);
  for (const auto& f : achados) {
    auto l = linha(norvald::DataHora::nomeDoFuso(f), "");
    if (f == hora.fuso) {
      l->addChild(ui::label({.text = "Em uso", .fontSize = e::tLegenda * s, .color = norvald::central::terciario()}));
    } else {
      l->addChild(escolha("Usar", false, s, [this, aplicar, f] {
        m_dataHora.busca.clear();
        aplicar(norvald::DataHora::comandoFuso(f), "Não consegui mudar o fuso horário.");
      }));
    }
    juntar(*fu, std::move(l));
  }
  if (!st.busca.empty() && achados.empty()) {
    juntar(*fu, linha("Nenhum fuso com esse nome", "Tente o nome em inglês da cidade ou da região"));
  }
  c.addChild(std::move(fu));

  // idioma e formato regional (valem na próxima vez que entrar)
  if (!st.idiomas.empty()) {
    auto id = cartao();
    const auto fileira = [&](const char* titulo, const char* sub, bool regional) {
      auto l = linha(titulo, sub);
      const std::string atual = regional ? locale.regional : locale.idioma;
      for (const auto& o : st.idiomas) {
        const std::string cod = o.codigo;
        l->addChild(escolha(o.nome, atual == cod, s, [aplicar, locale, regional, cod] {
          norvald::EscolhaLocale nova = locale;
          if (nova.regional.empty()) nova.regional = nova.idioma;
          (regional ? nova.regional : nova.idioma) = cod;
          aplicar(norvald::IdiomaSistema::comando(nova), "Não consegui mudar o idioma.");
        }));
      }
      return l;
    };
    juntar(*id, fileira("Idioma", "Vale quando você entrar de novo", false));
    juntar(*id, fileira("Formato regional", "Data, número e moeda", true));
    c.addChild(std::move(id));
  }

  // localização do clima: o nome da cidade vai a api.noctalia.dev (geocodificação do serviço de localização) só quando
  // a pessoa clica em Usar, nunca a cada letra; por isso o aviso fica na tela
  if (m_svc.config != nullptr) {
    const auto& loc = m_svc.config->config().location;
    auto lc = cartao();
    juntar(*lc, linha("Localização", loc.address.empty() ? "Coordenadas fixas" : loc.address));
    if (st.cidade.empty()) st.cidade = loc.address;
    auto campo = ui::row(
        {.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = 2 * s, .paddingH = e::rBloco * s, .fill = norvald::central::vela(0.06F),
         .radius = 999.0F, .border = norvald::central::linhaV4(), .borderWidth = 1.0F, .flexGrow = 1.0F},
        ui::input({.value = st.cidade, .placeholder = "Cidade do clima", .fontSize = e::tCorpo * s, .controlHeight = 30 * s,
                   .horizontalPadding = 0.0F, .clearButtonEnabled = false, .frameVisible = false, .flexGrow = 1.0F,
                   .onChange = [this](const std::string& texto) { m_dataHora.cidade = texto; }})
    );
    auto l = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rBloco * s, .paddingH = 0.0F}, std::move(campo));
    l->addChild(escolha("Usar", false, s, [this] {
      if (m_svc.config != nullptr && !m_dataHora.cidade.empty()) {
        (void)m_svc.config->setOverride({"location", "address"}, m_dataHora.cidade);
        papelDepois([] {});
      }
    }));
    juntar(*lc, std::move(l));
    juntar(*lc, linha("", "Ao usar, o nome da cidade é enviado a api.noctalia.dev para achar o lugar no mapa"));
    c.addChild(std::move(lc));
  }
}
