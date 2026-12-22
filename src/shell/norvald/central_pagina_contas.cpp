// Norvald OS (20/12/2026): Cofre e chaves › Contas conectadas. A lista já existia no Cofre; aqui ganha "Reconectar"
// (EnsureCredentials; se só o login pelo navegador resolve, abre a janela do GNOME) e "Adicionar conta", que abre
// a janela das Contas on-line. Texto e regras em ContasLogica.

#include "shell/norvald/central_pagina_contas.h"

#include "shell/norvald/contas_logica.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "system/process.h"
#include "ui/builders.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

namespace e = norvald::estilo;

namespace norvald {
  namespace {

    std::unique_ptr<Flex> cartaoContas(float s) { return central::cartao(s); }

    std::unique_ptr<Flex> linhaContas(const std::string& texto, const std::string& sub, float s) {
      return central::linha(texto, sub, s);
    }

    void juntarContas(Flex& cartao, std::unique_ptr<Flex> l) {
      if (!cartao.children().empty()) {
        cartao.addChild(ui::separator({.color = central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
      }
      cartao.addChild(std::move(l));
    }

    bool temJanelaGoa() { return process::commandExists("gnome-control-center"); }

    // o login (Google, Microsoft) é feito pelo navegador, dentro da janela do GNOME
    void abrirJanelaGoa() {
      PanelManager::instance().closePanelById("central");
      (void)process::launchDetachedTracked({"gnome-control-center", "online-accounts"});
    }

    void aviso(ContasEstado& estado, bool ok) {
      estado.aviso = ContasLogica::avisoReconexao(ok);
      estado.avisoAmbar = !ok;
    }

  } // namespace

  void contasPaginaPreencher(Flex& pagina, const ContasPaginaEntrada& in) {
    const float s = in.escala;
    ContasEstado& estado = *in.estado;

    auto lista = cartaoContas(s);
    if (!in.prontas) {
      juntarContas(*lista, linhaContas("Lendo as contas…", "", s));
    } else if (in.contas == nullptr || in.contas->empty()) {
      juntarContas(*lista, linhaContas("Nenhuma conta conectada",
                                       "Use Adicionar conta para a Agenda e as Tarefas aparecerem na hora", s));
    } else {
      for (const auto& conta : *in.contas) {
        auto l = linhaContas(ContasLogica::rotulo(conta), ContasLogica::subtitulo(conta), s);
        l->addChild(ui::glyph({.glyph = conta.precisaLogin ? "alert-triangle" : "circle-check", .glyphSize = e::iBotao * s,
                               .color = conta.precisaLogin ? e::ambar() : central::cobreA()}));
        if (conta.precisaLogin) {
          const bool emAndamento = estado.reconectando == conta.caminho;
          l->addChild(ui::button(
              {.text = emAndamento ? "Reconectando…" : "Reconectar", .fontSize = e::tLegenda * s,
               .customPalette = central::botao(true), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s,
               .onClick = [in, caminho = conta.caminho] {
                 if (in.servico == nullptr || !in.estado->reconectando.empty()) {
                   return;
                 }
                 in.estado->reconectando = caminho;
                 in.estado->aviso.clear();
                 in.servico->reconectar(caminho, [in](bool ok, const std::string&) {
                   in.estado->reconectando.clear();
                   aviso(*in.estado, ok);
                   // sem credencial renovada, o que resta é o login no navegador
                   if (!ok && temJanelaGoa()) {
                     abrirJanelaGoa();
                     return;
                   }
                   if (in.reler) {
                     in.reler();
                   } else if (in.refazer) {
                     in.refazer();
                   }
                 });
                 if (in.refazer) {
                   in.refazer();
                 }
               }}
          ));
        }
        juntarContas(*lista, std::move(l));
      }
    }
    if (!estado.aviso.empty()) {
      auto l = linhaContas(estado.aviso, "", s);
      juntarContas(*lista, std::move(l));
    }
    pagina.addChild(std::move(lista));

    // Adicionar conta: a janela do GNOME faz o login pelo navegador; sem ela, diz o que falta em vez de um botão morto
    auto adicionar = cartaoContas(s);
    if (temJanelaGoa()) {
      auto l = linhaContas("Adicionar conta", "Google ou Microsoft; o login é feito no navegador, numa janela do sistema", s);
      l->addChild(ui::button({.text = "Adicionar", .fontSize = e::tLegenda * s, .customPalette = central::botao(true),
                              .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s, .onClick = [] { abrirJanelaGoa(); }}));
      juntarContas(*adicionar, std::move(l));
    } else {
      juntarContas(*adicionar, linhaContas("Adicionar conta",
                                           "A janela das Contas on-line do GNOME não está instalada", s));
    }
    pagina.addChild(std::move(adicionar));
  }

} // namespace norvald
