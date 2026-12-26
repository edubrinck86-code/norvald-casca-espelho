#include "shell/norvald/arquivos_janela.h"

#include "shell/norvald/janela_padrao.h"

#include "config/config_service.h"
#include "core/deferred_call.h"
#include "core/input/key_modifiers.h"
#include "core/input/key_symbols.h"
#include "core/log.h"
#include "net/http_client.h"
#include "net/uri.h"
#include "net/url_open.h"
#include "render/render_context.h"
#include "render/core/render_styles.h"
#include "shell/norvald/arquivos_arvore.h"
#include "shell/norvald/arquivos_drive.h"
#include "shell/norvald/arquivos_recortar.h"
#include "shell/norvald/arquivos_renomear.h"
#include "shell/norvald/ficha_documento.h"
#include "shell/norvald/markdown_desenho.h"
#include "shell/norvald/markdown_leitura.h"
#include "shell/norvald/miniaturas.h"
#include "ui/controls/image.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/prateleira_transito.h"
#include "shell/panel/panel_manager.h"
#include "shell/tooltip/tooltip_manager.h"
#include "shell/wayland/clipboard_service.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/button.h"
#include "ui/controls/context_menu.h"
#include "ui/controls/context_menu_popup.h"
#include "ui/controls/flex.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"
#include "wayland/wayland_connection.h"
#include "wayland/wayland_seat.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <linux/input-event-codes.h>
#include <unistd.h>
#include <utility>
#include <wayland-client-protocol.h>

namespace e = norvald::estilo;
namespace fs = std::filesystem;

namespace {

  constexpr Logger kLog("arquivos");

  // 21/12: comandos do clique direito
  enum Comando : std::int32_t {
    kAbrir = 1, kNovaPasta, kCopiar, kRecortar, kColar, kRenomear, kPrateleira, kFixar, kDesafixar, kSubir,
    kDescer, kParaLixeira, kRestaurar, kApagarDeVez, kOcultos, kDesfazer,
    kFiltro = 100 // e daqui para cima, um por filtro do seletor
  };

  // v4 (21/12): seleção em cobre (#c8834f), nunca no verde do papel de parede
  ColorSpec cobreA(float alfa) { return norvald::estilo::cobre(alfa); }

  // a prateleira (U7) e o disco ligados ao fluxo testável de arquivos_recortar.*
  norvald::ArquivosRecortar::Dependencias depRecortar() {
    norvald::ArquivosRecortar::Dependencias d;
    d.guardar = [](const std::string& c, bool r) { norvald::prateleira::guardar(c, r); };
    d.recortados = [] { return norvald::prateleira::recortados(); };
    d.soltar = [] { norvald::prateleira::soltarRecortados(); };
    d.existe = [](const fs::path& p) {
      std::error_code ec;
      return fs::exists(fs::symlink_status(p, ec));
    };
    d.mover = [](const fs::path& o, const fs::path& dst) { return norvald::ArquivosRecortar::moverParaPasta(o, dst); };
    return d;
  }

  // #j-arquivos: 1060×600 no protótipo; um pouco mais alto porque a tela de verdade tem barra e dock
  constexpr float kLargura = 1060.0F;
  constexpr float kAltura = 640.0F;
  constexpr float kLarguraLateral = 200.0F;
  constexpr float kLarguraPrevia = 260.0F;
  constexpr float kLarguraComPrevia = 760.0F; // abaixo disto sobravam menos de duas pastas por fila
  // Ctrl+roda na grade: a ficha cresce, o nome não
  constexpr std::array<float, 5> kTamanhos{0.75F, 1.0F, 1.4F, 1.9F, 2.6F};
  constexpr float ladoDaFicha(float t) { return 54.0F * t + 58.0F; }
  constexpr float alturaDaFicha(float t) { return 66.0F * t + 58.0F; }
  // pasta enorme (node_modules, fotos): mostra as primeiras e diz quantas são
  constexpr std::size_t kTeto = 10000; // 24/12: eram 800; agora só se monta o que está à vista
  // 22/12: a lista inteira é lida até aqui e o teto acima só vale para desenhar. Antes a busca não achava o que
  // ficasse fora dos 800 primeiros do disco.
  constexpr std::size_t kTetoLeitura = 50000;
  // "pasta" de Favoritos › Recentes: a lista do sistema (~/.local/share/recently-used.xbel), não um diretório
  const fs::path kRecentes{"recentes:"};
  // idem para a lixeira freedesktop (~/.local/share/Trash/files)
  const fs::path kLixeira{"lixeira:"};

  fs::path casa() {
    const char* h = std::getenv("HOME");
    return h != nullptr ? fs::path(h) : fs::path("/");
  }

  // pasta do usuário pelo user-dirs.dirs (Documentos, Imagens…), com o nome em inglês de reserva
  fs::path pastaDoUsuario(std::string_view chave, std::string_view reserva) {
    std::ifstream in(casa() / ".config/user-dirs.dirs");
    std::string ln;
    const std::string alvo = std::format("XDG_{}_DIR=", chave);
    while (std::getline(in, ln)) {
      if (!ln.starts_with(alvo)) {
        continue;
      }
      std::string v = ln.substr(alvo.size());
      std::erase(v, '"');
      if (v.starts_with("$HOME")) {
        v = (casa() / v.substr(std::min<std::size_t>(v.size(), 6))).string();
      }
      if (!v.empty()) {
        return v;
      }
    }
    return casa() / reserva;
  }

  std::string minusculo(std::string s) {
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
  }

  std::string tamanhoLegivel(std::uintmax_t b) {
    if (b < 1024) return std::format("{} B", b);
    const double kb = static_cast<double>(b) / 1024.0;
    if (kb < 1024.0) return std::format("{:.0f} KB", kb);
    const double mb = kb / 1024.0;
    if (mb < 1024.0) return std::format("{:.1f} MB", mb);
    return std::format("{:.1f} GB", mb / 1024.0);
  }

  // onde o último seletor terminou, para o próximo começar lá (vale para a sessão)
  fs::path& ultimaEscolha() {
    static fs::path p;
    return p;
  }

  std::string itens(std::size_t n) { return std::format("{} {}", n, n == 1 ? "item" : "itens"); }

  std::string dataLegivel(fs::file_time_type t) {
    const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(t);
    const std::time_t tt = std::chrono::system_clock::to_time_t(sys);
    std::tm tm{};
    localtime_r(&tt, &tm);
    const std::time_t agora = std::time(nullptr);
    std::tm hoje{};
    localtime_r(&agora, &hoje);
    if (tm.tm_year == hoje.tm_year && tm.tm_yday == hoje.tm_yday) {
      return std::format("hoje {:02}:{:02}", tm.tm_hour, tm.tm_min);
    }
    return std::format("{:02}/{:02}/{}", tm.tm_mday, tm.tm_mon + 1, tm.tm_year + 1900);
  }

  bool ehTexto(const fs::path& p) {
    static const std::vector<std::string> exts{".txt", ".md", ".csv", ".json", ".toml", ".xml", ".yml", ".yaml",
                                               ".log", ".ini", ".conf", ".sh", ".py", ".rs", ".cpp", ".h", ".html",
                                               ".css", ".js", ".ts"};
    return std::ranges::find(exts, minusculo(p.extension().string())) != exts.end();
  }

  // começo do arquivo de texto para a prévia: corta num caractere inteiro e troca controle por espaço
  std::string trecho(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::string s(900, '\0');
    in.read(s.data(), static_cast<std::streamsize>(s.size()));
    s.resize(static_cast<std::size_t>(in.gcount()));
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) {
      s.pop_back();
    }
    if (!s.empty() && (static_cast<unsigned char>(s.back()) & 0x80) != 0) {
      s.pop_back();
    }
    for (char& c : s) {
      if (static_cast<unsigned char>(c) < 0x20 && c != '\n') {
        c = ' ';
      }
    }
    return s;
  }

  std::string tipoDe(const fs::path& p, bool pasta) {
    if (pasta) return "Pasta";
    const auto ext = minusculo(p.extension().string());
    if (ext == ".pdf") return "Documento PDF";
    if (ext == ".docx" || ext == ".doc" || ext == ".odt") return "Documento de texto";
    if (ext == ".xlsx" || ext == ".xls" || ext == ".ods" || ext == ".csv") return "Planilha";
    if (ext == ".md") return "Markdown";
    if (ext == ".txt") return "Texto";
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".webp" || ext == ".gif") return "Imagem";
    if (ext.empty()) return "Arquivo";
    return "Arquivo " + ext.substr(1);
  }

  std::unique_ptr<Button> botaoIcone(std::string_view glifo, float s, std::function<void()> acao,
                                     bool ativo = true) {
    return ui::button({.glyph = std::string(glifo), .glyphSize = e::iBotao * s, .enabled = ativo,
                       .customPalette = norvald::paletas::icone(), .radius = 8 * s, .width = 28 * s,
                       .height = 28 * s, .onClick = std::move(acao)});
  }

} // namespace

NorvaldArquivosJanela::~NorvaldArquivosJanela() {
  *m_vivo = false;
  destruir();
  m_surface.reset();
}

void NorvaldArquivosJanela::initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config,
                                       HttpClient* http, ClipboardService* clipboard) {
  m_wayland = &wayland;
  m_render = render;
  m_config = config;
  m_http = http;
  m_clipboard = clipboard;
}

float NorvaldArquivosJanela::escala() const {
  return m_config != nullptr ? std::max(0.1F, m_config->config().accessibility.uiScale) : 1.0F;
}

bool NorvaldArquivosJanela::ownsKeyboardSurface(wl_surface* surface) const noexcept {
  return aberta() && surface != nullptr && surface == m_surface->wlSurface();
}

void NorvaldArquivosJanela::abrir(const std::string& caminho) {
  std::error_code erro;
  if (caminho == kLixeira) { // o ícone da lixeira no dock
    irPara(kLixeira);
  } else if (!caminho.empty() && fs::is_directory(caminho, erro)) {
    irPara(caminho);
  } else if (m_pasta.empty()) {
    irPara(casa(), false);
  }
  lerTrabalhos();

  if (aberta() || m_wayland == nullptr || m_render == nullptr || !m_wayland->hasXdgShell()) {
    return;
  }

  wl_output* saida = m_wayland->lastPointerOutput();
  m_surface = std::make_unique<ToplevelSurface>(*m_wayland);
  m_surface->setRenderContext(m_render);
  m_surface->setClosedCallback([this] {
    destruir();
    m_surface.reset();
    responderEscolha({}); // fechar a janela é cancelar
  });
  m_surface->setConfigureCallback([this](std::uint32_t, std::uint32_t) {
    if (m_surface != nullptr) {
      m_surface->requestLayout();
    }
  });
  m_surface->setPrepareFrameCallback([this](bool atualizar, bool layout) { prepareFrame(atualizar, layout); });
  m_surface->setUpdateCallback([] {});

  const float s = escala();
  ToplevelSurfaceConfig cfg{
      .width = static_cast<std::uint32_t>(std::round(kLargura * s)),
      .height = static_cast<std::uint32_t>(std::round(kAltura * s)),
      .minWidth = static_cast<std::uint32_t>(std::round(norvald::janela::kLarguraMinima * s)),
      .minHeight = static_cast<std::uint32_t>(std::round(420 * s)),
      .title = m_escolha && !m_escolha->titulo.empty() ? m_escolha->titulo : std::string("Arquivos"),
      .appId = "norvald.arquivos",
  };
  if (!m_surface->initialize(saida, cfg)) {
    kLog.warn("arquivos: não deu para criar a janela");
    m_surface.reset();
    responderEscolha({});
    return;
  }
  if (m_escolha) m_mae.prender(m_wayland->display(), m_surface->wlSurface(), m_escolha->janelaMae);
  m_ponteiroDentro = false;
}

void NorvaldArquivosJanela::escolher(
    norvald::PedidoEscolha pedido, std::function<void(const norvald::RespostaEscolha&)> pronto
) {
  // um pedido novo encerra o anterior: quem esperava recebe "desistiu", não silêncio
  if (auto antes = std::exchange(m_escolhaPronta, nullptr); antes) antes({});
  m_escolha = std::move(pedido);
  m_escolhaPronta = std::move(pronto);
  m_lista = m_escolha->tipo == norvald::PedidoEscolha::Tipo::Abrir ? m_lista : true;
  if (m_escolha->tipo == norvald::PedidoEscolha::Tipo::Salvar) m_focarNome = true;
  std::error_code erro;
  fs::path onde = m_escolha->pasta;
  if (onde.empty() || !fs::is_directory(onde, erro)) onde = ultimaEscolha();
  if (onde.empty() || !fs::is_directory(onde, erro)) onde = pastaDoUsuario("DOWNLOAD", "Downloads");
  if (!fs::is_directory(onde, erro)) onde = casa();
  abrir(onde.string());
}

void NorvaldArquivosJanela::fechar() {
  if (m_surface != nullptr) {
    m_surface->close();
  }
}

void NorvaldArquivosJanela::destruir() {
  if (m_menu != nullptr) m_menu->close();
  m_menu.reset();
  m_alvos.clear();
  m_arrasto = Arrasto{};
  m_laco = Laco{};
  m_lacoRola.stop();
  m_lacoCaixa = nullptr;
  m_rolagemCentro = nullptr;
  m_pista = nullptr;
  m_campoSalvar = nullptr;
  m_avisoEscolha = nullptr;
  m_botaoEscolher = m_botaoFiltro = nullptr;
  m_fantasma = nullptr;
  m_marcaSoltar = nullptr;
  m_olhada = nullptr;
  m_olhadaAberta = false;
  m_olhadaDe.clear();
  m_leitura = nullptr;
  m_entrada.pointerLeave();
  m_entrada.setSceneRoot(nullptr);
  if (m_surface != nullptr) {
    m_surface->setSceneRoot(nullptr);
  }
  m_raiz = m_trilha = m_lateral = m_centro = m_previa = nullptr;
  m_rodape = nullptr;
  m_campoBusca = nullptr;
  m_campoNome = nullptr;
  m_botaoOcultos = nullptr;
  m_cena.reset();
  m_sujoTrilha = m_sujoLateral = m_sujoCentro = m_sujoPrevia = true;
}

// ---------------------------------------------------------------- estado

void NorvaldArquivosJanela::irPara(const fs::path& pasta, bool registrar) {
  m_modo = Modo::Nenhum;
  m_erroModo.clear();
  if (registrar && !m_pasta.empty() && pasta != m_pasta) {
    m_atras.push_back(m_pasta);
    m_frente.clear();
  }
  m_pasta = pasta;
  abrirArvoreAte(pasta);
  m_busca.clear();
  if (m_campoBusca != nullptr) {
    m_campoBusca->setValue("");
  }
  m_rolagem.offset = 0.0F;
  m_sel = -1;
  m_aviso.clear();
  listar();
  sujar(true, true, true, true);
}

void NorvaldArquivosJanela::abrirDrive() {
  const auto r = norvald::ArquivosDrive::resolverDoSistema();
  if (!r.pasta.empty()) {
    irPara(r.pasta);
    return;
  }
  m_aviso = r.aviso;
  sujar(false, false, false, true);
}

void NorvaldArquivosJanela::voltar() {
  if (m_atras.empty()) return;
  m_frente.push_back(m_pasta);
  const fs::path p = m_atras.back();
  m_atras.pop_back();
  irPara(p, false);
}

void NorvaldArquivosJanela::avancar() {
  if (m_frente.empty()) return;
  m_atras.push_back(m_pasta);
  const fs::path p = m_frente.back();
  m_frente.pop_back();
  irPara(p, false);
}

void NorvaldArquivosJanela::subir() {
  if (m_pasta == kRecentes || m_pasta == kLixeira) return;
  if (m_pasta.has_parent_path() && m_pasta.parent_path() != m_pasta) {
    const fs::path de = m_pasta;
    irPara(m_pasta.parent_path());
    // volta com a pasta de onde veio selecionada, como no Finder
    for (std::size_t i = 0; i < m_itens.size(); ++i) {
      if (m_itens[i].caminho == de) {
        m_sel = static_cast<int>(i);
      }
    }
  }
}

