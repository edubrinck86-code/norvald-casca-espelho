#pragma once

// Norvald OS: o app Agenda (protótipo prototipo-apps/agenda.js, modelo Google Agenda), janela nossa dentro da
// casca, no molde da janela Arquivos. Uma parte por arquivo: agenda_janela (vida da janela e entrada),
// _barra (título, navegação e lateral), _grade (semana e dia), _mes (mês e programação), _balao (detalhe,
// criação rápida e perguntas), _edicao (painel de edição) e _arrasto.

#include "core/timer_manager.h"
#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "shell/norvald/agenda_geometria.h"
#include "shell/norvald/agenda_servico.h"
#include "shell/norvald/janela_bordas.h"
#include "ui/controls/scroll_view.h"
#include "wayland/toplevel_surface.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class CalendarService;
class ConfigService;
class Flex;
class HttpClient;
class Input;
class Label;
class RenderContext;
class Renderer;
class WaylandConnection;
struct KeyboardEvent;
struct PointerEvent;
struct wl_surface;

namespace norvald {
  class GoaToken;
}

class NorvaldAgendaJanela {
public:
  NorvaldAgendaJanela() = default;
  ~NorvaldAgendaJanela();
  NorvaldAgendaJanela(const NorvaldAgendaJanela&) = delete;
  NorvaldAgendaJanela& operator=(const NorvaldAgendaJanela&) = delete;

  void initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config, HttpClient* http,
                  CalendarService* calendario, norvald::GoaToken* token) {
    ligarServico(config, http, calendario, token);
    ligarTela(wayland, render);
  }
  // o app separado responde pedidos sem ter tela
  void ligarServico(ConfigService* config, HttpClient* http, CalendarService* calendario, norvald::GoaToken* token);
  void ligarTela(WaylandConnection& wayland, RenderContext* render) {
    m_wayland = &wayland;
    m_render = render;
  }
  // chamado quando o serviço muda, com ou sem janela
  void aoMudar(std::function<void()> f) { m_aoMudar = std::move(f); }

  // data "AAAA-MM-DD"; vazia abre onde estava (ou em hoje)
  void abrir(const std::string& data = "");
  void fechar();
  // a porta dos apps usa o mesmo serviço da janela, aberta ou não
  [[nodiscard]] norvald::agenda::Servico* servico() const noexcept { return m_servico.get(); }
  [[nodiscard]] bool aberta() const noexcept { return m_surface != nullptr && m_surface->isRunning(); }
  [[nodiscard]] bool ownsKeyboardSurface(wl_surface* surface) const noexcept;
  [[nodiscard]] wl_surface* superficie() const noexcept { return aberta() ? m_surface->wlSurface() : nullptr; }
  void repintar() { if (aberta()) m_surface->requestRedraw(); } // as cores mudaram
  void refazer() { sujar(true, true, true, m_sobre != Sobre::Editor && m_sobre != Sobre::Criar); } // letra ou medidas

  bool onPointerEvent(const PointerEvent& event);
  void onKeyboardEvent(const KeyboardEvent& event);

