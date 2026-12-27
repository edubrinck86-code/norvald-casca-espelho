#pragma once

// Norvald OS: o app Tarefas (protótipo prototipo-apps/tarefas.js, modelo Todoist), janela nossa dentro da casca
// sobre o Google Tasks. Mesmo molde do Arquivos: xdg-toplevel com a barra desenhada por nós.
// Um arquivo por parte: janela (ciclo de vida e cena), ações, teclado, lateral, lista, quadro, compor, detalhe.

#include "core/timer_manager.h"
#include "render/animation/animation_manager.h"
#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "shell/norvald/janela_bordas.h"
#include "shell/norvald/tarefas_frase.h"
#include "shell/norvald/tarefas_modelo.h"
#include "shell/norvald/tarefas_visoes.h"
#include "ui/controls/scroll_view.h"
#include "wayland/toplevel_surface.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class ConfigService;
class Flex;
class Input;
class RenderContext;
class WaylandConnection;
struct KeyboardEvent;
struct PointerEvent;
struct wl_surface;

namespace norvald {
  class GoogleTarefas;

  // o link "Abrir Tarefas" (painel do meio) chama isto, sem conhecer a janela
  std::function<void()>& abrirTarefas();
} // namespace norvald

class NorvaldTarefasJanela {
public:
  NorvaldTarefasJanela() = default;
  ~NorvaldTarefasJanela();
  NorvaldTarefasJanela(const NorvaldTarefasJanela&) = delete;
  NorvaldTarefasJanela& operator=(const NorvaldTarefasJanela&) = delete;

  void initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config,
                  norvald::GoogleTarefas* servico);
  void abrir();
  void fechar();
  [[nodiscard]] bool aberta() const noexcept { return m_surface != nullptr && m_surface->isRunning(); }
  [[nodiscard]] bool ownsKeyboardSurface(wl_surface* surface) const noexcept;
  [[nodiscard]] wl_surface* superficie() const noexcept { return aberta() ? m_surface->wlSurface() : nullptr; }
  void repintar() { if (aberta()) m_surface->requestRedraw(); } // as cores mudaram
  void refazer() { servicoMudou(); }                             // letra ou medidas mudaram
  // o serviço mudou (chegou a leitura, falhou, outra tela marcou algo)
  void servicoMudou();

  bool onPointerEvent(const PointerEvent& event);
  void onKeyboardEvent(const KeyboardEvent& event);

private:
  enum class Vista { Entrada, Hoje, EmBreve, Filtros, Etiqueta, Lista, Prioridade1, SemData, Concluidas, Busca };

  // o que se está escrevendo na adição rápida (sobrevive às repinturas)
  struct Composicao {
    bool aberta = false;
    std::string texto;
    std::string descricao;
    std::string data;     // data escolhida no chip ou na coluna do quadro
    std::string listaId;  // lista escolhida no botão
    int prioridade = 0;   // escolhida no chip
  };

  // janela e cena (tarefas_janela.cpp)
  void prepareFrame();
  void montar(float largura, float altura);
  void destruir();
  void sujar(bool lateral, bool centro, bool detalhe);
  void pintar();
  [[nodiscard]] float escala() const;
  [[nodiscard]] bool focoDentro(const Node* raiz) const;
  void limpar(Node* caixa); // tira os filhos, soltando o foco antes

  // ações (tarefas_acoes.cpp)
  void irPara(Vista vista, std::string alvo = {});
  void concluir(const std::string& id);
  void efetivarConclusoes();
  void apagar(const std::string& id);
  void abrirDetalhe(const std::string& id);
  void fecharDetalhe();
  void abrirComposicao(const std::string& data = {});
  void fecharComposicao();
  void salvarComposicao();
  void avisoCurto(std::string texto, std::function<void()> desfazer = {});
  void desfazer();
  void reagendarAtrasadas();
  void selecionar(int passo);
  void reordenar(int passo);
  [[nodiscard]] const norvald::Tarefa* tarefa(const std::string& id) const;
  [[nodiscard]] std::string listaDaVista() const; // onde uma tarefa nova nasce
  [[nodiscard]] std::string nomeDaLista(const std::string& id) const;

  // partes (um arquivo cada)
  void refazerLateral();
  void refazerCentro();
  void refazerQuadro();
  void refazerCompor(Flex& onde);
  void refazerPrevia(); // os chips do que a adição rápida entendeu
  void refazerDetalhe();
  void refazerAviso();
  [[nodiscard]] std::unique_ptr<Node> linhaDaTarefa(const norvald::Tarefa& t, bool mostrarLista);
  [[nodiscard]] norvald::tarefas::Frase fraseAtual() const;

  WaylandConnection* m_wayland = nullptr;
  RenderContext* m_render = nullptr;
  ConfigService* m_config = nullptr;
  norvald::GoogleTarefas* m_servico = nullptr;

  AnimationManager m_animacoes;
  std::unique_ptr<Node> m_cena;
  std::unique_ptr<ToplevelSurface> m_surface;
  norvald::BordasDaJanela m_bordas;
  InputDispatcher m_entrada;
  bool m_ponteiroDentro = false;

  Vista m_vista = Vista::Hoje;
  std::string m_alvo;  // id da lista ou nome da etiqueta
  std::string m_busca;
  std::string m_sel;   // tarefa escolhida pelo teclado
  std::string m_detalheId;
  Composicao m_compor;
  bool m_novaLista = false;
  bool m_focarCompor = false;
  bool m_focarDescricao = false;
  bool m_focarNovaLista = false;
  bool m_focarBusca = false;

  std::vector<std::string> m_ordem;        // ids na ordem em que aparecem
  std::map<std::string, Node*> m_linhas;   // para rolar até a escolhida e apagar a concluída
  std::vector<std::string> m_saindo;       // marcadas, esperando o fim da animação
  Timer m_prazoSaida;

  std::string m_aviso;
  std::function<void()> m_desfazer;
  Timer m_prazoAviso;
  std::function<void()> m_ultimoDesfazer;

  bool m_sujoLateral = true, m_sujoCentro = true, m_sujoDetalhe = true, m_sujoAviso = true;
  Flex* m_raiz = nullptr;
  Flex* m_lateral = nullptr;
  Flex* m_centro = nullptr;
  ScrollView* m_rolagemCentro = nullptr;
  Input* m_campoBusca = nullptr;
  Input* m_campoNome = nullptr;
  Input* m_campoDescricao = nullptr;
  float m_larguraCentro = 0.0F;
  Flex* m_chips = nullptr;
  Input* m_campoLista = nullptr;
  Node* m_det = nullptr;
  Flex* m_detCorpo = nullptr;
  Node* m_toast = nullptr;
  float m_detX = 0.0F; // 0 = painel fora; 1 = inteiro na tela
  bool m_detSaindo = false;
  bool m_removerDet = false;

  ScrollViewState m_rolaLateral;
  ScrollViewState m_rolaCentro;
  ScrollViewState m_rolaQuadro;
  ScrollViewState m_rolaDetalhe;
};