void NorvaldArquivosJanela::listarRecentes() {
  // o GTK e o Chrome registram aqui o que foi aberto: <bookmark href="file:///…" modified="…">
  std::ifstream in(casa() / ".local/share/recently-used.xbel");
  const std::string xml((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::vector<std::pair<std::string, fs::path>> achados; // (modified, caminho)
  std::size_t pos = 0;
  while ((pos = xml.find("<bookmark ", pos)) != std::string::npos) {
    const auto fim = xml.find('>', pos);
    const std::string tag = xml.substr(pos, fim - pos);
    pos = fim;
    const auto atributo = [&](std::string_view nome) {
      const auto i = tag.find(std::string(nome) + "=\"");
      if (i == std::string::npos) return std::string();
      const auto ini = i + nome.size() + 2;
      return tag.substr(ini, tag.find('"', ini) - ini);
    };
    const std::string href = atributo("href");
    if (!href.starts_with("file://")) continue;
    const fs::path p = uri::normalizeFileUrl(href);
    std::error_code erro;
    if (fs::is_regular_file(p, erro)) {
      achados.emplace_back(atributo("modified"), p);
    }
  }
  std::ranges::sort(achados, std::greater<>{});
  for (const auto& [quando, p] : achados) {
    if (m_todos.size() >= 60) break;
    Item item;
    item.caminho = p;
    item.nome = p.filename().string();
    std::error_code e2;
    item.tamanho = fs::file_size(p, e2);
    item.alterado = fs::last_write_time(p, e2);
    m_todos.push_back(std::move(item));
  }
  m_total = m_todos.size();
  filtrar();
}

void NorvaldArquivosJanela::listar() {
  m_todos.clear();
  m_erro.clear();
  m_total = 0;
  if (m_pasta == kRecentes) {
    listarRecentes();
    return;
  }
  if (m_pasta == kLixeira) {
    listarLixeira();
    return;
  }
  std::error_code erro;
  fs::directory_iterator it(m_pasta, fs::directory_options::skip_permission_denied, erro);
  if (erro) {
    m_erro = erro == std::errc::permission_denied ? "Sem permissão para abrir esta pasta."
                                                   : "Não deu para abrir esta pasta.";
    filtrar();
    return;
  }
  for (const auto& ent : it) {
    std::string nome = ent.path().filename().string();
    if (!m_ocultos && nome.starts_with('.')) {
      continue;
    }
    ++m_total;
    if (m_todos.size() >= kTetoLeitura) {
      continue;
    }
    Item item;
    item.caminho = ent.path();
    item.nome = std::move(nome);
    std::error_code e2;
    item.pasta = ent.is_directory(e2);
    m_todos.push_back(std::move(item));
  }
  // pastas primeiro, depois por nome sem diferenciar maiúscula
  std::ranges::sort(m_todos, [](const Item& a, const Item& b) {
    if (a.pasta != b.pasta) return a.pasta;
    return minusculo(a.nome) < minusculo(b.nome);
  });
  filtrar();
}

void NorvaldArquivosJanela::listarLixeira() {
  for (const auto& e : m_lixeira.listar()) {
    if (m_todos.size() >= kTeto) {
      ++m_total;
      continue;
    }
    Item item;
    item.caminho = e.noLixo;
    // o nome que a pessoa conhece, não o "x.txt.2" que evita colisão dentro de files/
    item.nome = e.origem.empty() ? e.nome : e.origem.filename().string();
    item.pasta = e.pasta;
    item.tamanho = e.tamanho;
    std::error_code e2;
    item.alterado = fs::last_write_time(e.noLixo, e2);
    item.lixeira = e.nome;
    item.origem = e.origem;
    m_todos.push_back(std::move(item));
    ++m_total;
  }
  filtrar();
}

void NorvaldArquivosJanela::filtrar() {
  m_itens.clear();
  m_achados = 0;
  const std::string alvo = minusculo(m_busca);
  for (const auto& it : m_todos) {
    if (!alvo.empty() && minusculo(it.nome).find(alvo) == std::string::npos) continue;
    // seletor: pasta sempre aparece (é o caminho); escolhendo pasta, arquivo só atrapalha
    if (m_escolha && !it.pasta &&
        (m_escolha->escolhePasta() ||
         (m_escolha->filtro >= 0 && !m_escolha->filtros[static_cast<std::size_t>(m_escolha->filtro)].aceita(it.caminho)))) {
      continue;
    }
    if (++m_achados > kTeto) continue;
    m_itens.push_back(it);
    // tamanho e data só do que vai aparecer: pasta de milhares não paga por todos
    if (Item& novo = m_itens.back(); novo.lixeira.empty() && m_pasta != kRecentes) {
      std::error_code erro;
      if (!novo.pasta) novo.tamanho = fs::file_size(novo.caminho, erro);
      novo.alterado = fs::last_write_time(novo.caminho, erro);
    }
  }
  m_sel.caber(static_cast<int>(m_itens.size()));
}

void NorvaldArquivosJanela::lerTrabalhos() {
  if (m_http == nullptr) return;
  HttpRequest req;
  req.url = "http://127.0.0.1:8794/trabalhos";
  m_http->request(std::move(req), [this, vivo = std::weak_ptr<bool>(m_vivo)](HttpResponse res) {
    auto v = vivo.lock();
    if (v == nullptr || !*v) return;
    m_trabalhos.clear();
    if (res.transportOk && res.status == 200) {
      const auto lista = nlohmann::json::parse(res.body, nullptr, false);
      if (lista.is_array()) {
        for (const auto& t : lista) {
          if (t.is_object() && t.contains("nome") && t.contains("raiz")) {
            m_trabalhos.push_back({t["nome"].get<std::string>(), t["raiz"].get<std::string>()});
          }
        }
      }
    }
    // a trilha ("Trabalhos › Exemplo") e a prévia dependem dos trabalhos: chegaram depois da primeira pintura
    sujar(true, true, false, true);
  });
}

void NorvaldArquivosJanela::selecionar(int indice) {
  if (m_itens.empty()) return;
  m_sel = std::clamp(indice, 0, static_cast<int>(m_itens.size()) - 1);
  // salvar: clicar num arquivo empresta o nome dele
  if (const Item& it = m_itens[static_cast<std::size_t>(m_sel)]; m_campoSalvar != nullptr && !it.pasta) {
    m_escolha->nome = it.nome;
    m_campoSalvar->setValue(it.nome);
  }
  m_aviso.clear();
  if (m_olhadaAberta) m_sujoOlhada = true;
  sujar(false, false, true, true);
}

std::vector<NorvaldArquivosJanela::Item> NorvaldArquivosJanela::selecionados() const {
  std::vector<Item> r;
  for (const int i : m_sel.marcados()) {
    if (i >= 0 && i < static_cast<int>(m_itens.size())) r.push_back(m_itens[static_cast<std::size_t>(i)]);
  }
  return r;
}

void NorvaldArquivosJanela::clicar(int indice) {
  const std::uint32_t mods = m_wayland->keyboardModifiers();
  const bool soma = (mods & (KeyMod::Ctrl | KeyMod::Super)) != 0; // o keyd entrega o Cmd como Ctrl
  const bool ate = (mods & KeyMod::Shift) != 0;
  const auto agora = std::chrono::steady_clock::now();
  const bool duplo = !soma && !ate && m_ultimoClique == indice && agora - m_horaClique < std::chrono::milliseconds(400);
  m_ultimoClique = indice;
  m_horaClique = agora;
  const bool umSo = m_escolha && !m_escolha->varios;
  if (duplo) {
    ativar(indice);
    return;
  }
  if ((!soma && !ate) || umSo) {
    selecionar(indice);
    return;
  }
  if (soma) {
    m_sel.alternar(indice);
  } else {
    m_sel.ate(indice);
  }
  m_aviso.clear();
  sujar(false, false, true, true);
}

void NorvaldArquivosJanela::ativar(int indice) {
  if (indice < 0 || indice >= static_cast<int>(m_itens.size())) return;
  const Item it = m_itens[static_cast<std::size_t>(indice)];
  if (m_pasta == kLixeira) {
    m_aviso = "Restaure o item para abrir.";
    sujar(false, false, false, true);
    return;
  }
  if (it.pasta) {
    irPara(it.caminho);
  } else if (m_escolha) {
    selecionar(indice);
    concluirEscolha();
  } else {
    (void)net::openFile(it.caminho);
  }
}

void NorvaldArquivosJanela::guardarNaPrateleira() {
  const auto marcados = selecionados();
  if (marcados.empty()) return;
  std::size_t novos = 0;
  for (const auto& it : marcados) novos += norvald::PrateleiraLista::guardar(it.caminho.string()) ? 1U : 0U;
  m_aviso = novos == 0            ? std::string("Já estava na prateleira.")
            : marcados.size() > 1 ? std::format("{} na prateleira.", itens(novos))
                                  : std::string("Guardado na prateleira.");
  sujar(false, false, false, true);
}

void NorvaldArquivosJanela::copiarSelecao() {
  const auto marcados = selecionados();
  if (marcados.empty()) return;
  std::string lista;
  for (const auto& it : marcados) {
    // v4: Cmd+C também põe o arquivo na prateleira (cópia, sem tracejado)
    if (m_pasta != kLixeira) norvald::ArquivosRecortar::guardar(it.caminho, false, depRecortar());
    lista += (lista.empty() ? "" : "\r\n") + norvald::uriDoArquivo(it.caminho);
  }
  // como uri-list: colar no e-mail, num chat ou na prateleira leva os próprios arquivos
  if (m_clipboard != nullptr) (void)m_clipboard->copyText(lista, "text/uri-list");
  m_aviso = marcados.size() > 1 ? std::format("{} copiados. Cole em qualquer app.", itens(marcados.size()))
                                : std::string("Copiado. Cole em qualquer app.");
  sujar(false, false, false, true);
}

// v4: Cmd+X guarda na prateleira como recortado (tracejado lá); nada sai do lugar até colar
void NorvaldArquivosJanela::recortarSelecao() {
  if (m_sel < 0) return;
  if (m_pasta == kLixeira) {
    m_aviso = "Restaure o item antes de recortar.";
  } else {
    const auto marcados = selecionados();
    for (const auto& it : marcados) norvald::ArquivosRecortar::guardar(it.caminho, true, depRecortar());
    m_aviso = marcados.size() > 1
                  ? std::format("{} recortados. Abra a pasta de destino e cole.", itens(marcados.size()))
                  : std::string("Recortado. Abra a pasta de destino e cole.");
  }
  sujar(false, false, false, true);
}

// v4: Cmd+V move os recortados para a pasta aberta e os tira da prateleira
void NorvaldArquivosJanela::colarRecortados() {
  const auto dep = depRecortar();
  if (!norvald::ArquivosRecortar::haRecortados(dep)) return; // sem recortados, o Cmd+V não tem o que fazer aqui
  if (m_pasta == kRecentes || m_pasta == kLixeira) {
    m_aviso = "Abra uma pasta de verdade para colar.";
    sujar(false, false, false, true);
    return;
  }
  colarEm(m_pasta);
}

void NorvaldArquivosJanela::colarEm(const fs::path& destino) {
  auto dep = depRecortar();
  std::vector<norvald::ArquivosDesfazer::Passo> passos;
  dep.mover = [&passos, mover = dep.mover](const fs::path& o, const fs::path& para) {
    auto r = mover(o, para);
    if (r.ok) passos.push_back({.antes = o, .agora = para / o.filename()});
    return r;
  };
  const auto r = norvald::ArquivosRecortar::colar(destino, dep);
  m_desfazer.registrar(std::move(passos));
  m_sel = -1;
  listar();
  m_aviso = r.aviso;
  sujar(false, true, true, true);
}

void NorvaldArquivosJanela::desfazer() {
  const auto r = m_desfazer.desfazer(m_lixeira);
  if (!r.havia) {
    m_aviso = "Nada para desfazer.";
  } else {
    m_sel = -1;
    listar();
    std::set<int> aqui;
    for (std::size_t i = 0; i < m_itens.size(); ++i) {
      if (std::ranges::find(r.voltaram, m_itens[i].caminho) != r.voltaram.end()) aqui.insert(static_cast<int>(i));
    }
    m_sel.marcar(std::move(aqui)); // o que voltou para esta pasta fica à vista
    m_aviso = !r.erro.empty()          ? r.erro
              : r.voltaram.size() == 1 ? "Desfeito: " + r.voltaram.front().filename().string() + " voltou."
                                       : std::format("Desfeito: {} voltaram.", itens(r.voltaram.size()));
  }
  sujar(false, true, true, true);
}

void NorvaldArquivosJanela::mudarTamanho(int passo) {
  const int novo = passo == 0 ? 1 : std::clamp(static_cast<int>(m_tamanho) + passo, 0, static_cast<int>(kTamanhos.size()) - 1);
  if (std::cmp_equal(novo, m_tamanho)) return;
  m_tamanho = static_cast<std::size_t>(novo);
  sujar(false, false, true, false);
}

void NorvaldArquivosJanela::selecionarCaminho(const fs::path& caminho) {
  m_sel = -1;
  for (std::size_t i = 0; i < m_itens.size(); ++i) {
    if (m_itens[i].caminho == caminho) {
      m_sel = static_cast<int>(i);
    }
  }
}

void NorvaldArquivosJanela::cancelarModo() {
  if (m_modo == Modo::Nenhum) return;
  m_modo = Modo::Nenhum;
  m_erroModo.clear();
  sujar(false, false, true, false);
}

void NorvaldArquivosJanela::iniciarRenomear() {
  if (m_sel < 0 || m_sel >= static_cast<int>(m_itens.size()) || m_pasta == kLixeira || m_escolha) return;
  m_sel = m_sel.foco(); // com vários marcados, renomeia o último tocado
  m_modo = Modo::Renomear;
  m_textoModo = m_itens[static_cast<std::size_t>(m_sel)].nome;
  m_erroModo.clear();
  m_focarNome = true;
  sujar(false, false, true, false);
}

void NorvaldArquivosJanela::aplicarRenomear(const std::string& texto) {
  if (m_modo != Modo::Renomear || m_sel < 0 || m_sel >= static_cast<int>(m_itens.size())) return;
  const fs::path atual = m_itens[static_cast<std::size_t>(m_sel)].caminho;
  const auto r = norvald::ArquivosRenomear::aplicar(atual, texto);
  if (!r.ok) {
    m_erroModo = r.erro;
    m_textoModo = texto;
    m_focarNome = true;
    sujar(false, false, true, false);
    return;
  }
  m_modo = Modo::Nenhum;
  m_erroModo.clear();
  m_desfazer.registrar({{.tipo = norvald::ArquivosDesfazer::Passo::Tipo::Renomear, .antes = atual, .agora = r.novo}});
  listar();
  selecionarCaminho(r.novo);
  m_aviso = "Renomeado.";
  sujar(false, false, true, true);
}

void NorvaldArquivosJanela::moverParaLixeira() {
  if (m_sel < 0 || m_sel >= static_cast<int>(m_itens.size())) return;
  if (m_pasta == kLixeira) {
    pedirApagarDeVez(); // Delete dentro da lixeira = apagar de vez, com confirmação
    return;
  }
  const auto marcados = selecionados();
  const int primeiro = *m_sel.marcados().begin();
  std::size_t foram = 0;
  std::string falha;
  std::vector<norvald::ArquivosDesfazer::Passo> passos;
  for (const auto& it : marcados) {
    const auto r = m_lixeira.enviar(it.caminho);
    if (r.ok) {
      ++foram;
      passos.push_back({.tipo = norvald::ArquivosDesfazer::Passo::Tipo::Lixeira, .antes = it.caminho, .noLixo = r.nome});
    } else {
      falha = it.nome + ": " + r.erro;
    }
  }
  m_desfazer.registrar(std::move(passos));
  m_modo = Modo::Nenhum;
  listar();
  m_sel = std::min(primeiro, static_cast<int>(m_itens.size()) - 1);
  m_aviso = !falha.empty()        ? falha
            : marcados.size() > 1 ? std::format("{} na lixeira. Cmd+Z desfaz.", itens(foram))
                                  : std::string("Movido para a lixeira. Cmd+Z desfaz.");
  sujar(false, false, true, true);
}

void NorvaldArquivosJanela::restaurarSelecao() {
  if (m_pasta != kLixeira || m_sel < 0 || m_sel >= static_cast<int>(m_itens.size())) return;
  const auto marcados = selecionados();
  const int primeiro = *m_sel.marcados().begin();
  std::size_t voltaram = 0;
  std::string onde;
  std::string falha;
  for (const auto& it : marcados) {
    const auto r = m_lixeira.restaurar(it.lixeira);
    if (r.ok) {
      ++voltaram;
      onde = fs::path(r.nome).parent_path().string();
    } else {
      falha = r.erro;
    }
  }
  listar();
  m_sel = std::min(primeiro, static_cast<int>(m_itens.size()) - 1);
  m_aviso = !falha.empty()        ? falha
            : marcados.size() > 1 ? std::format("{} de volta ao lugar.", itens(voltaram))
                                  : "Restaurado em " + onde;
  sujar(false, false, true, true);
}

void NorvaldArquivosJanela::pedirEsvaziar() {
  if (m_pasta != kLixeira || m_total == 0) return;
  m_modo = Modo::EsvaziarLixeira;
  sujar(false, false, true, false);
}

void NorvaldArquivosJanela::pedirApagarDeVez() {
  if (m_pasta != kLixeira || m_sel < 0 || m_sel >= static_cast<int>(m_itens.size())) return;
  const auto marcados = selecionados();
  m_modo = Modo::ApagarDeVez;
  m_alvosModo.clear();
  for (const auto& it : marcados) m_alvosModo.push_back(it.lixeira);
  m_rotuloModo = marcados.size() > 1 ? itens(marcados.size()) : "\"" + marcados.front().nome + "\"";
  sujar(false, false, true, false);
}

void NorvaldArquivosJanela::confirmarModo() {
  const Modo modo = m_modo;
  m_modo = Modo::Nenhum;
  if (modo == Modo::EsvaziarLixeira) {
    const auto n = m_lixeira.esvaziar();
    m_aviso = std::format("Lixeira esvaziada ({} {}).", n, n == 1 ? "item" : "itens");
  } else if (modo == Modo::ApagarDeVez) {
    m_aviso = "Apagado de vez.";
    for (const auto& alvo : m_alvosModo) {
      if (const auto r = m_lixeira.apagarDefinitivo(alvo); !r.ok) m_aviso = r.erro;
    }
  } else if (modo == Modo::Substituir) {
    concluirEscolha(true);
    return;
  } else {
    return;
  }
  listar();
  m_sel = std::min(m_sel.foco(), static_cast<int>(m_itens.size()) - 1);
  sujar(false, false, true, true);
}

void NorvaldArquivosJanela::alternarOcultos() {
  m_ocultos = !m_ocultos;
  if (m_botaoOcultos != nullptr) {
    m_botaoOcultos->setSelected(m_ocultos);
    m_botaoOcultos->setGlyph(m_ocultos ? "eye-off" : "eye");
  }
  m_sel = -1;
  listar();
  m_aviso = m_ocultos ? "Mostrando arquivos ocultos." : "Arquivos ocultos escondidos.";
  sujar(false, false, true, true);
}

void NorvaldArquivosJanela::sujar(bool trilha, bool lateral, bool centro, bool previa) {
  m_sujoTrilha = m_sujoTrilha || trilha;
  m_sujoLateral = m_sujoLateral || lateral;
  m_sujoCentro = m_sujoCentro || centro;
  m_sujoPrevia = m_sujoPrevia || previa;
  refazerEscolha();
  if (m_surface != nullptr) {
    m_surface->requestLayout();
  }
}

// ---------------------------------------------------------------- cena

void NorvaldArquivosJanela::prepareFrame(bool /*needsUpdate*/, bool /*needsLayout*/) {
  if (m_render == nullptr || m_surface == nullptr) return;
  const auto largura = static_cast<float>(m_surface->width());
  const auto altura = static_cast<float>(m_surface->height());
  if (largura <= 0 || altura <= 0) return;

  m_render->makeCurrent(m_surface->renderTarget());
  Renderer& renderer = m_surface->renderTarget().renderer();

  if (m_cena == nullptr) {
    montar(largura, altura);
  }
  m_cena->setSize(largura, altura);
  for (auto& filho : m_cena->children()) {
    if (filho.get() == m_fantasma || filho.get() == m_marcaSoltar || filho.get() == m_lacoCaixa || filho.get() == m_olhada) continue; // tamanho próprio
    filho->setSize(largura, altura);
  }
  const float s = escala();
  // janela em meia tela: a prévia dá lugar aos arquivos, e volta quando houver espaço
  if (const bool cabe = largura >= kLarguraComPrevia * s; cabe != m_previaCabe) {
    m_previaCabe = cabe;
    m_sujoPrevia = true;
  }
  if (m_sujoTrilha) refazerTrilha();
  if (m_sujoLateral) refazerLateral();
  if (m_sujoCentro) refazerCentro();
  if (m_sujoPrevia) refazerPrevia();
  m_raiz->layout(renderer);
  organizarPista(renderer);
  if (m_sujoOlhada || (m_olhada != nullptr && (m_olhada->width() != largura || m_olhada->height() != altura))) {
    m_sujoOlhada = false;
    refazerOlhada(renderer, largura, altura);
  }
  if (m_leitura != nullptr && m_leitura->layoutDirty()) m_leitura->layout(renderer);
  if (m_focarNome && m_campoNome != nullptr) {
    m_focarNome = false;
    m_entrada.setFocus(m_campoNome->inputArea());
  } else if (m_focarNome && m_campoSalvar != nullptr) {
    m_focarNome = false;
    m_entrada.setFocus(m_campoSalvar->inputArea());
    // o nome marcado e a extensão de fora: digitar troca só o nome
    const auto tronco = fs::path(m_campoSalvar->value()).stem().string().size();
    m_campoSalvar->selectRange(0, tronco);
  }
}

void NorvaldArquivosJanela::montar(float largura, float altura) {
  const float s = escala();
  m_cena = ui::node({});
  m_cena->setSize(largura, altura);

  m_cena->addChild(ui::box({.width = largura, .height = altura,
                            .configure = [s](Box& b) { norvald::janela::fundo(b, s); }}));

  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F, .width = largura,
                          .height = altura});

  // .titulo.a-barra: 44 px, botões de 28, trilha, modos, busca sem moldura, botões da janela
  m_alturaBarra = norvald::janela::kAlturaBarra * s;
  auto barra = ui::row({.align = FlexAlign::Center, .gap = e::rColado * s, .paddingH = norvald::janela::kRespiroBarra * s,
                        .height = m_alturaBarra});
  barra->addChild(botaoIcone("chevron-left", s, [this] { voltar(); }));
  barra->addChild(botaoIcone("chevron-right", s, [this] { avancar(); }));
  barra->addChild(botaoIcone("arrow-up", s, [this] { subir(); }));
  barra->addChild(ui::row({.out = &m_trilha, .align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingH = e::rGrupo * s,
                           .clipChildren = true, .flexGrow = 1.0F}));
  barra->addChild(botaoIcone("layout-grid", s, [this] {
    m_lista = false;
    sujar(false, false, true, false);
  }));
  barra->addChild(botaoIcone("list", s, [this] {
    m_lista = true;
    sujar(false, false, true, false);
  }));
  // 20/12 (R10): os ocultos tinham só atalho; agora há botão (e Ctrl+Shift+.). Acende com os ocultos à mostra.
  barra->addChild(ui::button({.out = &m_botaoOcultos, .glyph = "eye", .glyphSize = e::iBotao * s, .selected = m_ocultos,
                              .customPalette = norvald::paletas::icone(),
                              .tooltip = "Mostrar arquivos ocultos (Ctrl+Shift+.)", .radius = 8 * s, .width = 28 * s,
                              .height = 28 * s,
                              .onClick = [this] { alternarOcultos(); }}));
  barra->addChild(botaoIcone("layout-sidebar-right", s, [this] {
    m_comPrevia = !m_comPrevia;
    sujar(false, false, true, true);
  }));
  auto busca = norvald::janela::busca({.out = &m_campoBusca,
                             .placeholder = "Buscar nesta pasta",
                             .onChange = [this](const std::string& texto) {
                               m_busca = texto;
                               m_sel = -1;
                               filtrar();
                               sujar(false, false, true, true);
                             },
                             .onSubmit = [this](const std::string&) {
                               if (!m_itens.empty()) ativar(m_sel >= 0 ? m_sel : 0);
                             }}, s);
  busca->setSize(190 * s, busca->height());
  busca->setMinWidth(190 * s);
  busca->setMaxWidth(190 * s);
  barra->addChild(std::move(busca));
  barra->addChild(ui::row({.width = 6 * s, .height = 1}));
  barra->addChild(norvald::janela::botoes({
      .appId = "norvald.arquivos",
      .minimizar = [this] { if (m_surface) m_surface->minimize(); },
      .maximizar = [this] { if (m_surface) m_surface->toggleMaximized(); },
      .fechar = [this] { fechar(); },
  }, s));
  raiz->addChild(std::move(barra));
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));

  // .corpo: grid 200 | 1fr | 260, com as linhas de separação do protótipo
  auto corpo = ui::row({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F});
  auto lateral = ui::scrollView({.scrollbarVisible = false, .width = kLarguraLateral * s});
  m_lateral = lateral->content();
  m_lateral->setAlign(FlexAlign::Stretch);
  m_lateral->setGap(0.0F);
  m_lateral->setPadding(10 * s, 8 * s);
  corpo->addChild(std::move(lateral));
  corpo->addChild(ui::box({.fill = e::linha(), .width = 1.0F}));
  corpo->addChild(ui::column({.out = &m_centro, .align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F}));
  corpo->addChild(ui::box({.fill = e::linha(), .width = 1.0F}));
  corpo->addChild(ui::column({.out = &m_previa, .align = FlexAlign::Stretch, .gap = 0.0F, .padding = e::rBloco * s,
                              .width = kLarguraPrevia * s}));
  raiz->addChild(std::move(corpo));
  if (m_escolha) montarEscolha(*raiz, s);
  m_cena->addChild(std::move(raiz));

  m_entrada.setTextInputContext(m_surface->wlSurface(), m_wayland->textInputService());
  m_entrada.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t forma) {
    m_wayland->setCursorShape(serial, forma);
  });
  m_entrada.setHoverChangeCallback([this](InputArea*, InputArea* proximo) {
    if (m_surface != nullptr) {
      TooltipManager::instance().onHoverChange(proximo, m_surface->xdgSurface(),
                                               m_wayland->outputForSurface(m_surface->wlSurface()));
    }
  });
  m_entrada.setSceneRoot(m_cena.get());
  m_surface->setSceneRoot(m_cena.get());
  m_sujoTrilha = m_sujoLateral = m_sujoCentro = m_sujoPrevia = true;
}

