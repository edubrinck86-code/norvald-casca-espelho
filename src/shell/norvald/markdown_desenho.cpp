#include "shell/norvald/markdown_desenho.h"

#include "render/core/color.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/flex.h"
#include "ui/controls/glyph.h"
#include "ui/controls/image.h"
#include "ui/controls/label.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace e = norvald::estilo;
namespace fs = std::filesystem;

namespace norvald {

  namespace {
    constexpr int kLinhasPorTexto = 500;
    constexpr std::size_t kMaxCodigo = 6000; // bytes de um bloco de código desenhados

    std::unique_ptr<Flex> coluna(float largura, float vao) {
      return ui::column({.align = FlexAlign::Start, .gap = vao, .minWidth = largura, .maxWidth = largura});
    }
  } // namespace

  MarkdownDesenho::MarkdownDesenho(Renderer& renderer, float escala, fs::path pasta, std::function<void()> aoCarregar)
      : m_renderer(renderer), m_s(escala), m_pasta(std::move(pasta)), m_aoCarregar(std::move(aoCarregar)) {
    const auto hex = [](const ColorSpec& c) { return formatRgbHex(resolveColorSpec(c)); };
    m_trechos = MarkdownTrechos{.destaque = hex(e::cobre()), .grifo = hex(e::lareira()), .codigo = hex(e::tinta()),
                                .mono = e::fonteMono};
  }

  std::unique_ptr<Flex> MarkdownDesenho::desenhar(const nv::md::Document& doc, float largura) {
    m_pecas = 0;
    m_imagens = 0;
    m_cortado = false;
    auto raiz = coluna(largura, e::rBloco * m_s);
    filhos(*raiz, doc.root, largura, e::rBloco * m_s);
    return raiz;
  }

  bool MarkdownDesenho::cabe() {
    if (m_pecas < kMaxPecas) return true;
    m_cortado = true;
    return false;
  }

  std::unique_ptr<Label> MarkdownDesenho::texto(const std::string& marcacao, float tamanho, const ColorSpec& cor,
                                                float largura) {
    ++m_pecas;
    return ui::label({.text = marcacao, .fontSize = tamanho * m_s, .fontFamily = std::string(e::fonteCorpo),
                      .color = cor, .maxWidth = largura, .maxLines = kLinhasPorTexto,
                      .configure = [](Label& l) { l.setUseMarkup(true); }});
  }

  void MarkdownDesenho::filhos(Flex& pai, const nv::md::Block& b, float largura, float vao) {
    pai.setGap(vao);
    for (const auto& f : b.children) {
      if (!cabe()) return;
      bloco(pai, f, largura);
    }
  }

  void MarkdownDesenho::bloco(Flex& pai, const nv::md::Block& b, float largura) {
    using nv::md::BlockType;
    switch (b.type) {
    case BlockType::Heading: titulo(pai, b, largura); break;
    case BlockType::Paragraph:
      pai.addChild(texto(m_trechos.marcacao(b.runs), e::tCorpo, e::tinta(), largura));
      break;
    case BlockType::BulletList:
    case BlockType::OrderedList: lista(pai, b, largura); break;
    case BlockType::Quote: citacao(pai, b, largura); break;
    case BlockType::Callout:
    case BlockType::Details: aviso(pai, b, largura); break;
    case BlockType::CodeBlock: codigo(pai, b.literal, largura); break;
    case BlockType::MathBlock: codigo(pai, nv::md::math_to_text(b.literal), largura); break;
    case BlockType::Table: tabela(pai, b, largura); break;
    case BlockType::Image: imagem(pai, b, largura); break;
    case BlockType::Rule:
      ++m_pecas;
      pai.addChild(ui::box({.fill = e::linhaForte(), .width = largura, .height = 1.0F}));
      break;
    case BlockType::FootnoteList: {
      pai.addChild(ui::box({.fill = e::linha(), .width = largura, .height = 1.0F}));
      for (const auto& nota : b.children) {
        if (!cabe()) return;
        pai.addChild(texto(MarkdownTrechos::escapar(nota.info) + ". " + m_trechos.marcacao(nota.runs), e::tLegenda,
                           e::tinta2(), largura));
      }
      break;
    }
    default: {
      for (const auto& f : b.children) {
        if (!cabe()) return;
        bloco(pai, f, largura);
      }
      break;
    }
    }
  }

