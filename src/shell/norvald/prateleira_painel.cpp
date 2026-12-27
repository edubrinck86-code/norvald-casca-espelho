#include "shell/norvald/prateleira_painel.h"

#include "core/deferred_call.h"
#include "net/url_open.h"
#include "shell/dialogs/file_dialog.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/panel/panel_manager.h"
#include "shell/wayland/clipboard_service.h"
#include "ui/builders.h"
#include "ui/controls/scroll_view.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"

#include <algorithm>
#include <chrono>

namespace e = norvald::estilo;
namespace r = norvald::relevo;
namespace fs = std::filesystem;

namespace norvald {

  namespace {
    constexpr std::size_t kRecentes = 6;
    constexpr std::size_t kCopias = 3;
    constexpr std::chrono::milliseconds kFolga{450}; // não fechar num tremor do mouse

    std::unique_ptr<Label> titulo(std::string texto, float s) {
      return ui::label({
          .text = std::move(texto),
          .fontSize = 19.0F * s,
          .fontWeight = FontWeight::Normal,
          .fontFamily = std::string(e::kLetraTitulo),
          .color = e::tinta(),
          .maxLines = 1,
          .flexGrow = 1.0F,
      });
    }

    std::unique_ptr<Flex> secao(std::string nome, float s, std::unique_ptr<Button> botao = nullptr) {
      auto f = ui::row(
          {.align = FlexAlign::Center, .paddingH = 4.0F * s, .minHeight = 30.0F * s},
          ui::label({
              .text = std::move(nome),
              .fontSize = 13.0F * s,
              .fontWeight = FontWeight::Medium,
              .color = e::tintaCalma(),
              .maxLines = 1,
              .flexGrow = 1.0F,
          })
      );
      if (botao != nullptr) {
        f->addChild(std::move(botao));
      }
      return f;
    }

    std::unique_ptr<Button> pequeno(std::string texto, float s, std::function<void()> acao) {
      return ui::button({
          .text = std::move(texto),
          .fontSize = 12.5F * s,
          .minHeight = 26.0F * s,
          .paddingV = 0.0F,
          .paddingH = 12.0F * s,
          .radius = 13.0F * s,
          .onClick = std::move(acao),
      });
    }

    // a ficha do arquivo: a peça em relevo com o tipo escrito, ou um ícone
    std::unique_ptr<Flex> ficha(const std::string& tipo, const char* glifo, float s) {
      auto f = ui::row({
          .align = FlexAlign::Center,
          .justify = FlexJustify::Center,
          .minWidth = 34.0F * s,
          .minHeight = 36.0F * s,
          .width = 34.0F * s,
          .height = 36.0F * s,
      });
      if (glifo != nullptr) {
        f->addChild(ui::glyph({.glyph = glifo, .glyphSize = 16.0F * s, .color = e::tintaCalma()}));
      } else {
        f->addChild(ui::label({
            .text = tipo,
            .fontSize = 9.5F * s,
            .fontWeight = FontWeight::SemiBold,
            .color = e::tintaCalma(),
            .maxLines = 1,
        }));
      }
      r::tecla(*f, 7.0F * s, 0.6F);
      return f;
    }

    std::unique_ptr<Flex> textos(const std::string& nome, const std::string& detalhe, float s) {
      return ui::column(
          {.align = FlexAlign::Stretch, .gap = 1.0F * s, .width = 0.0F, .flexGrow = 1.0F},
          ui::label({
              .text = nome,
              .fontSize = 13.5F * s,
              .color = e::tinta(),
              .maxLines = 1,
              .ellipsize = TextEllipsize::Middle,
          }),
          ui::label({.text = detalhe, .fontSize = 12.0F * s, .color = e::tintaCalma(), .maxLines = 1})
      );
    }

    std::unique_ptr<Button> linha(bool escolhida, float s, std::function<void()> aoClicar) {
      return ui::button({
          .contentAlign = ButtonContentAlign::Start,
          .variant = ButtonVariant::Ghost,
          .minHeight = 46.0F * s,
          .paddingV = 4.0F * s,
          .paddingH = 8.0F * s,
          .gap = 11.0F * s,
          .radius = 14.0F * s,
          .onClick = std::move(aoClicar),
          .configure = [escolhida](Button& b) { b.setSelected(escolhida); },
      });
    }

