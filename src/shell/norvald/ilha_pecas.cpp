#include "shell/norvald/ilha_pecas.h"

#include "time/time_format.h"
#include "ui/builders.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"
#include "ui/style.h"

#include <algorithm>
#include <cctype>
#include <ctime>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::ilha {

  void coluna(Flex& f, float s) {
    f.setDirection(FlexDirection::Vertical);
    f.setAlign(FlexAlign::Stretch);
    f.setGap(0.0F);
    f.setPadding(kRecheio * s, (kRecheio + 4.0F) * s);
    r::pedra(f, kRaio * s);
  }

  void bloco(Flex& f, float s) {
    f.setDirection(FlexDirection::Vertical);
    f.setAlign(FlexAlign::Stretch);
    f.setGap(10.0F * s);
    f.setPadding(0.0F);
    f.clearFill();
    f.clearBorder();
  }

  std::unique_ptr<Flex> vao(float altura) { return ui::column({.minHeight = altura}); }

  std::unique_ptr<Flex> novaColuna(float s, Flex** out) {
    auto f = ui::column({.out = out});
    coluna(*f, s);
    return f;
  }

  void repartir(std::initializer_list<std::pair<Flex*, float>> colunas, float largura, float s) {
    float pesos = 0.0F;
    float quantas = 0.0F;
    for (const auto& [coluna, peso] : colunas) {
      if (coluna != nullptr && coluna->visible() && peso > 0.0F) {
        pesos += peso;
        quantas += 1.0F;
      }
    }
    if (pesos <= 0.0F) {
      return;
    }
    const float livre = std::max(1.0F, largura - (quantas - 1.0F) * kVao * s);
    for (const auto& [coluna, peso] : colunas) {
      if (coluna != nullptr && coluna->visible() && peso > 0.0F) {
        const float w = std::floor(livre * peso / pesos);
        coluna->setMinWidth(w);
        coluna->setMaxWidth(w);
      }
    }
  }

  std::unique_ptr<Flex> cabeca(Cabeca& c, std::string nome, float s, float corpo) {
    return ui::column(
        {.align = FlexAlign::Stretch, .gap = 6.0F * s},
        ui::row(
            {.out = &c.topo,
             .align = FlexAlign::Center,
             .justify = FlexJustify::SpaceBetween,
             .gap = Style::spaceSm * s,
             .minHeight = 26.0F * s},
            ui::label({
                .out = &c.nome,
                .text = std::move(nome),
                .fontSize = 14.0F * s,
                .color = e::tintaCalma(),
                .maxLines = 1,
                .flexGrow = 1.0F,
            })
        ),
        ui::label({
            .out = &c.grande,
            .fontSize = corpo * s,
            .fontWeight = FontWeight::Normal,
            .fontFamily = std::string(e::kLetraTitulo),
            .color = e::tinta(),
            .maxLines = 1,
            .ellipsize = TextEllipsize::End,
        }),
        ui::label({
            .out = &c.sub,
            .fontSize = 13.0F * s,
            .color = e::tintaFraca(),
            .maxLines = 1,
            .ellipsize = TextEllipsize::End,
        })
    );
  }

  void dizer(const Cabeca& c, std::string_view grande, std::string_view sub) {
    if (c.grande != nullptr) {
      c.grande->setText(grande);
    }
    if (c.sub != nullptr) {
      c.sub->setText(sub);
      c.sub->setVisible(!sub.empty());
    }
  }

  std::unique_ptr<Label> secao(std::string nome, float s) {
    return ui::label({.text = std::move(nome), .fontSize = 14.0F * s, .color = e::tintaCalma(), .maxLines = 1});
  }

  std::unique_ptr<Flex> etiqueta(std::string texto, float s, Label** out) {
    auto f = ui::row(
        {.align = FlexAlign::Center, .paddingV = 3.0F * s, .paddingH = 11.0F * s},
        ui::label({.out = out, .text = std::move(texto), .fontSize = 12.5F * s, .color = e::tintaCalma(), .maxLines = 1})
    );
    r::tecla(*f, 13.0F * s, 0.6F);
    return f;
  }

  std::unique_ptr<Flex> circulo(std::string_view glifo, bool aceso, float s, Glyph** out) {
    Glyph* g = nullptr;
    auto f = ui::row(
        {.align = FlexAlign::Center,
         .justify = FlexJustify::Center,
         .minWidth = kCirculo * s,
         .minHeight = kCirculo * s,
         .width = kCirculo * s,
         .height = kCirculo * s},
        ui::glyph({.out = &g, .glyph = std::string(glifo), .glyphSize = 17.0F * s, .color = e::tintaCalma()})
    );
    f->setRadius(kCirculo * 0.5F * s);
    acender(*f, g, aceso);
    if (out != nullptr) {
      *out = g;
    }
    return f;
  }

  void acender(Flex& circulo, Glyph* glifo, bool aceso) {
    if (aceso) {
      circulo.setFill(colorSpecFromRole(ColorRole::Primary));
      circulo.clearBorder();
      circulo.setBackgroundFinish([](RoundedRectStyle& st) {
        r::subir(st, 0.5F);
        r::degradeDeCobre(st);
      });
    } else {
      circulo.setFill(r::vazia());
      circulo.setBorder(e::fioForte(), Style::borderWidth);
      circulo.setBackgroundFinish([](RoundedRectStyle& st) { r::afundar(st, 0.6F); });
    }
    if (glifo != nullptr) {
      glifo->setColor(aceso ? colorSpecFromRole(ColorRole::OnPrimary) : e::tintaCalma());
    }
  }

  namespace {
    void rechear(Flex& f, Linha& l, std::string_view glifo, std::string nome, std::string detalhe, float s) {
      l.raiz = &f;
      f.setDirection(FlexDirection::Horizontal);
      f.setAlign(FlexAlign::Center);
      f.setGap(13.0F * s);
      f.setMinHeight(kLinha * s);
      f.setPadding(6.0F * s, 16.0F * s, 6.0F * s, 7.0F * s);
      const bool temDetalhe = !detalhe.empty();
      auto c = circulo(glifo, false, s, &l.glifo);
      l.circulo = c.get();
      f.addChild(std::move(c));
      f.addChild(
          ui::column(
              {.align = FlexAlign::Stretch,
               .justify = FlexJustify::Center,
               .gap = 1.0F * s,
               .width = 0.0F,
               .flexGrow = 1.0F},
              ui::label({
                  .out = &l.nome,
                  .text = std::move(nome),
                  .fontSize = 14.0F * s,
                  .color = e::tinta(),
                  .maxLines = 1,
                  .ellipsize = TextEllipsize::End,
              }),
              ui::label({
                  .out = &l.detalhe,
                  .text = std::move(detalhe),
                  .fontSize = 12.0F * s,
                  .color = e::tintaFraca(),
                  .maxLines = 1,
                  .ellipsize = TextEllipsize::End,
                  .visible = temDetalhe,
              })
          )
      );
      // dentro de uma fileira: solto no botão ele tomaria a cor do botão
      f.addChild(
          ui::row(
              {.align = FlexAlign::Center},
              ui::label(
                  {.out = &l.valor, .fontSize = 12.5F * s, .color = e::tintaCalma(), .maxLines = 1, .visible = false}
              )
          )
      );
    }
  } // namespace

  std::unique_ptr<Button> linha(Linha& l, std::string_view glifo, std::string nome, std::string detalhe, float s,
                                std::function<void()> aoClicar) {
    auto b = ui::button({.contentAlign = ButtonContentAlign::Start, .onClick = std::move(aoClicar)});
    rechear(*b, l, glifo, std::move(nome), std::move(detalhe), s);
    b->setRadius(kLinha * 0.5F * s);
    return b;
  }

  std::unique_ptr<Flex> fila(Linha& l, std::string_view glifo, std::string nome, std::string detalhe, float s) {
    auto f = ui::row({});
    rechear(*f, l, glifo, std::move(nome), std::move(detalhe), s);
    r::tecla(*f, kLinha * 0.5F * s);
    return f;
  }

  std::unique_ptr<Flex> ficha(std::string nome, float s, Label** valor) {
    auto f = ui::column(
        {.align = FlexAlign::Stretch,
         .justify = FlexJustify::Center,
         .gap = 1.0F * s,
         .paddingV = 8.0F * s,
         .paddingH = 16.0F * s,
         .minHeight = 54.0F * s,
         .width = 1.0F, // todas iguais: quem reparte a sobra é o flexGrow
         .flexGrow = 1.0F},
        ui::label({.text = std::move(nome), .fontSize = 12.0F * s, .color = e::tintaFraca(), .maxLines = 1}),
        ui::label({
            .out = valor,
            .fontSize = 14.5F * s,
            .color = e::tinta(),
            .maxLines = 1,
            .ellipsize = TextEllipsize::End,
        })
    );
    r::tecla(*f, 16.0F * s, 0.8F);
    return f;
  }

  std::string mesPorExtenso(int mes, int ano) {
    std::tm t{};
    t.tm_mon = mes;
    t.tm_mday = 1;
    std::string nome = formatStrftime("%B", t);
    if (!nome.empty()) {
      nome[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(nome[0])));
    }
    return nome + " de " + std::to_string(ano);
  }

  std::unique_ptr<Label> vazio(std::string texto, float s) {
    return ui::label({
        .text = std::move(texto),
        .fontSize = 13.0F * s,
        .color = e::tintaCalma(),
        .maxLines = 3,
    });
  }

} // namespace norvald::ilha