  void MarkdownDesenho::titulo(Flex& pai, const nv::md::Block& b, float largura) {
    const float tamanho = b.level <= 1 ? e::tDisplay : b.level == 2 ? e::tTitulo : b.level == 3 ? e::tSubtitulo
                                                                                                  : e::tCorpo;
    auto rotulo = texto(m_trechos.marcacao(b.runs), tamanho, e::tinta(), largura);
    if (b.level <= 1) {
      rotulo->setFontFamily(e::fonteSerifa); // Caslon só no título do documento
    } else {
      rotulo->setFontWeight(FontWeight::SemiBold);
    }
    pai.addChild(std::move(rotulo));
  }

  void MarkdownDesenho::lista(Flex& pai, const nv::md::Block& b, float largura) {
    auto col = coluna(largura, e::rColado * m_s);
    const float marca = e::rCartao * m_s;
    const float resto = std::max(marca, largura - marca - e::rGrupo * m_s);
    int numero = b.level;
    for (const auto& item : b.children) {
      if (!cabe()) break;
      auto linha = ui::row({.align = FlexAlign::Start, .gap = e::rGrupo * m_s});
      auto lado = ui::row({.justify = FlexJustify::End, .minWidth = marca, .maxWidth = marca});
      if (item.task != nv::md::Task::None) {
        const bool feita = item.task == nv::md::Task::Done;
        lado->addChild(ui::glyph({.glyph = feita ? "square-check" : "square", .glyphSize = e::iTexto * m_s,
                                  .color = feita ? e::cobre() : e::tinta2()}));
      } else {
        const bool ordenada = b.type == nv::md::BlockType::OrderedList;
        lado->addChild(texto(ordenada ? std::to_string(numero) + "." : "\xE2\x80\xA2", e::tCorpo, e::tinta2(), marca));
      }
      ++numero;
      auto corpo = coluna(resto, e::rColado * m_s);
      filhos(*corpo, item, resto, e::rColado * m_s);
      linha->addChild(std::move(lado));
      linha->addChild(std::move(corpo));
      col->addChild(std::move(linha));
    }
    pai.addChild(std::move(col));
  }

  void MarkdownDesenho::citacao(Flex& pai, const nv::md::Block& b, float largura) {
    const float barra = 2.0F; // fio, fora da régua
    const float resto = largura - barra - e::rBloco * m_s;
    auto linha = ui::row({.align = FlexAlign::Stretch, .gap = e::rBloco * m_s});
    linha->addChild(ui::box({.fill = e::cobre(), .width = barra}));
    auto corpo = coluna(resto, e::rGrupo * m_s);
    filhos(*corpo, b, resto, e::rGrupo * m_s);
    linha->addChild(std::move(corpo));
    pai.addChild(std::move(linha));
  }

  void MarkdownDesenho::aviso(Flex& pai, const nv::md::Block& b, float largura) {
    using nv::md::Callout;
    const ColorSpec cor = b.callout == Callout::Dica     ? e::sucesso()
                          : b.callout == Callout::Aviso  ? e::lareira()
                          : b.callout == Callout::Perigo ? e::erro()
                                                         : e::cobre();
    const float resto = largura - 2 * e::rBloco * m_s;
    auto cartao = ui::column({.align = FlexAlign::Start, .gap = e::rGrupo * m_s, .padding = e::rBloco * m_s,
                              .fill = e::cartao(), .radius = e::raioControle * m_s, .border = cor,
                              .minWidth = largura, .maxWidth = largura});
    auto nome = texto(m_trechos.marcacao(b.runs), e::tCorpo, cor, resto);
    nome->setFontWeight(FontWeight::SemiBold);
    cartao->addChild(std::move(nome));
    for (const auto& f : b.children) {
      if (!cabe()) break;
      bloco(*cartao, f, resto);
    }
    pai.addChild(std::move(cartao));
  }

  void MarkdownDesenho::codigo(Flex& pai, const std::string& literal, float largura) {
    std::string corpo = literal.substr(0, kMaxCodigo);
    if (literal.size() > kMaxCodigo) {
      m_cortado = true;
      while (!corpo.empty() && (static_cast<unsigned char>(corpo.back()) & 0x80) != 0) corpo.pop_back();
    }
    while (!corpo.empty() && corpo.back() == '\n') corpo.pop_back();
    ++m_pecas;
    auto caixa = ui::column({.align = FlexAlign::Start, .padding = e::rBloco * m_s, .fill = e::cartao(),
                             .radius = e::raioControle * m_s, .minWidth = largura, .maxWidth = largura});
    caixa->addChild(ui::label({.text = corpo, .fontSize = e::tCorpo * m_s, .fontFamily = std::string(e::fonteMono),
                               .color = e::tinta(), .maxWidth = largura - 2 * e::rBloco * m_s,
                               .maxLines = kLinhasPorTexto}));
    pai.addChild(std::move(caixa));
  }