private:
  using Dia = norvald::agenda::Dia;
  using Evento = norvald::agenda::Evento;
  using Rascunho = norvald::agenda::Rascunho;
  using Alcance = norvald::agenda::Alcance;

  enum class Vista { Semana, Dia, Mes, Programacao };
  enum class Sobre { Nada, Balao, Criar, Editor, Pergunta };

  // o que o ponteiro acerta na grade (os botões são do InputDispatcher)
  struct Alvo {
    enum class Tipo { Evento, Esticar, Coluna, DiaTodo, Celula, IrParaDia };
    Tipo tipo = Tipo::Coluna;
    Node* no = nullptr;
    int evento = -1; // índice em m_visiveis
    Dia dia{};
  };
  struct Arrasto {
    enum class Tipo { Criar, Mover, Esticar };
    Tipo tipo = Tipo::Criar;
    Alvo alvo;
    float x0 = 0.0F, y0 = 0.0F;
    bool andou = false;
    int minutoApertado = 0;
    Dia diaAtual{};
    norvald::agenda::Trecho trecho;
  };
  // uma coluna da grade, para o arrasto saber em que dia está
  struct Coluna {
    Dia dia{};
    float x = 0.0F, largura = 0.0F;
  };
  struct Ancora {
    float x = 0.0F, y = 0.0F, largura = 0.0F;
  };
  struct Formulario {
    std::string titulo, local, descricao, dataInicio, horaInicio, dataFim, horaFim, agendaId, origem;
    bool diaInteiro = false;
    std::string erro;
  };

  // vida da janela (agenda_janela.cpp)
  void prepareFrame(bool needsUpdate, bool needsLayout);
  void montar(float largura, float altura);
  void destruir();
  [[nodiscard]] float escala() const;
  [[nodiscard]] Dia hoje() const;
  [[nodiscard]] int minutoAgora() const;
  void sujar(bool barra, bool lateral, bool vista, bool sobre);
  void depois(std::function<void()> fn); // fora do clique que destrói o próprio botão
  [[nodiscard]] const Alvo* alvoEm(float x, float y) const;
  void trocarVista(Vista v);
  void irParaDia(Dia d, bool emVistaDia);
  void andar(int passos);
  void focarProximoEvento(int passo);
  [[nodiscard]] Dia primeiroDiaVisivel() const;
  [[nodiscard]] Dia ultimoDiaVisivel() const;

  // barra e lateral (agenda_janela_barra.cpp)
  void refazerBarra();
  void refazerLateral();
  void refazerAviso();
  [[nodiscard]] std::string tituloDoPeriodo() const;

  // vistas (agenda_janela_grade.cpp e agenda_janela_mes.cpp)
  void refazerVista(Renderer& renderer, float largura, float altura);
  void montarGrade(Node* pai, float largura, float altura, int dias);
  void montarMes(Node* pai, float largura, float altura);
  void montarProgramacao(Node* pai, float largura, float altura);

  // balão, criação e perguntas (agenda_janela_balao.cpp)
  void abrirBalao(const Evento& ev, Ancora a);
  void abrirCriar(Dia dia, std::optional<norvald::agenda::Trecho> trecho, Ancora a);
  void fecharSobre();
  void perguntar(const std::string& titulo, const Evento& antes, const std::optional<Rascunho>& depois);
  void refazerSobre(Renderer& renderer, float largura, float altura);
  std::unique_ptr<Flex> montarBalao(float s);
  std::unique_ptr<Flex> montarCriar(float s);
  std::unique_ptr<Flex> montarPergunta(float s);
  std::unique_ptr<Flex> escolhaDeAgenda(float s, float largura);
  [[nodiscard]] Rascunho rascunhoDaCriacao() const;
  void salvarCriacao();
  void apagar(const Evento& ev);
  void aplicar(const Evento& antes, const Rascunho& depois);
  void refazerDesfazer(Renderer& renderer, float largura, float altura);

  // painel de edição (agenda_janela_edicao.cpp)
  void abrirEditor(const std::optional<Evento>& original, const Rascunho& r);
  std::unique_ptr<Flex> montarEditor(float s, float altura);
  [[nodiscard]] std::optional<Rascunho> lerFormulario(std::string& erro) const;
  void salvarEditor();

  // arrasto (agenda_janela_arrasto.cpp)
  bool apertar(float x, float y);
  void arrastar(float x, float y);
  void soltar(float x, float y);
  void desenharFantasma();
  [[nodiscard]] Ancora ancoraDe(const Node* no) const;

  WaylandConnection* m_wayland = nullptr;
  RenderContext* m_render = nullptr;
  ConfigService* m_config = nullptr;

  std::unique_ptr<norvald::agenda::Servico> m_servico;
  bool m_demo = false;

  std::unique_ptr<ToplevelSurface> m_surface;
  norvald::BordasDaJanela m_bordas;
  std::unique_ptr<Node> m_cena;
  InputDispatcher m_entrada;
  bool m_ponteiroDentro = false;
  std::function<void()> m_aoMudar;
  std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  Timer m_relogio; // a linha da hora anda

  Vista m_vista = Vista::Semana;
  Dia m_ref{};
  Dia m_mini{}; // mês do mini calendário
  std::string m_busca;
  std::vector<Evento> m_visiveis; // o que a vista mostra agora
  std::vector<Alvo> m_alvos;
  std::vector<Coluna> m_colunas;
  std::optional<Arrasto> m_arrasto;
  int m_foco = -1; // Tab entre eventos

  Sobre m_sobre = Sobre::Nada;
  Evento m_evento; // o do balão, da pergunta ou o original do editor
  bool m_temOriginal = false;
  Ancora m_ancora;
  Dia m_criarDia{};
  std::optional<norvald::agenda::Trecho> m_criarTrecho;
  std::string m_frase;
  Formulario m_form;
  std::optional<Rascunho> m_perguntaDepois; // sem valor = apagar
  std::string m_perguntaTitulo;
  Input* m_focar = nullptr;
  Label* m_resumo = nullptr; // o que a frase da criação rápida vai virar

  // cena
  bool m_sujoBarra = true, m_sujoLateral = true, m_sujoVista = true, m_sujoSobre = true;
  Flex* m_raiz = nullptr;
  Node* m_ladoNo = nullptr;  // a lateral inteira e o fio dela: somem na janela estreita
  Node* m_ladoFio = nullptr;
  Flex* m_lateral = nullptr;
  Flex* m_principal = nullptr;
  Flex* m_barra = nullptr;
  Flex* m_ferramentas = nullptr;
  Flex* m_modos = nullptr;
  Flex* m_aviso = nullptr;
  Label* m_titulo = nullptr;
  Input* m_campoBusca = nullptr;
  Node* m_area = nullptr; // onde a vista é desenhada
  Node* m_vistaNo = nullptr;
  ScrollView* m_rolagem = nullptr;
  Node* m_conteudoGrade = nullptr; // o que rola: horas e colunas
  Node* m_sobreNo = nullptr;
  Node* m_cartaoSobre = nullptr;
  Node* m_desfazerNo = nullptr;
  Node* m_fantasma = nullptr;
  ScrollViewState m_rolagemGrade;
  ScrollViewState m_rolagemLista;
  bool m_rolarParaCedo = true;
};
