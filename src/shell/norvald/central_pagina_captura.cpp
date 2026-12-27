// Norvald OS (18/12/2026): Configurações › Captura. Só o que o botão-a-botão manda entrar: modo, tecla, copiar sozinho
// e mostrar prévia. Quem captura é o serviço que a casca já tem (noctalia msg screenshot-*); aqui só se escolhe qual
// comando a tecla chama (wayfire.ini) e se liga duas opções do [shell.screenshot] do config.

#include "config/config_service.h"
#include "shell/norvald/captura_atalho.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/wayfire_ini.h"
#include "ui/builders.h"
#include "ui/controls/toggle.h"

#include <memory>
#include <string>

namespace e = norvald::estilo;
namespace cp = norvald::captura;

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

} // namespace

void NorvaldCentralPanel::paginaCaptura(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Captura", "Tirar foto da tela com uma tecla."));

  const WayfireIni leitor;
  const cp::Atalho atual = cp::lerAtalho(leitor);
  auto k = cartao();

  // modo: o comando que a tecla chama; só grava se já há uma tecla, senão a escolha do modo não teria efeito
  {
    auto l = linha("O que capturar", "O que a tecla de captura fotografa");
    for (const cp::Modo modo : {cp::Modo::Regiao, cp::Modo::Janela, cp::Modo::TelaInteira}) {
      l->addChild(botao(cp::rotuloModo(modo), modo == atual.modo, s, [this, atual, modo] {
        papelDepois([atual, modo] {
          WayfireIni ini;
          cp::Atalho novo = atual;
          novo.modo = modo;
          if (novo.combo.empty()) {
            novo.combo = cp::teclasOferecidas().front().combo;
          }
          (void)cp::gravarAtalho(ini, novo);
        });
      }));
    }
    juntar(*k, std::move(l));
  }

  // tecla: Print, ou Shift+Super+4 para quem vem do Mac (o teclado dele não tem Print)
  {
    auto l = linha("Tecla de captura", atual.combo.empty() ? "Ainda sem tecla" : "A tecla que tira a captura");
    for (const auto& t : cp::teclasOferecidas()) {
      l->addChild(botao(t.rotulo, cp::mesmoCombo(t.combo, atual.combo), s, [this, atual, t] {
        papelDepois([atual, t] {
          WayfireIni ini;
          cp::Atalho novo = atual;
          novo.combo = t.combo;
          (void)cp::gravarAtalho(ini, novo);
        });
      }));
    }
    juntar(*k, std::move(l));
  }

  if (m_svc.config != nullptr) {
    const auto& cfg = m_svc.config->config().shell.screenshot;

    auto copiar = linha("Copiar sozinho", "A imagem vai para a área de transferência assim que sai");
    copiar->addChild(ui::toggle({.checked = cfg.copyToClipboard, .toggleSize = ToggleSize::Small,
                                 .onChange = [this](bool on) {
                                   if (m_svc.config != nullptr) {
                                     (void)m_svc.config->setOverride({"shell", "screenshot", "copy_to_clipboard"}, on);
                                   }
                                 }}));
    juntar(*k, std::move(copiar));

    // a prévia é o editor da casca: abre com a imagem, e ali ficam Copiar, Salvar e desenhar
    auto previa = linha("Mostrar prévia depois de capturar", "Abre a imagem com as ações: copiar, salvar e anotar");
    previa->addChild(ui::toggle({.checked = cfg.annotate, .toggleSize = ToggleSize::Small,
                                 .onChange = [this](bool on) {
                                   if (m_svc.config != nullptr) {
                                     (void)m_svc.config->setOverride({"shell", "screenshot", "annotate"}, on);
                                   }
                                 }}));
    juntar(*k, std::move(previa));
  }
  c.addChild(std::move(k));
}