// o trabalho do motor que contém este caminho (a raiz mais longa ganha)
const NorvaldArquivosJanela::Trabalho* NorvaldArquivosJanela::trabalhoDe(const fs::path& p) const {
  const Trabalho* melhor = nullptr;
  for (const auto& t : m_trabalhos) {
    const auto rel = p.lexically_relative(t.raiz);
    if (!rel.empty() && !rel.string().starts_with("..") && (melhor == nullptr || t.raiz.size() > melhor->raiz.size())) {
      melhor = &t;
    }
  }
  return melhor;
}

void NorvaldArquivosJanela::refazerTrilha() {
  m_sujoTrilha = false;
  if (m_trilha == nullptr) return;
  const float s = escala();
  m_trilha->clearChildren();
  // .a-cam: "Trabalhos › Exemplo" dentro de um trabalho; "Início › Documentos" na pasta pessoal; senão da raiz
  std::vector<std::pair<std::string, fs::path>> partes;
  std::string nomeBusca;
  if (m_pasta == kRecentes) {
    partes.emplace_back("Favoritos", fs::path());
    partes.emplace_back("Recentes", kRecentes);
    nomeBusca = "Recentes";
  } else if (m_pasta == kLixeira) {
    partes.emplace_back("Favoritos", fs::path());
    partes.emplace_back("Lixeira", kLixeira);
    nomeBusca = "Lixeira";
  } else {
    const fs::path h = casa();
    fs::path base;
    fs::path resto;
    if (const Trabalho* t = trabalhoDe(m_pasta); t != nullptr) {
      partes.emplace_back("Trabalhos", fs::path());
      partes.emplace_back(t->nome, fs::path(t->raiz));
      base = t->raiz;
      const auto rel = m_pasta.lexically_relative(base);
      resto = rel == "." ? fs::path() : rel;
    } else if (const auto rel = m_pasta.lexically_relative(h); !rel.empty() && !rel.string().starts_with("..")) {
      partes.emplace_back("Início", h);
      base = h;
      resto = rel == "." ? fs::path() : rel;
    } else {
      partes.emplace_back("Computador", fs::path("/"));
      base = "/";
      resto = m_pasta.relative_path();
    }
    fs::path acc = base;
    for (const auto& pedaco : resto) {
      acc /= pedaco;
      partes.emplace_back(pedaco.string(), acc);
    }
    nomeBusca = partes.back().first;
  }
  if (partes.size() > 5) {
    partes.erase(partes.begin() + 1, partes.end() - 3);
    partes.insert(partes.begin() + 1, {"…", fs::path()});
  }
  for (std::size_t i = 0; i < partes.size(); ++i) {
    const bool ultima = i + 1 == partes.size();
    const auto [nome, alvo] = partes[i];
    if (i > 0) {
      m_trilha->addChild(ui::label({.text = "›", .fontSize = e::tCorpo * s, .color = e::tinta3()}));
    }
    // .a-cam b: a última em tinta e negrito; as outras em tinta3, clicáveis
    auto rotulo = ui::label({.text = nome, .fontSize = e::tCorpo * s,
                             .color = ultima ? e::tinta() : e::tinta3(), .maxLines = 1});
    if (alvo.empty() || ultima) {
      m_trilha->addChild(std::move(rotulo));
      continue;
    }
    (void)rotulo;
    auto paletaCam = norvald::paletas::icone();
    paletaCam.normal.label = e::tinta3();
    paletaCam.hover.label = e::tinta();
    m_trilha->addChild(ui::button({.text = nome, .fontSize = e::tCorpo * s, .customPalette = paletaCam, .paddingV = 2 * s,
                                   .paddingH = e::rColado * s, .radius = 6 * s, .onClick = [this, alvo] { irPara(alvo); }}));
  }
  if (m_campoBusca != nullptr) {
    m_campoBusca->setPlaceholder("Buscar em " + nomeBusca);
  }
}