  void MarkdownDesenho::tabela(Flex& pai, const nv::md::Block& b, float largura) {
    // largura de cada coluna proporcional ao maior texto dela, com piso e teto
    std::vector<float> pesos;
    for (const auto& linha : b.children) {
      if (pesos.size() < linha.children.size()) pesos.resize(linha.children.size(), 4.0F);
      for (std::size_t i = 0; i < linha.children.size(); ++i) {
        const auto letras = static_cast<float>(nv::md::plain_text(linha.children[i].runs).size());
        pesos[i] = std::max(pesos[i], std::min(letras, 40.0F));
      }
    }
    if (pesos.empty()) return;
    float soma = 0.0F;
    for (const float p : pesos) soma += p;
    const float respiro = e::rGrupo * m_s;
    const float util = largura - 2.0F; // a borda
    auto quadro = ui::column({.align = FlexAlign::Start, .padding = 1.0F, .radius = e::raioControle * m_s,
                              .border = e::linhaForte(), .minWidth = largura, .maxWidth = largura});
    bool primeira = true;
    for (const auto& linha : b.children) {
      if (!cabe()) break;
      if (!primeira) quadro->addChild(ui::box({.fill = e::linha(), .width = util, .height = 1.0F}));
      primeira = false;
      const bool cabecalho = !linha.children.empty() && linha.children.front().header;
      auto fila = ui::row({.align = FlexAlign::Start});
      if (cabecalho) fila->setFill(e::cartao());
      for (std::size_t i = 0; i < linha.children.size(); ++i) {
        const auto& cel = linha.children[i];
        const float w = util * pesos[i] / soma;
        const auto alinha = cel.align == nv::md::Align::Right    ? FlexAlign::End
                            : cel.align == nv::md::Align::Center ? FlexAlign::Center
                                                                 : FlexAlign::Start;
        auto caixa = ui::column({.align = alinha, .padding = respiro, .minWidth = w, .maxWidth = w});
        auto rotulo = texto(m_trechos.marcacao(cel.runs), e::tCorpo, e::tinta(), std::max(1.0F, w - 2 * respiro));
        if (cabecalho) rotulo->setFontWeight(FontWeight::SemiBold);
        caixa->addChild(std::move(rotulo));
        fila->addChild(std::move(caixa));
      }
      quadro->addChild(std::move(fila));
    }
    pai.addChild(std::move(quadro));
  }

  void MarkdownDesenho::imagem(Flex& pai, const nv::md::Block& b, float largura) {
    // só imagem local e pequena: nada de rede, e um arquivo enorme não pode travar a olhada
    constexpr std::uintmax_t kMaxBytes = 8 * 1024 * 1024;
    std::error_code ec;
    fs::path p = b.info;
    if (!p.empty() && b.info.find("://") == std::string::npos) {
      if (p.is_relative()) p = m_pasta / p;
      std::string ext = p.extension().string();
      std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      const bool formato = ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".webp" || ext == ".svg";
      if (formato && m_imagens < kMaxImagens && fs::is_regular_file(p, ec) && fs::file_size(p, ec) <= kMaxBytes) {
        auto img = ui::image({.fit = ImageFit::Contain, .radius = e::raioControle * m_s});
        Image* alvo = img.get();
        const auto ajustar = [alvo, largura, s = m_s] {
          if (!alvo->hasImage()) return;
          const float proporcao = std::max(0.05F, alvo->aspectRatio());
          float w = std::min(largura, static_cast<float>(alvo->sourceWidth()) * s);
          float h = w / proporcao;
          if (h > largura / 2) {
            h = largura / 2;
            w = h * proporcao;
          }
          alvo->setSize(w, h);
        };
        // a imagem é filha da leitura: o aviso não sobrevive a ela
        img->setAsyncReadyCallback([ajustar, avisar = m_aoCarregar] {
          ajustar();
          if (avisar) avisar();
        });
        if (img->setSourceFile(m_renderer, p.string(), {.targetSize = static_cast<int>(largura), .mipmap = true})) {
          ajustar();
        }
        ++m_imagens;
        ++m_pecas;
        pai.addChild(std::move(img));
        return;
      }
    }
    pai.addChild(texto(MarkdownTrechos::escapar("[imagem" + (b.literal.empty() ? "" : ": " + b.literal) + "]"),
                       e::tCorpo, e::tinta2(), largura));
  }

} // namespace norvald
