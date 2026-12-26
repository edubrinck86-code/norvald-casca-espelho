#pragma once

// Norvald OS (14/12/2026): o Arquivos do protótipo (#j-arquivos), janela nossa dentro da casca, no lugar do
// Nautilus. Mesmo molde da janela de Configurações do Noctalia: um xdg-toplevel com a barra desenhada por nós
// (o labwc não põe a dele: regra serverDecoration="no" para norvald.arquivos no rc.xml).
// Lateral com os trabalhos do motor e as pastas da pessoa; no meio a grade ou a lista; à direita a prévia
// com Abrir, Prateleira e Copiar. A pasta é lida direto do disco; o motor só dá os trabalhos da lateral.

#include "core/timer_manager.h"
#include "render/scene/input_dispatcher.h"
#include "shell/norvald/arquivos_desfazer.h"
#include "shell/norvald/arquivos_escolha.h"
#include "shell/norvald/arquivos_favoritos.h"
#include "shell/norvald/arquivos_lixeira.h"
#include "shell/norvald/arquivos_pista.h"
#include "shell/norvald/arquivos_selecao.h"
#include "shell/norvald/janela_mae.h"
#include "render/scene/node.h"
#include "ui/controls/scroll_view.h"
#include "wayland/toplevel_surface.h"
#include "shell/norvald/janela_bordas.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

class ClipboardService;
class ContextMenuPopup;
struct ContextMenuControlEntry;
class ConfigService;
class Button;
class Flex;
class HttpClient;
class Input;
class Label;
class RenderContext;
class WaylandConnection;
struct KeyboardEvent;
struct PointerEvent;
struct wl_surface;

class NorvaldArquivosJanela {
public:
  NorvaldArquivosJanela() = default;
  ~NorvaldArquivosJanela();
  NorvaldArquivosJanela(const NorvaldArquivosJanela&) = delete;
  NorvaldArquivosJanela& operator=(const NorvaldArquivosJanela&) = delete;

  void initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config, HttpClient* http,
                  ClipboardService* clipboard);

  // caminho vazio abre na pasta pessoal (ou onde estava, se a janela já existe)
  void abrir(const std::string& caminho = "");
  // 22/12: a mesma janela como seletor do sistema (abrir, salvar, escolher pasta). Responde uma vez só.
  void escolher(norvald::PedidoEscolha pedido, std::function<void(const norvald::RespostaEscolha&)> pronto);
  void fechar();
  [[nodiscard]] bool aberta() const noexcept { return m_surface != nullptr && m_surface->isRunning(); }
  [[nodiscard]] bool ownsKeyboardSurface(wl_surface* surface) const noexcept;

  bool onPointerEvent(const PointerEvent& event);
  void onKeyboardEvent(const KeyboardEvent& event);