void NorvaldArquivosJanela::refazerLateral() {
  m_sujoLateral = false;
  if (m_lateral == nullptr) return;
  const float s = escala();
  if (!m_favoritosLidos) {
    m_favoritos.carregar({casa(), pastaDoUsuario("DOCUMENTS", "Documents"), pastaDoUsuario("DOWNLOAD", "Downloads"),
                          pastaDoUsuario("PICTURES", "Pictures")});
    m_favoritosLidos = true;
  }
  std::erase_if(m_alvos, [](const Alvo& a) { return a.lateral; });
  m_lateral->clearChildren();
  bool primeiro = true;
  // .a-lado h6: 11 px, 600, tinta3; margem 12 8 4 (a primeira 2)
  const auto titulo = [&](std::string_view t, bool alvoFavoritos = false) {
    m_lateral->addChild(ui::row({.paddingH = e::rGrupo * s, .height = (primeiro ? 4 : 14) * s}));
    auto linha = ui::row({.paddingV = 2 * s, .paddingH = e::rGrupo * s},
                         ui::label({.text = std::string(t), .fontSize = e::tLegenda * s,
                                    .color = e::tinta3()}));
    if (alvoFavoritos) {
      m_alvos.push_back({.no = linha.get(), .tituloFavoritos = true, .lateral = true});
    }
    m_lateral->addChild(std::move(linha));
    m_lateral->addChild(ui::row({.height = 4 * s}));
    primeiro = false;
  };
  // .a-it: ícone 15, 13 px, padding 5 8, raio 8; .sel com o cobre a 16%
  auto paleta = norvald::paletas::navegacao();
  paleta.hover.bg = e::fio(0.06F, 0.07F);
  paleta.selected = Button::ButtonStateColors{.bg = cobreA(0.16F), .border = e::transparente(), .label = e::tinta()};
  auto paletaSeta = norvald::paletas::icone();
  paletaSeta.hover.bg = e::fio(0.08F, 0.09F);

  // uma linha da lateral: recuo da profundidade, seta (se a pasta tem filhos) e o botão
  const auto item = [&](int nivel, std::string_view glifo, std::string nome, const fs::path& alvo,
                        std::function<void()> acao, bool real, int favorito = -1) {
    const bool aqui = !alvo.empty() && alvo == m_pasta;
    auto linha = ui::row({.align = FlexAlign::Center, .gap = 0.0F});
    if (nivel > 0) linha->addChild(ui::row({.width = static_cast<float>(nivel) * 12 * s, .height = 1}));
    const float lado = 16 * s;
    if (real && norvald::ArquivosArvore::temSubpastas(alvo, m_ocultos)) {
      const bool aberta = m_abertas.contains(alvo);
      linha->addChild(ui::button({.glyph = aberta ? "chevron-down" : "chevron-right", .glyphSize = e::iTexto * s,
                                  .customPalette = paletaSeta, .radius = 5 * s, .width = lado, .height = lado,
                                  .onClick = [this, alvo] { alternarRamo(alvo); }}));
    } else {
      linha->addChild(ui::row({.width = lado, .height = 1}));
    }
    auto b = ui::button({.glyph = std::string(glifo), .fontSize = e::tCorpo * s, .glyphSize = e::iBotao * s, .selected = aqui,
                         .contentAlign = ButtonContentAlign::Start, .customPalette = paleta, .paddingV = e::rColado * s,
                         .paddingH = e::rGrupo * s, .gap = e::rGrupo * s, .radius = 8 * s, .flexGrow = 1.0F,
                         .onClick = std::move(acao)});
    b->addChild(ui::label({.text = std::move(nome), .fontSize = e::tCorpo * s, .color = aqui ? e::tinta() : e::tinta2(),
                           .maxLines = 1, .flexGrow = 1.0F}));
    if (real) {
      b->setOnRightClickWithPointer([this, alvo, favorito](float x, float y, std::uint32_t serial, std::uint32_t) {
        abrirMenu(x, y, serial, -1, alvo, favorito);
      });
      m_alvos.push_back({.no = linha.get(), .caminho = alvo, .favorito = favorito, .lateral = true});
    }
    linha->addChild(std::move(b));
    m_lateral->addChild(std::move(linha));
  };
  // a pasta e, se o ramo está aberto, as subpastas (até 12 níveis: link que volta para cima não trava a lateral)
  std::function<void(const fs::path&, int)> ramo = [&](const fs::path& p, int nivel) {
    if (nivel > 12 || !m_abertas.contains(p)) return;
    for (const auto& sub : norvald::ArquivosArvore::subpastas(p, m_ocultos)) {
      item(nivel, "folder", sub.filename().string(), sub, [this, sub] { irPara(sub); }, true);
      ramo(sub, nivel + 1);
    }
  };
  const auto raiz = [&](std::string_view glifo, std::string nome, const fs::path& alvo, int favorito = -1) {
    item(0, glifo, std::move(nome), alvo, [this, alvo] { irPara(alvo); }, true, favorito);
    ramo(alvo, 1);
  };

  if (!m_escolha || !m_trabalhos.empty()) titulo("Trabalhos");
  for (const auto& t : m_trabalhos) raiz("folder", t.nome, t.raiz);
  if (!m_escolha) item(0, "plus", "Novo trabalho", {}, [] {
    PanelManager::instance().openPanel("central", PanelOpenRequest{.context = "motor"});
  }, false);

  // Favoritos da pessoa: fixar pelo clique direito ou arrastando uma pasta até aqui; arrastar entre eles reordena
  titulo("Favoritos", true);
  const auto home = casa();
  for (std::size_t i = 0; i < m_favoritos.pastas().size(); ++i) {
    const auto& p = m_favoritos.pastas()[i];
    const std::string nome = p == home ? std::string("Início") : p.filename().string();
    const std::string_view glifo = p == home ? "home"
                                   : p == pastaDoUsuario("DOWNLOAD", "Downloads") ? "download"
                                   : p == pastaDoUsuario("PICTURES", "Pictures")  ? "photo"
                                   : p == pastaDoUsuario("DOCUMENTS", "Documents") ? "file-text"
                                                                                  : "folder";
    raiz(glifo, nome, p, static_cast<int>(i));
  }
  if (m_favoritos.pastas().empty()) {
    m_lateral->addChild(ui::row({.paddingV = e::rColado * s, .paddingH = e::rGrupo * s},
                                ui::label({.text = "Arraste uma pasta para cá", .fontSize = e::tLegenda * s,
                                           .color = e::tinta3()})));
  }

  titulo("Mais");
  item(0, "clock", "Recentes", kRecentes, [this] { irPara(kRecentes); }, false);
  // 20/12/2026 (G5): navega na pasta montada (rclone ou gvfs); sem montagem, avisa em vez de abrir o Nautilus.
  // O motor nunca lê o Drive: aqui é só o navegador.
  item(0, "cloud", "Google Drive", {}, [this] { abrirDrive(); }, false);
  if (!m_escolha) item(0, "trash", "Lixeira", kLixeira, [this] { irPara(kLixeira); }, false);
}

void NorvaldArquivosJanela::alternarRamo(const fs::path& pasta) {
  if (!m_abertas.erase(pasta)) m_abertas.insert(pasta);
  sujar(false, true, false, false);
}

// a árvore se abre sozinha até a pasta aberta, debaixo de cada raiz que a contém (trabalho ou favorito)
void NorvaldArquivosJanela::abrirArvoreAte(const fs::path& pasta) {
  if (pasta == kRecentes || pasta == kLixeira) return;
  const auto abrirSob = [&](const fs::path& r) {
    for (const auto& p : norvald::ArquivosArvore::caminhoAte(r, pasta)) m_abertas.insert(p);
  };
  for (const auto& t : m_trabalhos) abrirSob(t.raiz);
  for (const auto& f : m_favoritos.pastas()) {
    if (f != casa()) abrirSob(f); // Início contém tudo: abrir a casa inteira enche a lateral
  }
}

void NorvaldArquivosJanela::fixarNaLateral(const fs::path& pasta) {
  m_aviso = m_favoritos.fixar(pasta) ? "Fixado nos Favoritos." : "Já está nos Favoritos.";
  sujar(false, true, false, true);
}

// ---- clique direito (21/12): o menu do sistema (ContextMenuPopup), preso à janela
void NorvaldArquivosJanela::abrirMenu(float x, float y, std::uint32_t serial, int indice, const fs::path& pasta,
                                      int favorito) {
  if (m_wayland == nullptr || m_render == nullptr || m_surface == nullptr || m_surface->xdgSurface() == nullptr) {
    return;
  }
  m_menuItem = indice;
  m_menuPasta = pasta;
  m_menuFavorito = favorito;
  if (indice >= 0 && !m_sel.contem(indice)) selecionar(indice); // dentro da seleção, o menu vale para todos

  using E = ContextMenuControlEntry;
  std::vector<E> ent;
  const auto acao = [&](std::int32_t id, std::string rotulo, std::string glifo, bool ativo = true,
                        std::optional<std::string> atalho = std::nullopt, bool perigo = false) {
    ent.push_back(E{.id = id, .label = std::move(rotulo), .enabled = ativo, .glyph = std::move(glifo),
                    .shortcut = std::move(atalho), .destructive = perigo});
  };
  const auto linha = [&] { ent.push_back(E{.separator = true}); };
  const bool haColar = norvald::ArquivosRecortar::haRecortados(depRecortar());
  const bool pastaReal = m_pasta != kRecentes && m_pasta != kLixeira;

  const bool varios = m_sel.varios();
  if (m_escolha) {
    // no seletor o menu só anda e cria pasta: mover, apagar e fixar são da janela do Arquivos
    const bool ehPasta = indice >= 0 && indice < static_cast<int>(m_itens.size())
                             ? m_itens[static_cast<std::size_t>(indice)].pasta
                             : !pasta.empty();
    if (indice >= 0 || ehPasta) {
      acao(kAbrir, ehPasta ? std::string("Abrir pasta") : m_escolha->verbo(), ehPasta ? "folder" : "check");
    } else {
      acao(kNovaPasta, "Nova pasta", "folder-plus", pastaReal, "Ctrl+Shift+N");
      acao(kOcultos, m_ocultos ? "Esconder ocultos" : "Mostrar ocultos", "eye", true, "Ctrl+Shift+.");
    }
  } else if (indice >= 0 && indice < static_cast<int>(m_itens.size())) {
    const auto& it = m_itens[static_cast<std::size_t>(indice)];
    if (m_pasta == kLixeira) {
      acao(kRestaurar, "Restaurar", "arrow-back-up");
      linha();
      acao(kApagarDeVez, "Apagar de vez…", "trash", true, std::nullopt, true);
    } else {
      acao(kAbrir, "Abrir", "external-link", !varios, "Ctrl+O");
      linha();
      acao(kCopiar, "Copiar", "copy", true, "Ctrl+C");
      acao(kRecortar, "Recortar", "scissors", true, "Ctrl+X");
      if (it.pasta && !varios) acao(kColar, "Colar dentro", "clipboard", haColar);
      acao(kRenomear, "Renomear", "pencil", !varios, "F2");
      acao(kPrateleira, "Guardar na prateleira", "pin");
      if (it.pasta && !varios) {
        if (m_favoritos.contem(it.caminho)) {
          acao(kDesafixar, "Tirar dos Favoritos", "pinned");
        } else {
          acao(kFixar, "Fixar nos Favoritos", "pinned");
        }
      }
      linha();
      acao(kParaLixeira, "Mover para a lixeira", "trash", true, "Delete", true);
    }
  } else if (!pasta.empty()) {
    // pasta da lateral (trabalho, favorito ou ramo da árvore)
    acao(kAbrir, "Abrir", "external-link");
    acao(kNovaPasta, "Nova pasta aqui", "folder-plus");
    acao(kColar, "Colar aqui", "clipboard", haColar);
    linha();
    if (favorito >= 0) {
      acao(kSubir, "Subir", "arrow-up", favorito > 0);
      acao(kDescer, "Descer", "arrow-down", favorito + 1 < static_cast<int>(m_favoritos.pastas().size()));
      acao(kDesafixar, "Tirar dos Favoritos", "pinned");
    } else if (m_favoritos.contem(pasta)) {
      acao(kDesafixar, "Tirar dos Favoritos", "pinned");
    } else {
      acao(kFixar, "Fixar nos Favoritos", "pinned");
    }
  } else {
    // vazio do centro
    acao(kNovaPasta, "Nova pasta", "folder-plus", pastaReal, "Ctrl+Shift+N");
    acao(kColar, "Colar", "clipboard", haColar && pastaReal, "Ctrl+V");
    acao(kDesfazer, "Desfazer", "arrow-back-up", m_desfazer.ha(), "Ctrl+Z");
    linha();
    acao(kOcultos, m_ocultos ? "Esconder ocultos" : "Mostrar ocultos", "eye", true, "Ctrl+Shift+.");
    if (pastaReal) {
      if (m_favoritos.contem(m_pasta)) {
        acao(kDesafixar, "Tirar esta pasta dos Favoritos", "pinned");
      } else {
        acao(kFixar, "Fixar esta pasta nos Favoritos", "pinned");
      }
      m_menuPasta = m_pasta;
    }
  }

  mostrarMenu(std::move(ent), x, y, serial);
}

void NorvaldArquivosJanela::mostrarMenu(std::vector<ContextMenuControlEntry> ent, float x, float y,
                                        std::uint32_t serial) {
  if (m_menu == nullptr) {
    m_menu = std::make_unique<ContextMenuPopup>(*m_wayland, *m_render);
    m_menu->setOnActivate([this](const ContextMenuControlEntry& e) {
      if (m_menu != nullptr) m_menu->close();
      const auto copia = e;
      DeferredCall::callLater([this, copia, vivo = std::weak_ptr<bool>(m_vivo)] {
        if (auto v = vivo.lock(); v != nullptr && *v) executarMenu(copia);
      });
    });
  } else if (m_menu->isOpen()) {
    m_menu->close();
  }
  if (m_config != nullptr) m_menu->setShadowConfig(m_config->config().shell.shadow);
  const float sc = escala();
  m_menu->open(ContextMenuPopupRequest{
      .entries = std::move(ent),
      .minMenuWidth = 210.0F * sc,
      .maxMenuWidth = 300.0F * sc,
      .maxVisible = 16,
      .anchor = PopupAnchorRect{.x = static_cast<std::int32_t>(x), .y = static_cast<std::int32_t>(y)},
      .parent = PopupSurfaceParent{.xdgSurface = m_surface->xdgSurface(),
                                   .output = m_wayland->outputForSurface(m_surface->wlSurface())},
      .inputSerial = serial,
  });
}

void NorvaldArquivosJanela::executarMenu(const ContextMenuControlEntry& entrada) {
  const int idx = m_menuItem;
  const fs::path pasta = m_menuPasta;
  const bool temItem = idx >= 0 && idx < static_cast<int>(m_itens.size());
  if (m_escolha && entrada.id >= kFiltro) {
    m_escolha->filtro = entrada.id - kFiltro;
    if (m_botaoFiltro != nullptr) {
      m_botaoFiltro->setText(m_escolha->filtros[static_cast<std::size_t>(m_escolha->filtro)].nome);
    }
    m_sel = -1;
    filtrar();
    sujar(false, false, true, true);
    return;
  }
  switch (entrada.id) {
  case kAbrir:
    if (temItem) {
      ativar(idx);
    } else if (!pasta.empty()) {
      irPara(pasta);
    }
    break;
  case kNovaPasta: criarPasta(pasta.empty() ? m_pasta : pasta); break;
  case kCopiar: copiarSelecao(); break;
  case kRecortar: recortarSelecao(); break;
  case kColar: {
    fs::path destino = temItem ? m_itens[static_cast<std::size_t>(idx)].caminho : pasta;
    if (destino.empty() || destino == m_pasta) {
      colarRecortados();
    } else {
      colarEm(destino);
    }
    break;
  }
  case kRenomear: iniciarRenomear(); break;
  case kPrateleira: guardarNaPrateleira(); break;
  case kFixar: fixarNaLateral(temItem ? m_itens[static_cast<std::size_t>(idx)].caminho : pasta); break;
  case kDesafixar:
    m_favoritos.desafixar(temItem ? m_itens[static_cast<std::size_t>(idx)].caminho : pasta);
    m_aviso = "Tirado dos Favoritos.";
    sujar(false, true, false, true);
    break;
  case kSubir:
    if (m_menuFavorito > 0) m_favoritos.mover(static_cast<std::size_t>(m_menuFavorito),
                                              static_cast<std::size_t>(m_menuFavorito - 1));
    sujar(false, true, false, false);
    break;
  case kDescer:
    if (m_menuFavorito >= 0) m_favoritos.mover(static_cast<std::size_t>(m_menuFavorito),
                                               static_cast<std::size_t>(m_menuFavorito + 1));
    sujar(false, true, false, false);
    break;
  case kParaLixeira: moverParaLixeira(); break;
  case kRestaurar: restaurarSelecao(); break;
  case kApagarDeVez: pedirApagarDeVez(); break; // a barra de baixo ainda pede a confirmação por clique
  case kOcultos: alternarOcultos(); break;
  case kDesfazer: desfazer(); break;
  default: break;
  }
}