    // o que foi copiado, numa linha só; vazio se não serve para a lista
    std::string umaLinha(const ClipboardEntry& x) {
      if (x.textPreview.starts_with("file://")) {
        return {};
      }
      std::string t = x.textPreview;
      std::ranges::replace_if(t, [](char c) { return c == '\n' || c == '\r' || c == '\t'; }, ' ');
      const auto comeco = t.find_first_not_of(' ');
      return comeco == std::string::npos ? std::string{} : t.substr(comeco);
    }

    void fechar() { PanelManager::instance().closePanelById(Prateleira::kPainel); }
  } // namespace

  Prateleira::Prateleira(const ControlCenterServices& servicos)
      : m_svc(servicos), m_downloads(pastaDaConta("XDG_DOWNLOAD_DIR", "Downloads")),
        m_imagens(pastaDaConta("XDG_PICTURES_DIR", "Pictures")) {}

  void Prateleira::create() {
    const r::Escopo relevo;
    const float s = contentScale();
    auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .paddingV = kSombra * s});
    raiz->setPadding(kSombra * s, kSombra * s, kSombra * s, 0.0F);
    auto corpo = ui::column({.out = &m_corpo, .align = FlexAlign::Stretch, .padding = 10.0F * s, .flexGrow = 1.0F});
    corpo->setFill(r::bandeja());
    corpo->setBorder(e::aro(), Style::borderWidth);
    corpo->setRadius(26.0F * s);
    corpo->setBackgroundFinish([](RoundedRectStyle& st) { r::subir(st); });
    auto pedra = ui::column({
        .out = &m_pedra,
        .align = FlexAlign::Stretch,
        .gap = 6.0F * s,
        .paddingV = 12.0F * s,
        .paddingH = 14.0F * s,
        .flexGrow = 1.0F,
    });
    r::pedra(*pedra, 20.0F * s);
    corpo->addChild(std::move(pedra));
    raiz->addChild(std::move(corpo));
    setRoot(std::move(raiz));
    m_sujo = true;
  }

  void Prateleira::onOpen(std::string_view /*contexto*/) {
    m_aviso.clear();
    m_escolhido.clear();
    m_guardados = PrateleiraLista::ler();
    m_recentes.clear();
    m_sujo = true;
    olhar();
    m_vigia.startRepeating(std::chrono::seconds(1), [this] { olhar(); });
  }

  void Prateleira::onClose() {
    m_fecha.stop();
    m_vigia.stop();
    m_raiz = m_corpo = m_pedra = nullptr;
    m_rolagem = nullptr;
    clearReleasedRoot();
  }

  void Prateleira::onPonteiro(bool dentro) {
    if (dentro) {
      m_fecha.stop();
    } else {
      m_fecha.start(kFolga, [] { fechar(); });
    }
  }

  void Prateleira::olhar() {
    auto novos = itensRecentes(m_downloads, m_imagens, kRecentes);
    const std::uint64_t copias = m_svc.clipboard != nullptr ? m_svc.clipboard->changeSerial() : 0;
    if (novos != m_recentes || copias != m_copiasVistas) {
      m_recentes = std::move(novos);
      m_copiasVistas = copias;
      redesenhar();
    }
  }

  void Prateleira::redesenhar() {
    m_sujo = true;
    PanelManager::instance().refreshPanel(kPainel);
  }

  void Prateleira::avisar(std::string frase) {
    m_aviso = std::move(frase);
    redesenhar();
  }

  void Prateleira::levar(const std::string& caminho) {
    FileDialogOptions opcoes;
    opcoes.mode = FileDialogMode::SelectFolder;
    opcoes.title = "Guardar em…";
    opcoes.startDirectory = m_downloads.parent_path();
    const std::weak_ptr<void> vivo = m_vivo;
    (void)FileDialog::open(std::move(opcoes), [this, vivo, caminho](std::optional<fs::path> pasta) {
      if (vivo.expired() || !pasta.has_value()) {
        return;
      }
      const fs::path destino = *pasta / fs::path(caminho).filename();
      std::error_code erro;
      if (fs::exists(destino, erro)) { // nunca por cima do que já está lá
        avisar("Já existe um arquivo com esse nome lá.");
        return;
      }
      fs::rename(caminho, destino, erro);
      if (erro) { // outro disco: copia e só então tira o original
        erro.clear();
        fs::copy_file(caminho, destino, erro);
        if (!erro) {
          fs::remove(caminho, erro);
        }
      }
      if (erro) {
        avisar("Não consegui guardar: " + erro.message());
        return;
      }
      if (std::ranges::contains(m_guardados, caminho)) { // Guardados aponta para o lugar novo
        std::ranges::replace(m_guardados, caminho, destino.string());
        PrateleiraLista::gravar(m_guardados);
      }
      m_escolhido.clear();
      avisar("Guardado em " + pasta->filename().string() + ".");
    });
  }

  std::unique_ptr<Flex> Prateleira::acoes(const std::string& caminho) {
    const float s = contentScale();
    const auto tecla = [s](const char* glifo, std::string nome, std::function<void()> acao) {
      return ui::button({
          .text = std::move(nome),
          .glyph = glifo,
          .fontSize = 12.5F * s,
          .glyphSize = 15.0F * s,
          .contentAlign = ButtonContentAlign::Start,
          .minHeight = 34.0F * s,
          .paddingV = 0.0F,
          .paddingH = 12.0F * s,
          .gap = 8.0F * s,
          .radius = 14.0F * s,
          .width = 1.0F, // as duas do mesmo tamanho: quem reparte a sobra é o flexGrow
          .flexGrow = 1.0F,
          .onClick = [acao = std::move(acao)] { DeferredCall::callLater(acao); },
      });
    };
    return ui::column(
        {.align = FlexAlign::Stretch, .gap = 9.0F * s, .paddingV = 6.0F * s, .paddingH = 4.0F * s},
        ui::row(
            {.align = FlexAlign::Stretch, .gap = 9.0F * s},
            tecla("external-link", "Abrir", [caminho] {
              (void)net::openFile(caminho);
              fechar();
            }),
            tecla("folder", "Ver na pasta", [caminho] {
              (void)net::revealFile(caminho);
              fechar();
            })
        ),
        ui::row(
            {.align = FlexAlign::Stretch, .gap = 9.0F * s},
            tecla("copy", "Copiar", [this, caminho] {
              if (m_svc.clipboard != nullptr) {
                (void)m_svc.clipboard->copyText(enderecoDoArquivo(caminho) + "\r\n", "text/uri-list");
                avisar("Copiado. Cole em qualquer app.");
              }
            }),
            tecla("folder-symlink", "Guardar em…", [this, caminho] { levar(caminho); })
        )
    );
  }

  void Prateleira::porArquivo(
      Flex& lista, const std::string& caminho, const std::string& nome, const std::string& detalhe
  ) {
    const float s = contentScale();
    const bool escolhido = caminho == m_escolhido;
    const bool guardado = std::ranges::contains(m_guardados, caminho);
    auto b = linha(escolhido, s, [this, caminho, escolhido] {
      m_escolhido = escolhido ? std::string{} : caminho;
      redesenhar();
    });
    b->setTooltip(nome);
    b->addChild(ficha(tipoDoArquivo(nome), nullptr, s));
    b->addChild(textos(nome, detalhe, s));
    b->addChild(ui::button({
        .glyph = guardado ? "pin-filled" : "pin",
        .glyphSize = 15.0F * s,
        .variant = ButtonVariant::Ghost,
        .tooltip = guardado ? "Tirar de Guardados" : "Guardar aqui",
        .minWidth = 26.0F * s,
        .minHeight = 26.0F * s,
        .padding = 0.0F,
        .radius = 13.0F * s,
        .onClick =
            [this, caminho, guardado] {
              if (guardado) {
                PrateleiraLista::tirar(caminho);
              } else {
                (void)PrateleiraLista::guardar(caminho);
              }
              m_guardados = PrateleiraLista::ler();
              redesenhar();
            },
    }));
    lista.addChild(std::move(b));
    if (escolhido && !m_mostrouAcoes) {
      m_mostrouAcoes = true;
      lista.addChild(acoes(caminho));
    }
  }

  void Prateleira::porCopiados(Flex& lista) {
    if (m_svc.clipboard == nullptr) {
      return;
    }
    const float s = contentScale();
    // a lista inteira, com imagens, fixados e limpeza, é o painel deles
    lista.addChild(secao("Copiados", s, pequeno("Ver todos", s, [] {
      DeferredCall::callLater([] { PanelManager::instance().openPanel("clipboard"); });
    })));
    const auto agora = std::chrono::system_clock::now();
    std::size_t quantos = 0;
    const auto& historico = m_svc.clipboard->history();
    for (std::size_t i = 0; i < historico.size() && quantos < kCopias; ++i) {
      const auto& x = historico[i];
      const std::string texto = x.isImage() ? "Imagem" : umaLinha(x);
      if (texto.empty()) {
        continue;
      }
      ++quantos;
      const bool elo = texto.starts_with("https://") || texto.starts_with("http://");
      auto b = linha(false, s, [this, id = x.storageId, quando = x.timestamp] {
        const auto& h = m_svc.clipboard->history();
        for (std::size_t k = 0; k < h.size(); ++k) { // a ordem muda enquanto a gaveta está aberta
          if (h[k].storageId == id && h[k].timestamp == quando) {
            const bool foi = m_svc.clipboard->ensureEntryLoaded(k) && m_svc.clipboard->copyEntry(h[k]);
            avisar(foi ? "Copiado. Cole em qualquer app." : "Não consegui copiar de novo.");
            return;
          }
        }
      });
      b->setTooltip("Copiar de novo");
      b->addChild(ficha({}, x.isImage() ? "photo" : elo ? "link" : "align-left", s));
      b->addChild(textos(texto, haQuanto(x.capturedAt, agora), s));
      lista.addChild(std::move(b));
    }
    if (quantos == 0) {
      lista.addChild(ui::label(
          {.text = "O que você copiar aparece aqui.", .fontSize = 13.0F * s, .color = e::tintaCalma(), .maxLines = 2}
      ));
    }
  }

  void Prateleira::refazer() {
    m_sujo = false;
    if (m_pedra == nullptr) {
      return;
    }
    const r::Escopo relevo;
    const float s = contentScale();
    const float onde = m_rolagem != nullptr ? m_rolagem->scrollOffset() : 0.0F;
    m_rolagem = nullptr;
    while (!m_pedra->children().empty()) {
      (void)m_pedra->removeChild(m_pedra->children().back().get());
    }
    m_pedra->addChild(ui::row(
        {.align = FlexAlign::Center, .paddingH = 4.0F * s, .minHeight = 30.0F * s}, titulo("Downloads", s),
        pequeno("Abrir a pasta", s, [pasta = m_downloads] {
          DeferredCall::callLater([pasta] {
            (void)net::openFile(pasta);
            fechar();
          });
        })
    ));
    m_pedra->addChild(ui::scrollView({
        .out = &m_rolagem,
        .contentScale = s,
        .scrollbarVisible = false,
        .viewportPaddingH = 0.0F,
        .viewportPaddingV = 0.0F,
        .fillWidth = true,
        .height = 0.0F,
        .flexGrow = 1.0F,
        .configure = [](ScrollView& v) { v.clearFill(); v.clearBorder(); },
    }));
    Flex& lista = *m_rolagem->content();
    lista.setAlign(FlexAlign::Stretch);
    lista.setGap(3.0F * s);
    m_mostrouAcoes = false;
    const auto agora = std::chrono::system_clock::now();
    for (const auto& x : m_recentes) {
      if (x.baixando) {
        auto f = ui::row(
            {.align = FlexAlign::Center, .gap = 11.0F * s, .paddingH = 8.0F * s, .minHeight = 46.0F * s},
            ficha({}, "download", s), textos(x.nome, "Baixando, " + tamanhoCurto(x.tamanho) + " até agora", s)
        );
        lista.addChild(std::move(f));
        continue;
      }
      const std::string quando = haQuanto(x.quando, agora);
      porArquivo(lista, x.caminho.string(), x.nome, x.captura ? "Captura, " + quando : quando);
    }
    if (m_recentes.empty()) {
      lista.addChild(ui::label(
          {.text = "Nada baixado ainda.", .fontSize = 13.0F * s, .color = e::tintaCalma(), .maxLines = 1}
      ));
    }
    if (!m_guardados.empty()) {
      lista.addChild(secao("Guardados", s));
      std::error_code erro;
      for (const auto& c : m_guardados) {
        porArquivo(
            lista, c, fs::path(c).filename().string(),
            fs::exists(c, erro) ? "Fica até você tirar" : "Não está mais neste lugar"
        );
      }
    }
    porCopiados(lista);
    if (!m_aviso.empty()) {
      m_pedra->addChild(ui::label({.text = m_aviso, .fontSize = 12.5F * s, .color = e::tintaCalma(), .maxLines = 2}));
    }
    m_rolagem->setScrollOffset(onde);
  }

  void Prateleira::doLayout(Renderer& renderer, float largura, float altura) {
    if (m_raiz == nullptr) {
      return;
    }
    m_raiz->setSize(largura, altura);
    m_raiz->layout(renderer);
  }

  void Prateleira::doUpdate(Renderer& /*renderer*/) {
    if (m_raiz != nullptr && m_sujo) {
      refazer();
    }
  }

} // namespace norvald