private:
  struct Item {
    std::filesystem::path caminho;
    std::string nome;
    bool pasta = false;
    std::uintmax_t tamanho = 0;
    std::filesystem::file_time_type alterado{};
    std::string lixeira;       // só na lixeira: nome dentro de files/
    std::filesystem::path origem; // só na lixeira: de onde veio
  };
  // 20/12 (F9): o que a barra de baixo do centro está pedindo (renomear ou confirmar algo permanente)
  enum class Modo { Nenhum, Renomear, EsvaziarLixeira, ApagarDeVez, Substituir };
  struct Trabalho {
    std::string nome;
    std::string raiz;
  };

  void prepareFrame(bool needsUpdate, bool needsLayout);
  void montar(float largura, float altura);
  void destruir();
  [[nodiscard]] float escala() const;

  void irPara(const std::filesystem::path& pasta, bool registrar = true);
  void abrirDrive(); // 20/12 (G5): pasta do rclone/gvfs, ou aviso
  void voltar();
  void avancar();
  void subir();
  void listar();
  void filtrar();
  void lerTrabalhos();
  void selecionar(int indice);
  void ativar(int indice); // pasta entra, arquivo abre
  void guardarNaPrateleira();
  [[nodiscard]] std::vector<Item> selecionados() const;
  void clicar(int indice); // com Cmd soma ou tira, com Shift vai até aqui
  void copiarSelecao();
  void recortarSelecao();
  void colarRecortados();
  void colarEm(const std::filesystem::path& destino); // move os recortados e registra para o desfazer
  void desfazer();
  void mudarTamanho(int passo); // miniaturas da grade; 0 volta ao normal
  void listarLixeira();
  void iniciarRenomear();
  void aplicarRenomear(const std::string& texto);
  void moverParaLixeira();
  void restaurarSelecao();
  void pedirEsvaziar();
  void pedirApagarDeVez();
  void confirmarModo(); // só por clique no botão: nenhuma tecla confirma o que é permanente
  void cancelarModo();
  void alternarOcultos();
  void selecionarCaminho(const std::filesystem::path& caminho);
  void barraDoModo(float s);
  // laço: arrastar no vazio seleciona o que o retângulo toca
  void moverLaco(float x, float y);
  void soltarLaco();
  // seletor: a barra de baixo e a resposta
  void montarEscolha(Flex& raiz, float s);
  void refazerEscolha();
  void concluirEscolha(bool substituir = false);
  void responderEscolha(norvald::RespostaEscolha resposta);
  void abrirFiltros();
  void sujar(bool trilha, bool lateral, bool centro, bool previa);

  // 21/12 (pedido dele): árvore na lateral, Favoritos da pessoa, clique direito e arrastar
  void abrirArvoreAte(const std::filesystem::path& pasta);
  void alternarRamo(const std::filesystem::path& pasta);
  void fixarNaLateral(const std::filesystem::path& pasta);
  void criarPasta(const std::filesystem::path& onde);
  // clique direito: num item do centro (indice >= 0), numa pasta da lateral (caminho) ou no vazio do centro
  void abrirMenu(float x, float y, std::uint32_t serial, int indice, const std::filesystem::path& pasta,
                 int favorito);
  void mostrarMenu(std::vector<ContextMenuControlEntry> entradas, float x, float y, std::uint32_t serial);
  void executarMenu(const ContextMenuControlEntry& entrada);
  // arrastar dentro da janela: item → pasta move; favorito → outro favorito reordena; pasta → Favoritos fixa
  struct Alvo {
    Node* no = nullptr;
    std::filesystem::path caminho;
    int favorito = -1;  // posição nos Favoritos, se é um deles
    int item = -1;      // índice em m_itens, se é um item do centro
    bool pasta = true;
    bool tituloFavoritos = false; // o título "Favoritos": soltar aqui fixa no fim
    bool lateral = false;         // da lateral (refeito com ela) ou do centro
  };
  [[nodiscard]] const Alvo* alvoEm(float x, float y) const;
  void soltarArrasto(float x, float y);
  void moverFantasma(float x, float y);

  [[nodiscard]] const Trabalho* trabalhoDe(const std::filesystem::path& p) const;
  void listarRecentes();
  void refazerTrilha();
  void refazerLateral();
  void refazerCentro();
  [[nodiscard]] norvald::ArquivosPista::Receita receitaDaPista(float s);
  [[nodiscard]] std::unique_ptr<Node> criarLinha(int idx);
  [[nodiscard]] std::unique_ptr<Node> criarFicha(int idx);
  void chegouMiniatura(int idx, const std::filesystem::path& caminho);
  [[nodiscard]] std::pair<float, float> vistaNaPista() const; // topo e base da vista, medidos na pista
  void organizarPista(Renderer& renderer);
  void refazerPrevia();
  // 22/12: Quick Look (espaço), como no Finder: prévia grande por cima da janela; setas trocam, Esc/espaço fecha
  void alternarOlhada();
  void refazerOlhada(Renderer& renderer, float largura, float altura);

  WaylandConnection* m_wayland = nullptr;
  RenderContext* m_render = nullptr;
  ConfigService* m_config = nullptr;
  HttpClient* m_http = nullptr;
  ClipboardService* m_clipboard = nullptr;

  std::unique_ptr<ToplevelSurface> m_surface;
  norvald::BordasDaJanela m_bordas;
  std::unique_ptr<Node> m_cena;
  InputDispatcher m_entrada;
  bool m_ponteiroDentro = false;

  // estado
  std::filesystem::path m_pasta;
  std::vector<std::filesystem::path> m_atras;
  std::vector<std::filesystem::path> m_frente;
  std::vector<Item> m_todos;  // a pasta inteira
  std::vector<Item> m_itens;  // depois do filtro da busca
  std::size_t m_total = 0;    // entradas da pasta (antes do teto)
  std::string m_busca;
  std::string m_erro;         // "sem permissão" etc.
  std::string m_aviso;        // "Guardado na prateleira" etc.
  norvald::ArquivosSelecao m_sel;
  norvald::ArquivosDesfazer m_desfazer;
  std::size_t m_tamanho = 1; // posição em kTamanhos
  float m_rodaTamanho = 0.0F;
  std::size_t m_achados = 0; // o que a busca e o filtro deixaram, antes do teto
  bool m_lista = false;       // grade (false) ou lista
  bool m_comPrevia = true;
  bool m_ocultos = false;
  norvald::ArquivosLixeira m_lixeira{norvald::ArquivosLixeira::padrao()};
  Modo m_modo = Modo::Nenhum;
  std::string m_textoModo;  // nome digitado
  std::string m_erroModo;   // "Já existe um item com esse nome."
  std::vector<std::string> m_alvosModo; // ApagarDeVez: nomes dentro de files/ (a seleção pode mudar com a barra aberta)
  std::string m_rotuloModo; // nome para mostrar na pergunta
  bool m_focarNome = false;
  Input* m_campoNome = nullptr;
  Button* m_botaoOcultos = nullptr;
  std::vector<Trabalho> m_trabalhos;
  std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  int m_ultimoClique = -1;
  std::chrono::steady_clock::time_point m_horaClique{};
  ScrollViewState m_rolagem;
  bool m_previaCabe = true;
  int m_colunas = 1;


  // lateral, menu e arrasto (21/12)
  norvald::ArquivosFavoritos m_favoritos{norvald::ArquivosFavoritos::arquivoPadrao()};
  bool m_favoritosLidos = false;
  std::set<std::filesystem::path> m_abertas; // ramos abertos da árvore
  std::unique_ptr<ContextMenuPopup> m_menu;
  int m_menuItem = -1;
  int m_menuFavorito = -1;
  std::filesystem::path m_menuPasta;
  std::vector<Alvo> m_alvos;
  struct Arrasto {
    bool pressionado = false;
    bool ativo = false;
    float x0 = 0.0F, y0 = 0.0F;
    Alvo origem;
  } m_arrasto;
  struct Laco {
    bool pressionado = false;
    bool ativo = false;
    bool somar = false;     // Cmd ou Shift: em cima do que já estava marcado
    bool noVazio = false;   // apertou fora de qualquer item: soltar sem arrastar limpa a seleção
    float x0 = 0.0F, y0 = 0.0F; // y0 já com a rolagem: o canto fica preso ao conteúdo
    float x = 0.0F, y = 0.0F;
    std::set<int> base;
  } m_laco;
  Node* m_lacoCaixa = nullptr;
  Timer m_lacoRola; // ponteiro parado além da borda continua rolando
  ScrollView* m_rolagemCentro = nullptr;
  norvald::ArquivosPista* m_pista = nullptr; // as fichas do centro; sobrevive ao refazer do que está em volta
  bool m_mostrarFoco = false;                // seta do teclado: a vista vai atrás do item
  Node* m_fantasma = nullptr;
  Node* m_marcaSoltar = nullptr;
  Node* m_olhada = nullptr;
  bool m_olhadaAberta = false;
  bool m_sujoOlhada = false;
  std::filesystem::path m_olhadaDe; // item mostrado: trocar de item volta a rolagem ao topo
  ScrollViewState m_rolagemOlhada;
  ScrollView* m_leitura = nullptr; // o markdown da olhada: refaz o layout quando uma imagem chega

  // partes da cena
  bool m_sujoTrilha = true, m_sujoLateral = true, m_sujoCentro = true, m_sujoPrevia = true;
  Flex* m_raiz = nullptr;
  Flex* m_trilha = nullptr;
  Flex* m_lateral = nullptr;
  Flex* m_centro = nullptr;
  Flex* m_previa = nullptr;
  Label* m_rodape = nullptr;
  // seletor
  std::optional<norvald::PedidoEscolha> m_escolha;
  std::function<void(const norvald::RespostaEscolha&)> m_escolhaPronta;
  norvald::JanelaMae m_mae;
  Input* m_campoSalvar = nullptr;
  Label* m_avisoEscolha = nullptr;
  Button* m_botaoEscolher = nullptr;
  Button* m_botaoFiltro = nullptr;
  Input* m_campoBusca = nullptr;
  float m_alturaBarra = 48.0F;
};