// "Nova pasta" (depois "Nova pasta 2"…) e já entra no renomear, como no Finder e no Windows
void NorvaldArquivosJanela::criarPasta(const fs::path& onde) {
  if (onde.empty() || onde == kRecentes || onde == kLixeira) return;
  std::error_code ec;
  fs::path nova = onde / "Nova pasta";
  for (int n = 2; fs::exists(nova, ec) && n < 1000; ++n) nova = onde / std::format("Nova pasta {}", n);
  if (!fs::create_directory(nova, ec) || ec) {
    m_aviso = "Não deu para criar a pasta: " + ec.message();
    sujar(false, false, false, true);
    return;
  }
  if (onde != m_pasta) {
    irPara(onde);
  } else {
    listar();
  }
  selecionarCaminho(nova);
  if (m_escolha) irPara(nova); // no seletor não há renomear: entra nela
  iniciarRenomear();
  sujar(false, true, true, true);
}

// ---- arrastar dentro da janela (21/12)
const NorvaldArquivosJanela::Alvo* NorvaldArquivosJanela::alvoEm(float x, float y) const {
  const Alvo* melhor = nullptr;
  const LayoutRect v = m_rolagemCentro != nullptr ? m_rolagemCentro->contentViewportRect() : LayoutRect{};
  for (const auto& a : m_alvos) {
    if (a.no == nullptr) continue;
    if (a.item >= 0 && (y < v.y || y >= v.y + v.height)) continue; // rolada para baixo da barra ou do rodapé
    float ax = 0.0F;
    float ay = 0.0F;
    Node::absolutePosition(a.no, ax, ay);
    if (x >= ax && x < ax + a.no->width() && y >= ay && y < ay + a.no->height()) melhor = &a;
  }
  return melhor;
}

void NorvaldArquivosJanela::moverFantasma(float x, float y) {
  if (m_cena == nullptr) return;
  const float s = escala();
  if (m_fantasma == nullptr) {
    const auto& o = m_arrasto.origem;
    const bool todos = o.item >= 0 && m_sel.varios() && m_sel.contem(o.item);
    const std::string nome = todos                 ? itens(m_sel.quantos())
                             : o.caminho == casa() ? std::string("Início")
                                                   : o.caminho.filename().string();
    auto f = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s, .paddingH = e::rGrupo * s,
                      .fill = e::vidroJanela(), .radius = 8 * s,
                      .border = cobreA(0.55F)},
                     ui::glyph({.glyph = o.pasta ? "folder" : "file", .glyphSize = e::iTexto * s, .color = e::tinta2()}),
                     ui::label({.text = nome, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}));
    m_fantasma = m_cena->addChild(std::move(f));
  }
  // onde vai cair: contorno de cobre no alvo (ou nada, se ali não aceita)
  if (m_marcaSoltar != nullptr) {
    (void)m_cena->removeChild(m_marcaSoltar);
    m_marcaSoltar = nullptr;
  }
  const Alvo* t = alvoEm(x, y);
  const auto& o = m_arrasto.origem;
  const bool aceita = t != nullptr && t->no != o.no &&
                      (t->tituloFavoritos ? o.pasta
                       : o.favorito >= 0  ? t->favorito >= 0
                       : o.item >= 0      ? t->pasta && t->caminho != o.caminho
                                          : false);
  if (aceita) {
    float ax = 0.0F;
    float ay = 0.0F;
    Node::absolutePosition(t->no, ax, ay);
    auto marca = ui::box({.width = t->no->width(), .height = t->no->height(), .configure = [s, ax, ay](Box& b) {
                            b.setPosition(ax, ay);
                            b.setStyle(RoundedRectStyle{.fill = norvald::estilo::corDestaque(0.10F),
                                                        .border = norvald::estilo::corDestaque(0.70F), .radius = Radii(8 * s),
                                                        .borderWidth = 1.0F});
                          }});
    m_marcaSoltar = m_cena->addChild(std::move(marca));
  }
  m_fantasma->setPosition(x + 14 * s, y + 10 * s);
  if (m_fantasma != nullptr && m_marcaSoltar != nullptr) {
    // o fantasma fica por cima da marca
    auto f = m_cena->removeChild(m_fantasma);
    m_fantasma = m_cena->addChild(std::move(f));
  }
  m_surface->requestLayout();
}

void NorvaldArquivosJanela::soltarArrasto(float x, float y) {
  const Alvo* t = alvoEm(x, y);
  const Alvo o = m_arrasto.origem;
  if (m_cena != nullptr) {
    if (m_fantasma != nullptr) (void)m_cena->removeChild(m_fantasma);
    if (m_marcaSoltar != nullptr) (void)m_cena->removeChild(m_marcaSoltar);
  }
  m_fantasma = nullptr;
  m_marcaSoltar = nullptr;
  if (t == nullptr || t->no == o.no) {
    sujar(false, false, false, false);
    return;
  }
  const Alvo destino = *t; // o refazer da lateral apaga m_alvos
  if (destino.tituloFavoritos && o.pasta) {
    if (o.favorito >= 0) {
      m_favoritos.mover(static_cast<std::size_t>(o.favorito), m_favoritos.pastas().size() - 1);
    } else {
      fixarNaLateral(o.caminho);
    }
    sujar(false, true, false, true);
    return;
  }
  if (o.favorito >= 0) {
    // reordenar: só entre favoritos; soltar numa pasta qualquer não move a pasta de verdade
    if (destino.favorito >= 0) {
      m_favoritos.mover(static_cast<std::size_t>(o.favorito), static_cast<std::size_t>(destino.favorito));
      sujar(false, true, false, false);
    }
    return;
  }
  if (o.item >= 0 && destino.pasta && !destino.caminho.empty() && destino.caminho != o.caminho) {
    // item do centro numa pasta: move de verdade (nunca sobrescreve; entre discos copia e apaga a origem)
    std::vector<fs::path> levar{o.caminho};
    if (m_sel.contem(o.item)) {
      levar.clear();
      for (const auto& it : selecionados()) {
        if (it.caminho != destino.caminho) levar.push_back(it.caminho);
      }
    }
    std::size_t foram = 0;
    std::string falha;
    std::vector<norvald::ArquivosDesfazer::Passo> passos;
    for (const auto& p : levar) {
      const auto r = norvald::ArquivosRecortar::moverParaPasta(p, destino.caminho);
      if (r.ok) {
        ++foram;
        passos.push_back({.antes = p, .agora = destino.caminho / p.filename()});
      } else {
        falha = p.filename().string() + ": " + r.erro;
      }
    }
    m_desfazer.registrar(std::move(passos));
    m_sel = -1;
    listar();
    const std::string para = destino.caminho.filename().string();
    m_aviso = !falha.empty()     ? falha
              : levar.size() > 1 ? std::format("{} movidos para {}. Cmd+Z desfaz.", itens(foram), para)
                                 : "Movido para " + para + ". Cmd+Z desfaz.";
    sujar(false, true, true, true);
  }
}

// ---- as fichas do centro (24/12): montadas uma a uma pela pista, só perto da vista
norvald::ArquivosPista::Receita NorvaldArquivosJanela::receitaDaPista(float s) {
  const float t = kTamanhos[m_tamanho];
  // o que vale para todas: modo, tamanho, escala e cores
  const Color destaque = norvald::estilo::corDestaque();
  const std::string geral = std::format("{}|{}|{}|{}|{:.3f},{:.3f},{:.3f}", m_lista, m_tamanho, s, e::claro(),
                                        destaque.r, destaque.g, destaque.b);
  norvald::ArquivosPista::Receita r;
  r.total = static_cast<int>(m_itens.size());
  r.itemLargura = m_lista ? 0.0F : ladoDaFicha(t) * s;
  r.itemAltura = m_lista ? std::ceil((66.0F * 0.38F + 2 * e::rColado) * s) : alturaDaFicha(t) * s;
  r.vao = e::rGrupo * s;
  r.chave = [this, geral](int idx) {
    const Item& it = m_itens[static_cast<std::size_t>(idx)];
    return std::format("{}|{}|{}|{}|{}|{}|{}", geral, m_sel.contem(idx), it.pasta, it.tamanho,
                       it.alterado.time_since_epoch().count(), it.nome, it.caminho.native());
  };
  r.criar = [this](int idx) { return m_lista ? criarLinha(idx) : criarFicha(idx); };
  return r;
}

std::unique_ptr<Node> NorvaldArquivosJanela::criarLinha(int idx) {
  const float s = escala();
  const auto& it = m_itens[static_cast<std::size_t>(idx)];
  auto paleta = norvald::paletas::navegacao();
  paleta.hover.bg = e::fio(0.05F, 0.06F);
  paleta.selected = Button::ButtonStateColors{.bg = cobreA(0.14F),
                                              .border = e::transparente(), .label = e::tinta()};
  const bool sel = m_sel.contem(idx);
  auto linha = ui::button({.selected = sel, .contentAlign = ButtonContentAlign::Start, .customPalette = paleta,
                           .paddingV = e::rColado * s, .paddingH = e::rGrupo * s, .gap = e::rGrupo * s, .radius = 0.0F,
                           .onClick = [this, idx] { clicar(idx); }});
  linha->setOnRightClickWithPointer([this, idx](float x, float y, std::uint32_t serial, std::uint32_t) {
    abrirMenu(x, y, serial, idx, {}, -1);
  });
  linha->addChild(norvald::fichaComMiniatura(it.caminho, it.pasta, s, 0.38F, false,
                                             m_surface->renderTarget().renderer(), [this, idx, caminho = it.caminho, vivo = std::weak_ptr<bool>(m_vivo)] {
      if (auto v = vivo.lock(); v != nullptr && *v) chegouMiniatura(idx, caminho);
    }));
  linha->addChild(ui::label({.text = it.nome, .fontSize = e::tCorpo * s, .color = sel ? e::tinta() : e::tinta2(),
                             .maxLines = 1, .flexGrow = 1.0F}));
  linha->addChild(ui::label({.text = it.pasta ? "—" : tamanhoLegivel(it.tamanho), .fontSize = e::tCorpo * s,
                             .color = e::tinta3(), .width = 80 * s}));
  linha->addChild(ui::label({.text = dataLegivel(it.alterado), .fontSize = e::tCorpo * s, .color = e::tinta3(),
                             .width = 96 * s}));
  return linha;
}

std::unique_ptr<Node> NorvaldArquivosJanela::criarFicha(int idx) {
  const float s = escala();
  const float t = kTamanhos[m_tamanho];
  const auto& it = m_itens[static_cast<std::size_t>(idx)];
  auto paleta = norvald::paletas::navegacao();
  paleta.hover.bg = e::fio(0.05F, 0.06F);
  paleta.selected = Button::ButtonStateColors{.bg = e::transparente(), .border = e::transparente(),
                                              .label = e::tinta()};
  const bool sel = m_sel.contem(idx);
  auto bloco = ui::button({.selected = sel, .customPalette = paleta, .paddingV = e::rGrupo * s, .paddingH = e::rColado * s,
                           .radius = 12 * s, .width = ladoDaFicha(t) * s, .height = alturaDaFicha(t) * s,
                           .onClick = [this, idx] { clicar(idx); }});
  bloco->setOnRightClickWithPointer([this, idx](float x, float y, std::uint32_t serial, std::uint32_t) {
    abrirMenu(x, y, serial, idx, {}, -1);
  });
  auto col = ui::column({.align = FlexAlign::Center, .gap = e::rGrupo * s, .flexGrow = 1.0F});
  col->addChild(norvald::fichaComMiniatura(it.caminho, it.pasta, s, t, sel,
                                           m_surface->renderTarget().renderer(), [this, idx, caminho = it.caminho, vivo = std::weak_ptr<bool>(m_vivo)] {
      if (auto v = vivo.lock(); v != nullptr && *v) chegouMiniatura(idx, caminho);
    }));
  // .a-arq.sel .nm: o nome ganha fundo musgo a 20%
  col->addChild(ui::row({.align = FlexAlign::Center, .paddingH = e::rColado * s,
                         .fill = sel ? cobreA(0.20F) : e::transparente(),
                         .radius = 5 * s},
                        ui::label({.text = it.nome, .fontSize = e::tLegenda * s, .color = sel ? e::tinta() : e::tinta2(),
                                   .maxWidth = (ladoDaFicha(t) - 16) * s, .maxLines = 2,
                                   .textAlign = TextAlign::Center, .ellipsize = TextEllipsize::Middle})));
  bloco->addChild(std::move(col));
  return bloco;
}

void NorvaldArquivosJanela::chegouMiniatura(int idx, const fs::path& caminho) {
  if (m_surface == nullptr) return;
  const auto i = static_cast<std::size_t>(idx);
  // a pasta pode ter mudado enquanto a miniatura era feita
  if (m_pista != nullptr && i < m_itens.size() && m_itens[i].caminho == caminho) m_pista->esquecer(idx);
  sujar(false, false, false, m_sel == idx);
}

std::pair<float, float> NorvaldArquivosJanela::vistaNaPista() const {
  const LayoutRect v = m_rolagemCentro->contentViewportRect();
  float px = 0.0F;
  float py = 0.0F;
  Node::absolutePosition(m_pista, px, py);
  return {v.y - py, v.y - py + v.height};
}

void NorvaldArquivosJanela::organizarPista(Renderer& renderer) {
  if (m_pista == nullptr || m_rolagemCentro == nullptr) return;
  if (std::exchange(m_mostrarFoco, false) && m_sel >= 0 && m_sel < m_pista->grade().total()) {
    const auto q = m_pista->grade().item(m_sel);
    const auto [topo, base] = vistaNaPista();
    const float d = q.y < topo ? q.y - topo : std::max(0.0F, q.y + q.altura - base);
    if (d != 0.0F) m_rolagemCentro->setScrollOffset(m_rolagemCentro->scrollOffset() + d);
  }
  const auto [topo, base] = vistaNaPista();
  const bool falta = m_pista->organizar(renderer, topo, base);
  m_colunas = m_pista->grade().colunas();
  std::erase_if(m_alvos, [](const Alvo& a) { return !a.lateral; });
  for (const auto& [idx, f] : m_pista->fichas()) {
    if (std::cmp_greater_equal(idx, m_itens.size())) break; // lista já trocada, centro ainda por refazer
    const Item& it = m_itens[static_cast<std::size_t>(idx)];
    m_alvos.push_back({.no = f.no, .caminho = it.caminho, .item = idx, .pasta = it.pasta});
  }
  if (falta) {
    DeferredCall::callLater([this, vivo = std::weak_ptr<bool>(m_vivo)] {
      if (auto v = vivo.lock(); v != nullptr && *v && m_surface != nullptr) m_surface->requestLayout();
    });
  }
}

