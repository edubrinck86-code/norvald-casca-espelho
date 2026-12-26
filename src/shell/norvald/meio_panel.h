#pragma once

// Norvald OS (14/12/2026): o painel do meio do protótipo aprovado (#meio), nativo, embaixo da pílula da hora.
// Três colunas no desenho do protótipo: Avisos | Tarefas | Agenda (1fr 1fr 300 px).
// Refeito no mesmo dia: a 1ª versão reaproveitava as abas da central da Noctalia, que trazem o desenho delas
// (abas, lixeira, agenda espremida); na comparação lado a lado não chegava perto. Ficam só os dados: histórico
// de avisos, tarefas do Google (GoogleTarefas) e agenda do Google (CalendarService, conta goa).

#include "shell/control_center/control_center_services.h"
#include "core/timer_manager.h"
#include "shell/norvald/espacos_faixa.h"
#include "shell/norvald/ilha_medidas.h"
#include "shell/panel/panel.h"
#include "system/icon_resolver.h"

#include <set>
#include <chrono>
#include <optional>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Flex;
class Image;
class NorvaldRapidoPanel;
class ScrollView;
class Box;
class Label;

namespace norvald {
  class GoogleTarefas;
  struct Tarefa;
} // namespace norvald

class NorvaldMeioPanel : public Panel {
public:
  NorvaldMeioPanel(ControlCenterServices services, norvald::GoogleTarefas* tarefas);
  ~NorvaldMeioPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override;
  float preferredHeight() const override;
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "top_center"; }
  // v4 (22/12): nasce da pílula da ilha (ganchos do PanelManager)
  float revelaDaLargura() const override { return norvald::ilha::kLarguraPilula; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::OnDemand; }
  bool hasDecoration() const override { return false; }
  void corpoDaMola(float x, float largura, float altura) override;
  std::optional<std::pair<float, float>> tamanhoDoCorpo() const override;
  void setAnimationManager(AnimationManager* mgr) noexcept override;

private:
  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  // .col: padding 14/16 e o cabeçalho .mcab (título + links)
  std::unique_ptr<Flex> coluna(float largura, float respiroH = 16.0F);
  std::unique_ptr<Flex> cabecalho(const char* titulo, float tamanho = 14.0F);

  void refazerAvisos();
  void refazerTarefas();
  void refazerAgenda();
  void refazerHoje();
  void verDia(std::optional<std::chrono::year_month_day> dia);
  // 14/12, ideia dele: os espaços de trabalho em cards lado a lado, no topo deste painel (a pílula da esquerda saiu)
  void refazerFaixa();
  void refazerClima();
  // 20/12 (F6): a ficha do clima (protótipo v3). 21/12: o "Tocando agora" saiu daqui (vive na ilha espiada).
  void mostrarFicha(bool aberta);
  void refazerFicha();
  std::unique_ptr<Flex> cartaoAviso(std::uint32_t id);
  std::unique_ptr<Flex> linhaTarefa(const norvald::Tarefa& t);

  void proximoFiltro();

  ControlCenterServices m_svc;
  norvald::GoogleTarefas* m_tarefas = nullptr;

  Flex* m_externo = nullptr; // faixa dos espaços em cima, colunas embaixo
  Flex* m_clima = nullptr; // chip do clima, vidro próprio à direita da faixa
  Flex* m_raiz = nullptr;
  Box* m_corpo = nullptr; // a bandeja, que estica com a mola
  Flex* m_colHoje = nullptr;
  Label* m_contaAvisos = nullptr;
  Label* m_listaVista = nullptr;
  Label* m_contaTarefas = nullptr;
  std::set<std::uint32_t> m_novos; // o que ainda não tinha sido visto ao abrir: brilha até o painel fechar
  std::optional<std::chrono::year_month> m_mesVisto;
  ScrollView* m_rolaFaixa = nullptr; // os espaços rolam quando passam de uma fileira (até 16)
  Flex* m_ficha = nullptr; // ficha do clima: no lugar das três colunas enquanto aberta
  ScrollView* m_rolaAvisos = nullptr;
  ScrollView* m_rolaTarefas = nullptr;
  Flex* m_colAgenda = nullptr;
  Flex* m_cabTarefas = nullptr;
  Flex* m_colNotas = nullptr;

  // o que cada coluna mostrou por último; mudou → refaz só aquela coluna
  std::uint64_t m_revisaoTarefas = UINT64_MAX;
  std::size_t m_avisosMostrados = SIZE_MAX;
  std::uint32_t m_avisoTopo = 0;
  std::size_t m_eventosMostrados = SIZE_MAX;

  std::string m_filtro;   // vazio = todas as listas; senão o id da lista
  std::optional<std::chrono::year_month_day> m_diaVisto; // vazio = hoje; as setas da agenda mudam
  bool m_tarefasSujas = true;
  bool m_avisosSujos = true;
  bool m_agendaSuja = true;
  bool m_faixaSuja = true;
  norvald::faixa::Espacos m_faixa;

  bool m_fichaAberta = false;
  // 22/12 (ele, protótipo da ilha sozinha aprovado): duas páginas. "Dia" = espaços + avisos | tarefas | agenda;
  // "Sistema" = o painel rápido inteiro, hospedado aqui (o chip da direita saiu do topo)
  enum class Pagina { Dia, Sistema };
  Pagina m_pagina = Pagina::Dia;
  bool m_paginaSuja = true;
  std::unique_ptr<NorvaldRapidoPanel> m_rapido;
  Flex* m_abas = nullptr;
  ScrollView* m_rolaSistema = nullptr;
  Node* m_topoDia = nullptr;
  Node* m_caixaSistema = nullptr;
  // o corpo tem o tamanho da página: inteiro no Dia, justo no Sistema
  std::pair<float, float> m_tamanho{};
  std::pair<float, float> m_alvo{};
  std::uint32_t m_animTamanho = 0;
  Flex* m_topo = nullptr;
  float alturaDoTopo() const;
  void irParaTamanho(float largura, float altura);
  void irPara(Pagina p);
  void refazerAbas();
  void aplicarPagina();
  bool m_fichaSuja = true;
};