void NorvaldArquivosJanela::refazerCentro() {
  m_sujoCentro = false;
  if (m_centro == nullptr) return;
  const float s = escala();
  // o campo de nome vai ser refeito: tira o foco antes de ele sumir
  if (m_campoNome != nullptr) {
    m_entrada.setFocus(nullptr);
    m_campoNome = nullptr;
  }
  std::unique_ptr<Node> pista;
  if (m_pista != nullptr && m_pista->parent() != nullptr) pista = m_pista->parent()->removeChild(m_pista);
  m_pista = nullptr;
  m_centro->clearChildren();
  std::erase_if(m_alvos, [](const Alvo& a) { return !a.lateral; });

  // .a-meio: padding 16, rodapé .a-pe dentro do mesmo fluxo
  auto rolagem = ui::scrollView({.out = &m_rolagemCentro, .state = &m_rolagem, .scrollbarVisible = true, .flexGrow = 1.0F});
  Flex* conteudo = rolagem->content();
  conteudo->setPadding(16 * s, 16 * s);

  if (!m_erro.empty() || m_itens.empty()) {
    conteudo->setAlign(FlexAlign::Center);
    conteudo->addChild(ui::row({.height = 80 * s}));
    conteudo->addChild(ui::glyph({.glyph = m_erro.empty() ? "folder" : "lock", .glyphSize = 34 * s,
                                  .color = e::tinta3()}));
    conteudo->addChild(ui::label({.text = !m_erro.empty()      ? m_erro
                                          : !m_busca.empty() ? "Nada com \"" + m_busca + "\" aqui."
                                          : m_pasta == kLixeira ? "A lixeira está vazia."
                                          : m_escolha && !m_todos.empty() && !m_escolha->escolhePasta()
                                              ? "Nenhum arquivo deste tipo aqui."
                                                             : "Pasta vazia.",
                                  .fontSize = e::tCorpo * s, .color = e::tinta2()}));
  } else if (m_lista) {
    // .a-lista: cabeçalho com linha embaixo, linhas de 6 8, a selecionada com o musgo a 14%
    conteudo->setAlign(FlexAlign::Stretch);
    conteudo->setGap(0.0F);
    auto cab = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s, .paddingH = e::rGrupo * s});
    cab->addChild(ui::label({.text = "Nome", .fontSize = e::tCorpo * s, .color = e::tinta3(), .flexGrow = 1.0F}));
    cab->addChild(ui::label({.text = "Tamanho", .fontSize = e::tCorpo * s, .color = e::tinta3(), .width = 80 * s}));
    cab->addChild(ui::label({.text = "Alterado", .fontSize = e::tCorpo * s, .color = e::tinta3(), .width = 96 * s}));
    conteudo->addChild(std::move(cab));
    conteudo->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  } else {
    conteudo->setAlign(FlexAlign::Stretch);
  }
  if (m_erro.empty() && !m_itens.empty()) {
    if (pista == nullptr) pista = std::make_unique<norvald::ArquivosPista>();
    m_pista = static_cast<norvald::ArquivosPista*>(pista.get());
    m_pista->setReceita(receitaDaPista(s));
    conteudo->addChild(std::move(pista));
    rolagem->setOnScrollChanged([this](float) {
      if (m_pista == nullptr || m_surface == nullptr) return;
      if (const auto [topo, base] = vistaNaPista(); m_pista->precisaOrganizar(topo, base)) m_surface->requestLayout();
    });
  }
  m_centro->addChild(std::move(rolagem));

  // .a-pe: "10 itens · 1 selecionado", 11,5 px em tinta3
  std::string rodape = std::to_string(m_itens.size()) + (m_itens.size() == 1 ? " item" : " itens");
  if (m_achados > m_itens.size()) {
    rodape = std::format("mostrando {} de {}: busque pelo nome para ver o resto", m_itens.size(), m_achados);
  }
  if (const auto n = m_sel.quantos(); n > 0) {
    rodape += std::format(" · {} selecionado{}", n, n == 1 ? "" : "s");
  }
  barraDoModo(s);
  auto pe = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s});
  pe->addChild(ui::label({.out = &m_rodape, .text = rodape, .fontSize = e::tLegenda * s, .color = e::tinta3(),
                          .flexGrow = 1.0F}));
  if (m_pasta == kLixeira && m_total > 0) {
    pe->addChild(ui::button({.text = "Esvaziar lixeira", .fontSize = e::tLegenda * s,
                             .customPalette = norvald::paletas::botao(false), .paddingV = e::rColado * s, .paddingH = e::rGrupo * s,
                             .radius = 8 * s, .onClick = [this] { pedirEsvaziar(); }}));
  }
  m_centro->addChild(std::move(pe));
}

// barra logo acima do rodapé: renomear (campo) ou pergunta de confirmação do que é permanente
void NorvaldArquivosJanela::barraDoModo(float s) {
  if (m_modo == Modo::Nenhum) return;
  m_centro->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  auto barra = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s});
  if (m_modo == Modo::Renomear) {
    barra->addChild(ui::label({.text = "Renomear", .fontSize = e::tCorpo * s, .color = e::tinta3()}));
    barra->addChild(ui::input({.out = &m_campoNome,
                               .value = m_textoModo,
                               .fontSize = e::tCorpo * s,
                               .controlHeight = 28 * s,
                               .flexGrow = 1.0F,
                               .onChange = [this](const std::string& t) { m_textoModo = t; },
                               .onSubmit = [this](const std::string& t) { aplicarRenomear(t); }}));
    if (!m_erroModo.empty()) {
      barra->addChild(ui::label({.text = m_erroModo, .fontSize = e::tLegenda * s, .color = e::tinta2()}));
    }
    barra->addChild(ui::button({.text = "Cancelar", .fontSize = e::tLegenda * s,
                                .customPalette = norvald::paletas::botao(false), .paddingV = e::rColado * s,
                                .paddingH = e::rGrupo * s, .radius = 8 * s, .onClick = [this] { cancelarModo(); }}));
    barra->addChild(ui::button({.text = "Renomear", .fontSize = e::tLegenda * s,
                                .customPalette = norvald::paletas::botao(true), .paddingV = e::rColado * s, .paddingH = e::rGrupo * s,
                                .radius = 8 * s, .onClick = [this] { aplicarRenomear(m_textoModo); }}));
  } else {
    const std::string pergunta =
        m_modo == Modo::EsvaziarLixeira
            ? std::format("Apagar de vez {} {} da lixeira? Isso não pode ser desfeito.", m_total,
                          m_total == 1 ? "item" : "itens")
            : m_modo == Modo::Substituir
                ? m_rotuloModo + " Substituir apaga o que está lá."
                : "Apagar " + m_rotuloModo + " de vez? Isso não pode ser desfeito.";
    barra->addChild(ui::label({.text = pergunta, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 2,
                               .flexGrow = 1.0F}));
    barra->addChild(ui::button({.text = "Cancelar", .fontSize = e::tLegenda * s,
                                .customPalette = norvald::paletas::botao(true), .paddingV = e::rColado * s, .paddingH = e::rGrupo * s,
                                .radius = 8 * s, .onClick = [this] { cancelarModo(); }}));
    barra->addChild(ui::button({.text = m_modo == Modo::EsvaziarLixeira ? "Esvaziar"
                                        : m_modo == Modo::Substituir    ? "Substituir"
                                                                        : "Apagar de vez",
                                .fontSize = e::tLegenda * s, .customPalette = norvald::paletas::botao(false),
                                .paddingV = e::rColado * s, .paddingH = e::rGrupo * s, .radius = 8 * s,
                                .onClick = [this] { confirmarModo(); }}));
  }
  m_centro->addChild(std::move(barra));
}

void NorvaldArquivosJanela::refazerPrevia() {
  m_sujoPrevia = false;
  if (m_previa == nullptr) return;
  const float s = escala();
  m_previa->clearChildren();
  const bool mostra = m_comPrevia && m_previaCabe;
  m_previa->setVisible(mostra);
  m_previa->setParticipatesInLayout(mostra);
  if (!mostra) return;

  if (m_sel < 0 || m_sel >= static_cast<int>(m_itens.size())) {
    m_previa->addChild(ui::row({.height = 60 * s}));
    m_previa->addChild(ui::label({.text = "Selecione um arquivo para ver aqui.", .fontSize = e::tLegenda * s,
                                  .color = e::tinta3(), .maxLines = 3, .textAlign = TextAlign::Center}));
    // mover e mandar para a lixeira limpam a seleção: sem isto a frase deles nunca aparecia
    if (!m_aviso.empty()) {
      m_previa->addChild(ui::row({.height = 14 * s}));
      m_previa->addChild(ui::label({.text = m_aviso, .fontSize = e::tLegenda * s, .color = e::tinta2(),
                                    .maxLines = 4, .textAlign = TextAlign::Center}));
    }
    return;
  }
  if (m_sel.varios()) {
    const auto marcados = selecionados();
    std::uintmax_t soma = 0;
    std::size_t pastas = 0;
    for (const auto& i : marcados) {
      soma += i.pasta ? 0 : i.tamanho;
      pastas += i.pasta ? 1 : 0;
    }
    m_previa->addChild(ui::row({.height = 60 * s}));
    m_previa->addChild(ui::label({.text = itens(marcados.size()) + " selecionados", .fontSize = e::tSubtitulo * s,
                                  .fontWeight = FontWeight::SemiBold, .color = e::tinta(),
                                  .textAlign = TextAlign::Center}));
    m_previa->addChild(ui::row({.height = 4 * s}));
    m_previa->addChild(ui::label({.text = pastas == marcados.size() ? std::string("Só pastas")
                                          : pastas > 0 ? tamanhoLegivel(soma) + " fora das pastas"
                                                       : tamanhoLegivel(soma),
                                  .fontSize = e::tLegenda * s, .color = e::tinta3(), .textAlign = TextAlign::Center}));
    if (!m_escolha) {
      const auto acao = [&](std::string texto, bool forte, std::function<void()> f) {
        return ui::button({.text = std::move(texto), .fontSize = e::tCorpo * s,
                           .customPalette = norvald::paletas::botao(forte), .paddingV = e::rGrupo * s,
                           .paddingH = e::rBloco * s, .radius = 9 * s, .onClick = std::move(f)});
      };
      m_previa->addChild(ui::row({.height = 14 * s}));
      auto fila = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = e::rGrupo * s});
      if (m_pasta == kLixeira) {
        fila->addChild(acao("Restaurar", true, [this] { restaurarSelecao(); }));
        fila->addChild(acao("Apagar de vez", false, [this] { pedirApagarDeVez(); }));
      } else {
        fila->addChild(acao("Prateleira", true, [this] { guardarNaPrateleira(); }));
        fila->addChild(acao("Lixeira", false, [this] { moverParaLixeira(); }));
      }
      m_previa->addChild(std::move(fila));
    }
    if (!m_aviso.empty()) {
      m_previa->addChild(ui::row({.height = 8 * s}));
      m_previa->addChild(ui::label({.text = m_aviso, .fontSize = e::tLegenda * s, .color = e::tinta3(),
                                    .maxLines = 3, .textAlign = TextAlign::Center}));
    }
    return;
  }
  const Item& it = m_itens[static_cast<std::size_t>(m_sel)];

  // .a-prev .mini: o papel (creme, letra serifada) com o começo do texto; sem texto, a ficha grande
  if (!it.pasta && ehTexto(it.caminho) && it.tamanho > 0 && norvald::Miniaturas::tipoDe(it.caminho) == norvald::Miniaturas::Tipo::Nenhuma) {
    m_previa->addChild(ui::column({.align = FlexAlign::Stretch, .padding = e::rBloco * s, .fill = fixedColorSpec(e::rgb(0xf3efe2)),
                                   .radius = 6 * s, .clipChildren = true, .height = 160 * s},
                                  ui::label({.text = trecho(it.caminho), .fontSize = e::tLegenda * s,
                                             .fontFamily = "Liberation Serif",
                                             .color = fixedColorSpec(e::rgb(0x2c2a24)), .maxLines = 9})));
  } else {
    m_previa->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .height = 160 * s},
                               norvald::fichaComMiniatura(it.caminho, it.pasta, s, 2.2F, false,
                                                          m_surface->renderTarget().renderer(), [this, vivo = std::weak_ptr<bool>(m_vivo)] {
                                         if (auto v = vivo.lock(); v != nullptr && *v) sujar(false, false, true, true);
                                       })));
  }

  // .a-prev h4: 13 px, 600, margem 12 0 8
  m_previa->addChild(ui::row({.height = 12 * s}));
  m_previa->addChild(ui::label({.text = it.nome, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                                .color = e::tinta(), .maxLines = 3}));
  m_previa->addChild(ui::row({.height = 8 * s}));
  // .a-prev dl: rótulo em tinta3 à esquerda, valor à direita
  const auto campo = [&](std::string_view rotulo, std::string valor, ColorSpec cor) {
    m_previa->addChild(ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s},
                               ui::label({.text = std::string(rotulo), .fontSize = e::tLegenda * s, .color = e::tinta3()}),
                               ui::label({.text = std::move(valor), .fontSize = e::tLegenda * s, .color = cor, .maxLines = 1,
                                          .textAlign = TextAlign::End, .flexGrow = 1.0F})));
  };
  campo("Tipo", tipoDe(it.caminho, it.pasta), e::tinta());
  if (!it.pasta) {
    campo("Tamanho", tamanhoLegivel(it.tamanho), e::tinta());
  }
  campo("Alterado", dataLegivel(it.alterado), e::tinta());
  if (m_pasta == kLixeira && !it.origem.empty()) {
    campo("Veio de", it.origem.parent_path().string(), e::tinta());
  } else if (const Trabalho* t = trabalhoDe(it.caminho); t != nullptr) {
    campo("Trabalho", t->nome, e::tinta());
  }

  if (m_escolha) return; // no seletor quem decide é a barra de baixo
  // .acoes: margem 14, Abrir (principal) e Prateleira, lado a lado à esquerda
  m_previa->addChild(ui::row({.height = 14 * s}));
  const auto sec = [&](std::string texto, std::function<void()> acao) {
    return ui::button({.text = std::move(texto), .fontSize = e::tCorpo * s, .customPalette = norvald::paletas::botao(false),
                       .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = 9 * s, .onClick = std::move(acao)});
  };
  if (m_pasta == kLixeira) {
    auto acoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    acoes->addChild(ui::button({.text = "Restaurar", .fontSize = e::tCorpo * s,
                                .customPalette = norvald::paletas::botao(true), .paddingV = e::rGrupo * s,
                                .paddingH = e::rBloco * s, .radius = 9 * s, .onClick = [this] { restaurarSelecao(); }}));
    acoes->addChild(sec("Apagar de vez", [this] { pedirApagarDeVez(); }));
    m_previa->addChild(std::move(acoes));
  } else {
    auto acoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    acoes->addChild(ui::button({.text = it.pasta ? "Abrir pasta" : "Abrir", .fontSize = e::tCorpo * s,
                                .customPalette = norvald::paletas::botao(true), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s,
                                .radius = 9 * s, .onClick = [this] { ativar(m_sel); }}));
    if (!it.pasta) {
      acoes->addChild(sec("Prateleira", [this] { guardarNaPrateleira(); }));
    }
    m_previa->addChild(std::move(acoes));
    m_previa->addChild(ui::row({.height = 6 * s}));
    auto acoes2 = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    acoes2->addChild(sec("Renomear", [this] { iniciarRenomear(); }));
    acoes2->addChild(sec("Lixeira", [this] { moverParaLixeira(); }));
    m_previa->addChild(std::move(acoes2));
  }
  if (!m_aviso.empty()) {
    m_previa->addChild(ui::row({.height = 8 * s}));
    m_previa->addChild(ui::label({.text = m_aviso, .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  }
}

// ---------------------------------------------------------------- entrada

bool NorvaldArquivosJanela::onPointerEvent(const PointerEvent& event) {
  if (!aberta()) return false;
  if (m_menu != nullptr && m_menu->onPointerEvent(event)) return true;
  // 21/12 (teste dele): o menu não tem grab; clique em qualquer outro lugar fecha, como nos Ajustes
  if (m_menu != nullptr && m_menu->isOpen() && event.type == PointerEvent::Type::Button && event.pressed) {
    m_menu->close();
    const bool nestaJanela = event.surface != nullptr && event.surface == m_surface->wlSurface();
    if (!nestaJanela || event.button != BTN_RIGHT) return nestaJanela; // o clique que fechou não faz mais nada
  }
  const bool nesta = event.surface != nullptr && event.surface == m_surface->wlSurface();
  if (!nesta && !m_ponteiroDentro) return false;
  const auto x = static_cast<float>(event.sx);
  const auto y = static_cast<float>(event.sy);
  if (nesta && m_bordas.tratar(event, *m_surface, m_entrada, *m_wayland, escala())) {
    if (m_cena != nullptr && m_cena->paintDirty()) m_surface->requestRedraw();
    return true;
  }
  switch (event.type) {
  case PointerEvent::Type::Enter:
    m_ponteiroDentro = true;
    m_entrada.pointerEnter(x, y, event.serial);
    break;
  case PointerEvent::Type::Leave:
    m_ponteiroDentro = false;
    m_entrada.pointerLeave();
    break;
  case PointerEvent::Type::Motion:
    if (m_laco.pressionado) {
      if (!m_laco.ativo && std::hypot(x - m_laco.x0, y + m_rolagem.offset - m_laco.y0) > 5 * escala()) {
        m_laco.ativo = true;
        m_entrada.pointerMotion(-1, -1, event.serial); // o item debaixo do aperto não pode ficar aceso
      }
      if (m_laco.ativo) {
        moverLaco(x, y);
        break;
      }
    }
    m_entrada.pointerMotion(x, y, m_wayland->lastInputSerial());
    // arrastar: 6 px de folga para um clique trêmulo não virar arrasto
    if (m_arrasto.pressionado) {
      if (!m_arrasto.ativo && std::hypot(x - m_arrasto.x0, y - m_arrasto.y0) > 6 * escala()) {
        m_arrasto.ativo = true;
      }
      if (m_arrasto.ativo) moverFantasma(x, y);
    }
    break;
  case PointerEvent::Type::Button:
    m_entrada.pointerMotion(x, y, event.serial);
    // com a olhada aberta, arrastar a barra de rolagem não pode arrastar o arquivo que está por baixo
    if (event.button == BTN_LEFT && event.pressed && y >= m_alturaBarra && m_modo == Modo::Nenhum && !m_olhadaAberta) {
      const Alvo* a = alvoEm(x, y);
      const LayoutRect centro = m_rolagemCentro != nullptr ? m_rolagemCentro->contentViewportRect() : LayoutRect{};
      const bool noCentro =
          x >= centro.x && x < centro.x + centro.width && y >= centro.y && y < centro.y + centro.height;
      const bool noItem = a != nullptr && a->item >= 0;
      // na lista a linha ocupa a largura toda: da metade para a direita, sobre item não marcado, é laço (Finder)
      const bool ladoLivre = noItem && m_lista && !m_sel.contem(a->item) && x > centro.x + centro.width * 0.5F;
      if (noCentro && (!noItem || ladoLivre || m_escolha) && (!m_escolha || m_escolha->varios)) {
        const bool soma = (m_wayland->keyboardModifiers() & (KeyMod::Ctrl | KeyMod::Super | KeyMod::Shift)) != 0;
        m_laco = Laco{.pressionado = true, .somar = soma, .noVazio = !noItem, .x0 = x, .y0 = y + m_rolagem.offset,
                      .base = soma ? m_sel.marcados() : std::set<int>{}};
      } else if (noCentro && !noItem) {
        m_sel = -1;
        sujar(false, false, true, true);
      }
      // arrasta item do centro ou favorito; ramo da árvore e trabalho só vão para os Favoritos
      if (!m_escolha && !m_laco.pressionado && a != nullptr && !a->tituloFavoritos && !a->caminho.empty()) {
        m_arrasto = Arrasto{.pressionado = true, .x0 = x, .y0 = y, .origem = *a};
      }
    }
    if (event.button == BTN_LEFT && !event.pressed && m_laco.pressionado) {
      const bool ativo = m_laco.ativo;
      const bool limpar = !ativo && m_laco.noVazio && !m_laco.somar && m_sel.quantos() > 0;
      soltarLaco();
      if (limpar) {
        m_sel = -1;
        sujar(false, false, true, true);
      }
      if (ativo) {
        // solta fora de tudo: o item onde o laço começou não recebe clique
        m_entrada.pointerMotion(-1, -1, event.serial);
        m_entrada.pointerButton(-1, -1, event.button, event.pressed, event.serial, event.time, event.touch);
        m_entrada.pointerMotion(x, y, event.serial);
        break;
      }
    }
    if (event.button == BTN_LEFT && !event.pressed && m_arrasto.pressionado) {
      const bool ativo = m_arrasto.ativo;
      m_arrasto.pressionado = false;
      m_arrasto.ativo = false;
      if (ativo) {
        // o botão de origem perde o clique (soltou longe); o alvo não recebe clique porque não foi apertado nele
        m_entrada.pointerButton(x, y, event.button, event.pressed, event.serial, event.time, event.touch);
        soltarArrasto(x, y);
        break;
      }
    }
    if (event.button == BTN_RIGHT && event.pressed && y >= m_alturaBarra && m_centro != nullptr && !m_olhadaAberta) {
      // clique direito no vazio do centro: o menu da pasta (o dos itens vem do próprio botão)
      float cx = 0.0F;
      float cy = 0.0F;
      Node::absolutePosition(m_centro, cx, cy);
      const Alvo* a = alvoEm(x, y);
      if (a == nullptr && x >= cx && x < cx + m_centro->width() && y >= cy && y < cy + m_centro->height()) {
        abrirMenu(x, y, event.serial, -1, {}, -1);
        return true;
      }
    }
    // a barra de cima arrasta a janela onde não há botão
    if (event.pressed && event.button == BTN_LEFT && m_entrada.hoveredArea() == nullptr && y < m_alturaBarra) {
      m_bordas.pegarBarra(event, *m_surface);
      return true;
    }
    m_entrada.pointerButton(x, y, event.button, event.pressed, event.serial, event.time, event.touch);
    // botão "voltar" do mouse
    if (event.pressed && event.button == BTN_SIDE) voltar();
    if (event.pressed && event.button == BTN_EXTRA) avancar();
    break;
  case PointerEvent::Type::Axis:
    if (!m_lista && !m_olhadaAberta && event.axis == WL_POINTER_AXIS_VERTICAL_SCROLL &&
        (m_wayland->keyboardModifiers() & KeyMod::Ctrl) != 0) {
      // roda: um dente, um tamanho; dois dedos no trackpad: devagar, senão pula do menor ao maior
      m_rodaTamanho += static_cast<float>(event.axisValue);
      const float dente = event.axisSource == WL_POINTER_AXIS_SOURCE_FINGER ? 45.0F : 9.0F;
      if (std::abs(m_rodaTamanho) >= dente) {
        mudarTamanho(m_rodaTamanho < 0.0F ? 1 : -1);
        m_rodaTamanho = 0.0F;
      }
      break;
    }
    m_entrada.pointerAxis(x, y, event.axis, event.axisSource, event.axisValue, event.axisDiscrete,
                          event.axisValue120, event.axisLines);
    break;
  }
  if (m_cena != nullptr && (m_cena->paintDirty() || m_cena->layoutDirty())) {
    if (m_cena->layoutDirty()) {
      m_surface->requestLayout();
    } else {
      m_surface->requestRedraw();
    }
  }
  return true;
}

void NorvaldArquivosJanela::onKeyboardEvent(const KeyboardEvent& event) {
  if (!aberta()) return;
  if (ContextMenuPopup::dispatchKeyboardEvent(event)) return;
  const bool ctrl = (event.modifiers & KeyMod::Ctrl) != 0;
  const bool alt = (event.modifiers & KeyMod::Alt) != 0;
  const InputArea* foco = m_entrada.focusedArea();
  const bool digitando = foco != nullptr && foco->capturesAllKeys();

  const bool shift = (event.modifiers & KeyMod::Shift) != 0;

  // Esc fecha a barra de baixo (renomear ou confirmação); nenhuma tecla confirma o que é permanente
  if (event.pressed && m_modo != Modo::Nenhum && KeySymbol::isEscape(event.sym)) {
    cancelarModo();
    m_entrada.setFocus(nullptr);
    return;
  }
  if (event.pressed && !digitando && (m_modo == Modo::EsvaziarLixeira || m_modo == Modo::ApagarDeVez || m_modo == Modo::Substituir)) {
    return;
  }

  // seletor: Esc desiste (a olhada e a busca têm o Esc delas), Enter confirma ou entra na pasta marcada
  if (event.pressed && m_escolha && !m_olhadaAberta) {
    const bool noNome = m_campoSalvar != nullptr && foco == m_campoSalvar->inputArea();
    if (KeySymbol::isEscape(event.sym) && (!digitando || noNome)) {
      fechar();
      return;
    }
    if (KeySymbol::isEnter(event.sym) && !digitando) {
      if (!m_sel.varios() && m_sel >= 0 && m_itens[static_cast<std::size_t>(m_sel)].pasta) {
        ativar(m_sel);
      } else {
        concluirEscolha();
      }
      return;
    }
    const bool deMexer = event.sym == XKB_KEY_F2 || KeySymbol::isDelete(event.sym) ||
                         (ctrl && (KeySymbol::isBackspace(event.sym) || event.sym == XKB_KEY_x || event.sym == XKB_KEY_v || event.sym == XKB_KEY_z ||
                                   event.sym == XKB_KEY_c));
    if (deMexer && !digitando) return;
  }

  if (event.pressed && !digitando) {
    const auto sym = event.sym;
    bool tratou = true;
    if (m_olhadaAberta && (sym == XKB_KEY_space || KeySymbol::isEscape(sym))) {
      alternarOlhada();
    } else if (sym == XKB_KEY_space && !ctrl && !alt) {
      alternarOlhada();
    } else if (KeySymbol::isEnter(sym)) {
      iniciarRenomear(); // como no Finder; abrir é Ctrl+O (Cmd+O), duplo clique ou o botão Abrir
    } else if (sym == XKB_KEY_F2) {
      iniciarRenomear();
    } else if (KeySymbol::isDelete(sym) || (ctrl && KeySymbol::isBackspace(sym))) {
      moverParaLixeira(); // Cmd+Backspace do Mac chega aqui como Ctrl+Backspace
    } else if (ctrl && shift && (sym == XKB_KEY_n || sym == XKB_KEY_N)) {
      criarPasta(m_pasta); // Cmd+Shift+N, como no Finder
    } else if (ctrl && shift && (sym == XKB_KEY_period || sym == XKB_KEY_greater)) {
      alternarOcultos(); // Cmd+Shift+. (o keyd manda Ctrl+Shift+.)
    } else if (ctrl && (sym == XKB_KEY_o || sym == XKB_KEY_O)) {
      ativar(m_sel);
    } else if (KeySymbol::isBackspace(sym) || (alt && KeySymbol::isUp(sym))) {
      subir();
    } else if (alt && KeySymbol::isLeft(sym)) {
      voltar();
    } else if (alt && KeySymbol::isRight(sym)) {
      avancar();
    } else if (KeySymbol::isRight(sym) || KeySymbol::isLeft(sym) || KeySymbol::isDown(sym) || KeySymbol::isUp(sym)) {
      const int linha = m_lista ? 1 : m_colunas;
      const int passo = KeySymbol::isRight(sym) ? 1 : KeySymbol::isLeft(sym) ? -1 : KeySymbol::isDown(sym) ? linha : -linha;
      m_mostrarFoco = true;
      const int alvo = m_sel < 0 ? 0 : std::clamp(m_sel + passo, 0, std::max(0, static_cast<int>(m_itens.size()) - 1));
      if (shift && !m_itens.empty() && (!m_escolha || m_escolha->varios)) {
        m_sel.ate(alvo); // Shift+setas estende
        sujar(false, false, true, true);
      } else {
        selecionar(alvo);
      }
    } else if (ctrl && !shift && sym == XKB_KEY_z) {
      desfazer();
    } else if (ctrl && (sym == XKB_KEY_plus || sym == XKB_KEY_equal || sym == XKB_KEY_minus || sym == XKB_KEY_0)) {
      mudarTamanho(sym == XKB_KEY_0 ? 0 : sym == XKB_KEY_minus ? -1 : 1);
    } else if (ctrl && (sym == XKB_KEY_a || sym == XKB_KEY_A)) {
      if (!m_escolha || m_escolha->varios) m_sel.tudo(static_cast<int>(m_itens.size()));
      sujar(false, false, true, true);
    } else if (KeySymbol::isEscape(sym)) {
      m_sel = -1;
      sujar(false, false, true, true);
    } else if (ctrl && (sym == XKB_KEY_c || sym == XKB_KEY_C)) {
      copiarSelecao();
    } else if (ctrl && (sym == XKB_KEY_x || sym == XKB_KEY_X)) {
      recortarSelecao(); // Cmd+X (o keyd manda Ctrl+X)
    } else if (ctrl && (sym == XKB_KEY_v || sym == XKB_KEY_V)) {
      colarRecortados();
    } else if (ctrl && (sym == XKB_KEY_f || sym == XKB_KEY_F || sym == XKB_KEY_l || sym == XKB_KEY_L)) {
      if (m_campoBusca != nullptr) m_entrada.setFocus(m_campoBusca->inputArea());
    } else if (ctrl && (sym == XKB_KEY_w || sym == XKB_KEY_W)) {
      fechar();
      return;
    } else {
      tratou = false;
    }
    if (tratou) return;
  }
  // Esc dentro da busca limpa a busca e devolve o foco à pasta
  if (event.pressed && digitando && KeySymbol::isEscape(event.sym) && m_campoBusca != nullptr) {
    m_campoBusca->setValue("");
    m_busca.clear();
    filtrar();
    m_entrada.setFocus(nullptr);
    sujar(false, false, true, true);
    return;
  }
  m_entrada.keyEvent(event.sym, event.utf32, event.modifiers, event.pressed, event.preedit);
  if (m_cena != nullptr && (m_cena->paintDirty() || m_cena->layoutDirty())) {
    m_surface->requestLayout();
  }
}

// 22/12: Quick Look. Pedido dele: "quando aperto espaço não me dá a prévia maior na tela (como o Mac faz)".
// Imagem: o próprio arquivo; PDF: a 1ª página a 1600 px (pedida em segundo plano; a ficha até ficar pronta);
// markdown: desenhado, com rolagem; outro texto: o começo do arquivo. O resto mostra a ficha grande com nome e tamanho.
void NorvaldArquivosJanela::alternarOlhada() {
  if (!m_olhadaAberta && (m_sel < 0 || m_sel >= static_cast<int>(m_itens.size()))) return;
  m_olhadaAberta = !m_olhadaAberta;
  m_olhadaDe.clear(); // reabrir começa do topo
  m_sujoOlhada = true;
  m_surface->requestLayout();
}

namespace {
  std::string comecoDe(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::string s(4000, '\0');
    f.read(s.data(), static_cast<std::streamsize>(s.size()));
    s.resize(static_cast<std::size_t>(std::max<std::streamsize>(0, f.gcount())));
    while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back(); // não corta UTF-8
    return s;
  }
} // namespace

void NorvaldArquivosJanela::refazerOlhada(Renderer& renderer, float largura, float altura) {
  if (m_olhada != nullptr) {
    (void)m_cena->removeChild(m_olhada);
    m_olhada = nullptr;
    m_leitura = nullptr;
  }
  if (!m_olhadaAberta || m_sel < 0 || m_sel >= static_cast<int>(m_itens.size())) {
    m_olhadaAberta = false;
    m_surface->requestRedraw();
    return;
  }
  const float s = escala();
  const Item it = m_itens[static_cast<std::size_t>(m_sel)];
  if (it.caminho != m_olhadaDe) {
    m_olhadaDe = it.caminho;
    m_rolagemOlhada.offset = 0.0F;
  }
  auto fundo = ui::node({.width = largura, .height = altura});
  fundo->addChild(ui::box({.width = largura, .height = altura, .configure = [s](Box& b) {
                             b.setStyle(RoundedRectStyle{.fill = e::porModoCor(e::rgb(0x0a0f0c, 0.78F), e::rgb(0x0a0f0c, 0.45F)), .radius = Radii(12 * s)});
                           }}));
  const float cl = std::min(largura - 80 * s, 980 * s);
  const float ca = std::min(altura - 60 * s, 760 * s);
  const float cx = (largura - cl) / 2;
  const float cy = (altura - ca) / 2;
  fundo->addChild(ui::box({.width = cl, .height = ca, .configure = [s, cx, cy](Box& b) {
                             b.setPosition(cx, cy);
                             // opaco: o desfoque não alcança a própria janela, e a lateral vazava por trás do texto
                             b.setStyle(RoundedRectStyle{.fill = e::corVidro(1.0F),
                                                         .border = e::fioCor(0.12F, 0.14F), .radius = Radii(14 * s),
                                                         .borderWidth = 1.0F});
                           }}));
  // cliques e roda não atravessam para os arquivos de baixo (a barra da janela continua livre)
  fundo->addChild(ui::inputArea({.configure = [this, largura, altura](InputArea& a) {
    a.setPosition(0, m_alturaBarra);
    a.setSize(largura, altura - m_alturaBarra);
  }}));
  const float px = cx + e::rBloco * s;
  const float py = cy + 48 * s;
  const float pl = cl - 2 * e::rBloco * s;
  const float pa = ca - 48 * s - e::rBloco * s;
  // markdown é montado antes do cabeçalho: o cabeçalho diz se cortou
  std::unique_ptr<ScrollView> leitura;
  bool cortado = false;
  if (!it.pasta && norvald::MarkdownLeitura::ehMarkdown(it.caminho)) {
    const auto lido = norvald::MarkdownLeitura::de(it.caminho);
    const auto doc = nv::md::parse(lido.texto);
    leitura = ui::scrollView({.state = &m_rolagemOlhada, .contentScale = s, .scrollbarVisible = true,
                              .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F, .width = pl, .height = pa,
                              .configure = [px, py](ScrollView& v) { v.setPosition(px, py); }});
    leitura->setReserveScrollbarGutter(true);
    leitura->content()->setAlign(FlexAlign::Center);
    const float util = std::min(pl - leitura->scrollbarGutter() - 2 * e::rBloco * s, e::medidaLeitura * s);
    norvald::MarkdownDesenho desenho(renderer, s, it.caminho.parent_path(), [this, vivo = std::weak_ptr<bool>(m_vivo)] {
      if (auto v = vivo.lock(); v != nullptr && *v && m_surface != nullptr) m_surface->requestLayout();
    });
    leitura->content()->addChild(desenho.desenhar(doc, util));
    cortado = lido.cortado || doc.truncated || desenho.cortado();
    if (cortado) {
      leitura->content()->addChild(ui::label({.text = "A olhada para aqui. Abra o arquivo para ler o resto.",
                                              .fontSize = e::tLegenda * s, .color = e::lareira()}));
    }
    leitura->content()->setGap(e::rBloco * s);
  }
  // cabeçalho: nome e o que é
  std::error_code ec;
  std::string info = it.pasta ? std::string("Pasta") : tamanhoLegivel(fs::file_size(it.caminho, ec));
  if (cortado) info += " \xC2\xB7 só o começo";
  auto topo = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingH = e::rBloco * s, .width = cl, .height = 44 * s,
                       .configure = [cx, cy](Flex& f) { f.setPosition(cx, cy); }},
                      ui::label({.text = it.nome, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                                 .color = e::tinta(), .maxLines = 1}),
                      ui::label({.text = info, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
  topo->layout(renderer);
  fundo->addChild(std::move(topo));
  const auto tipo = norvald::Miniaturas::tipoDe(it.caminho);
  const auto pronta = tipo == norvald::Miniaturas::Tipo::Nenhuma
                          ? std::optional<fs::path>{}
                          : norvald::Miniaturas::pronta(it.caminho, norvald::Miniaturas::kLadoGrande);
  if (leitura != nullptr) {
    leitura->layout(renderer);
    m_leitura = leitura.get();
    fundo->addChild(std::move(leitura));
  } else if (pronta.has_value()) {
    fundo->addChild(ui::image({.fit = ImageFit::Contain, .radius = 6 * s, .width = pl, .height = pa,
                               .configure = [&renderer, c = pronta->string(), px, py](Image& img) {
                                 img.setPosition(px, py);
                                 img.setSourceFile(renderer, c);
                               }}));
  } else if (!it.pasta && ehTexto(it.caminho)) {
    auto txt = ui::label({.text = comecoDe(it.caminho), .fontSize = e::tCorpo * s, .color = e::tinta2(),
                          .maxWidth = pl, .maxLines = static_cast<int>(pa / (19 * s)),
                          .configure = [px, py](Label& l) { l.setPosition(px, py); }});
    fundo->addChild(std::move(txt));
  } else {
    if (tipo == norvald::Miniaturas::Tipo::Pdf) {
      norvald::Miniaturas::pedir(it.caminho, norvald::Miniaturas::kLadoGrande, [this] {
        if (m_olhadaAberta) {
          m_sujoOlhada = true;
          m_surface->requestLayout();
        }
      });
    }
    auto ficha = norvald::fichaDocumento(it.caminho, it.pasta, s, 3.0F);
    ficha->setPosition(cx + (cl - ficha->width()) / 2, cy + (ca - ficha->height()) / 2);
    fundo->addChild(std::move(ficha));
  }
  m_olhada = m_cena->addChild(std::move(fundo));
  m_surface->requestRedraw();
}

// ---- laço (22/12, pedido dele)
void NorvaldArquivosJanela::moverLaco(float x, float y) {
  if (m_cena == nullptr || m_rolagemCentro == nullptr) return;
  m_laco.x = x;
  m_laco.y = y;
  const float s = escala();
  const LayoutRect v = m_rolagemCentro->contentViewportRect();
  const float ancora = m_laco.y0 - m_rolagem.offset;
  const float esq = std::min(m_laco.x0, x);
  const float dir = std::max(m_laco.x0, x);
  const float topo = std::min(ancora, y);
  const float base = std::max(ancora, y);

  std::set<int> tocados;
  if (m_pista != nullptr) {
    float px = 0.0F;
    float py = 0.0F;
    Node::absolutePosition(m_pista, px, py);
    tocados = m_pista->grade().tocados(esq - px, topo - py, dir - px, base - py);
  }
  if (auto novo = m_laco.somar ? norvald::ArquivosSelecao::inverter(m_laco.base, tocados) : tocados;
      novo != m_sel.marcados()) {
    m_sel.marcar(std::move(novo));
    m_aviso.clear();
    sujar(false, false, true, true);
  }

  // o retângulo, sem sair do meio
  const float cx = std::clamp(esq, v.x, v.x + v.width);
  const float cy = std::clamp(topo, v.y, v.y + v.height);
  const float cl = std::clamp(dir, v.x, v.x + v.width) - cx;
  const float ca = std::clamp(base, v.y, v.y + v.height) - cy;
  if (m_lacoCaixa != nullptr) (void)m_cena->removeChild(m_lacoCaixa);
  m_lacoCaixa = m_cena->addChild(ui::box({.width = cl, .height = ca, .configure = [s, cx, cy](Box& b) {
                                            b.setPosition(cx, cy);
                                            b.setStyle(RoundedRectStyle{.fill = norvald::estilo::corDestaque(0.10F),
                                                                        .border = norvald::estilo::corDestaque(0.55F),
                                                                        .radius = Radii(4 * s), .borderWidth = 1.0F});
                                          }}));

  // além da borda, rola; quanto mais longe, mais rápido
  const float fora = y < v.y ? y - v.y : y > v.y + v.height ? y - (v.y + v.height) : 0.0F;
  if (fora == 0.0F) {
    m_lacoRola.stop();
  } else if (!m_lacoRola.active()) {
    m_lacoRola.startRepeating(std::chrono::milliseconds(30), [this] {
      if (!m_laco.ativo || m_rolagemCentro == nullptr) {
        m_lacoRola.stop();
        return;
      }
      const LayoutRect r = m_rolagemCentro->contentViewportRect();
      const float d = m_laco.y < r.y ? m_laco.y - r.y : std::max(0.0F, m_laco.y - (r.y + r.height));
      m_rolagemCentro->setScrollOffset(m_rolagemCentro->scrollOffset() + std::clamp(d * 0.4F, -26.0F, 26.0F) * escala());
      moverLaco(m_laco.x, m_laco.y);
    });
  }
  m_surface->requestLayout();
}

void NorvaldArquivosJanela::soltarLaco() {
  m_lacoRola.stop();
  m_laco = Laco{};
  if (m_lacoCaixa != nullptr && m_cena != nullptr) (void)m_cena->removeChild(m_lacoCaixa);
  m_lacoCaixa = nullptr;
  if (m_surface != nullptr) m_surface->requestLayout();
}

// ---- seletor do sistema (22/12)
void NorvaldArquivosJanela::montarEscolha(Flex& raiz, float s) {
  raiz.addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  auto barra = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s,
                        .paddingH = e::rBloco * s});
  const auto botao = [&](Button** out, std::string texto, bool forte, std::function<void()> acao) {
    return ui::button({.out = out, .text = std::move(texto), .fontSize = e::tCorpo * s,
                       .customPalette = norvald::paletas::botao(forte), .paddingV = e::rGrupo * s,
                       .paddingH = e::rBloco * s, .radius = 9 * s, .onClick = std::move(acao)});
  };
  if (m_escolha->tipo == norvald::PedidoEscolha::Tipo::Salvar) {
    barra->addChild(ui::label({.text = "Nome", .fontSize = e::tCorpo * s, .color = e::tinta3()}));
    barra->addChild(ui::input({.out = &m_campoSalvar, .value = m_escolha->nome, .fontSize = e::tCorpo * s,
                               .controlHeight = 32 * s, .flexGrow = 1.0F,
                               .onChange = [this](const std::string& t) {
                                 m_escolha->nome = t;
                                 if (m_modo == Modo::Substituir) cancelarModo(); // a pergunta era sobre o outro nome
                                 refazerEscolha();
                               },
                               .onSubmit = [this](const std::string&) { concluirEscolha(); }}));
    barra->addChild(ui::label({.out = &m_avisoEscolha, .text = "", .fontSize = e::tLegenda * s, .color = e::lareira(),
                               .maxLines = 1}));
  } else {
    barra->addChild(ui::label({.out = &m_avisoEscolha, .text = "", .fontSize = e::tLegenda * s, .color = e::tinta3(),
                               .maxLines = 1, .flexGrow = 1.0F}));
  }
  if (!m_escolha->filtros.empty() && m_escolha->filtro >= 0) {
    const std::string nome = m_escolha->filtros[static_cast<std::size_t>(m_escolha->filtro)].nome;
    if (m_escolha->filtros.size() > 1) {
      barra->addChild(botao(&m_botaoFiltro, nome, false, [this] { abrirFiltros(); }));
    } else {
      barra->addChild(ui::label({.text = nome, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
    }
  }
  barra->addChild(botao(nullptr, "Cancelar", false, [this] { fechar(); }));
  barra->addChild(botao(&m_botaoEscolher, m_escolha->verbo(), true, [this] { concluirEscolha(); }));
  raiz.addChild(std::move(barra));
  refazerEscolha();
}

// o botão acende só quando há o que entregar, e a frase à esquerda diz o quê
void NorvaldArquivosJanela::refazerEscolha() {
  if (!m_escolha || m_botaoEscolher == nullptr) return;
  using Tipo = norvald::PedidoEscolha::Tipo;
  const bool pastaReal = m_pasta != kRecentes && m_pasta != kLixeira;
  const auto marcados = selecionados();
  bool pode = false;
  std::string frase;
  if (m_escolha->tipo == Tipo::Salvar) {
    const std::string erro = m_escolha->nome.empty() ? "" : norvald::ArquivosRenomear::validar(m_escolha->nome);
    pode = pastaReal && !m_escolha->nome.empty() && erro.empty();
    frase = !pastaReal ? "Escolha uma pasta" : erro;
  } else if (m_escolha->escolhePasta()) {
    pode = pastaReal || !marcados.empty();
    const fs::path alvo = marcados.empty() ? m_pasta : marcados.front().caminho;
    frase = marcados.size() > 1 ? itens(marcados.size()) + " selecionados"
            : pode              ? "Pasta: " + (alvo == casa() ? std::string("Início") : alvo.filename().string())
                                : std::string("Escolha uma pasta");
  } else {
    const auto arquivos = std::ranges::count_if(marcados, [](const Item& i) { return !i.pasta; });
    pode = !marcados.empty() && (arquivos > 0 || marcados.size() == 1); // uma pasta só: o botão entra nela
    if (arquivos == 1) {
      frase = std::ranges::find_if(marcados, [](const Item& i) { return !i.pasta; })->nome;
    } else if (arquivos > 1) {
      frase = std::format("{} arquivos", arquivos);
    } else if (m_escolha->varios) {
      frase = "Arraste ou segure Ctrl para marcar vários";
    }
  }
  m_botaoEscolher->setEnabled(pode);
  if (m_avisoEscolha != nullptr) m_avisoEscolha->setText(frase);
}

void NorvaldArquivosJanela::concluirEscolha(bool substituir) {
  if (!m_escolha) return;
  using Tipo = norvald::PedidoEscolha::Tipo;
  const bool pastaReal = m_pasta != kRecentes && m_pasta != kLixeira;
  const auto recusar = [this](const std::string& motivo) {
    if (m_avisoEscolha != nullptr) m_avisoEscolha->setText(motivo);
    if (m_surface != nullptr) m_surface->requestLayout();
  };
  const auto marcados = selecionados();
  norvald::RespostaEscolha r{.ok = true, .filtro = m_escolha->filtro};
  fs::path pasta = m_pasta;
  std::error_code erro;

  if (m_escolha->tipo == Tipo::Abrir) {
    for (const auto& it : marcados) {
      if (!it.pasta) r.caminhos.push_back(it.caminho);
    }
    if (r.caminhos.empty()) {
      if (marcados.size() == 1) irPara(marcados.front().caminho);
      return;
    }
  } else if (m_escolha->tipo == Tipo::Pasta) {
    for (const auto& it : marcados) r.caminhos.push_back(it.caminho);
    if (r.caminhos.empty() && pastaReal) r.caminhos.push_back(m_pasta);
    if (r.caminhos.empty()) return;
  } else {
    if (m_escolha->tipo == Tipo::SalvarVarios && !marcados.empty()) pasta = marcados.front().caminho;
    if (!pastaReal && marcados.empty()) return recusar("Escolha uma pasta");
    if (access(pasta.c_str(), W_OK) != 0) return recusar("Sem permissão para gravar nesta pasta");
    std::vector<std::string> nomes = m_escolha->nomes;
    if (m_escolha->tipo == Tipo::Salvar) {
      if (m_escolha->nome.empty()) return;
      if (const auto motivo = norvald::ArquivosRenomear::validar(m_escolha->nome); !motivo.empty()) {
        return recusar(motivo);
      }
      nomes = {m_escolha->nome};
    }
    std::vector<std::string> ocupados;
    for (const auto& nome : nomes) {
      const fs::path alvo = pasta / nome;
      if (fs::is_directory(alvo, erro)) return recusar("Já existe uma pasta com o nome " + nome);
      if (fs::exists(fs::symlink_status(alvo, erro))) ocupados.push_back(nome);
      r.caminhos.push_back(alvo);
    }
    if (!ocupados.empty() && !substituir) {
      m_modo = Modo::Substituir;
      m_rotuloModo = ocupados.size() == 1 ? "\"" + ocupados.front() + "\" já existe aqui."
                                          : std::format("{} arquivos já existem aqui.", ocupados.size());
      sujar(false, false, true, false);
      return;
    }
  }
  if (pasta != kRecentes && pasta != kLixeira) ultimaEscolha() = pasta;
  responderEscolha(std::move(r));
  fechar();
}

void NorvaldArquivosJanela::responderEscolha(norvald::RespostaEscolha resposta) {
  if (!m_escolhaPronta) return;
  // quem responde larga esta janela em seguida: tira a função antes para não responder duas vezes
  const auto pronta = std::exchange(m_escolhaPronta, nullptr);
  pronta(resposta);
}

void NorvaldArquivosJanela::abrirFiltros() {
  if (!m_escolha || m_botaoFiltro == nullptr) return;
  std::vector<ContextMenuControlEntry> ent;
  for (std::size_t i = 0; i < m_escolha->filtros.size(); ++i) {
    ent.push_back({.id = kFiltro + static_cast<std::int32_t>(i), .label = m_escolha->filtros[i].nome,
                   .checkmark = true, .toggleState = std::cmp_equal(i, m_escolha->filtro) ? 1 : 0});
  }
  float x = 0.0F;
  float y = 0.0F;
  Node::absolutePosition(m_botaoFiltro, x, y);
  mostrarMenu(std::move(ent), x, y, m_wayland->lastInputSerial());
}
