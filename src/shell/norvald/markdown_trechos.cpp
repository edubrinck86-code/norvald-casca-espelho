#include "shell/norvald/markdown_trechos.h"

#include <format>

namespace norvald {

  std::string MarkdownTrechos::escapar(std::string_view texto) {
    std::string out;
    out.reserve(texto.size());
    for (const char c : texto) {
      switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      default: out += c; break;
      }
    }
    return out;
  }

  std::string MarkdownTrechos::marcacao(const std::vector<nv::md::Run>& trechos) const {
    using nv::md::RunKind;
    std::string out;
    for (const auto& t : trechos) {
      if (t.kind == RunKind::SoftBreak) {
        out += ' ';
        continue;
      }
      if (t.kind == RunKind::HardBreak) {
        out += '\n';
        continue;
      }
      std::string corpo = escapar((t.style & nv::md::kMath) != 0 ? nv::md::math_to_text(t.text) : t.text);
      if (t.kind == RunKind::Image) corpo = "[imagem" + (corpo.empty() ? "" : ": " + corpo) + "]";
      // cada trecho abre e fecha as suas marcas: nunca sobra uma aberta
      if ((t.style & nv::md::kBold) != 0) corpo = "<b>" + corpo + "</b>";
      if ((t.style & nv::md::kItalic) != 0) corpo = "<i>" + corpo + "</i>";
      if ((t.style & nv::md::kStrike) != 0) corpo = "<s>" + corpo + "</s>";
      if ((t.style & nv::md::kUnderline) != 0) corpo = "<u>" + corpo + "</u>";
      if ((t.style & nv::md::kCode) != 0) {
        corpo = std::format("<span font_family=\"{}\" background=\"{}\" background_alpha=\"10%\">{}</span>", mono,
                            codigo, corpo);
      }
      if ((t.style & nv::md::kHighlight) != 0) {
        corpo = std::format("<span background=\"{}\" background_alpha=\"30%\">{}</span>", grifo, corpo);
      }
      if (t.kind == RunKind::Link) {
        corpo = std::format("<span foreground=\"{}\" underline=\"single\">{}</span>", destaque, corpo);
      } else if (t.kind == RunKind::WikiLink || t.kind == RunKind::Tag) {
        corpo = std::format("<span foreground=\"{}\">{}</span>", destaque, corpo);
      } else if (t.kind == RunKind::FootnoteRef) {
        corpo = std::format("<span foreground=\"{}\"><sup>{}</sup></span>", destaque, corpo);
      }
      out += corpo;
    }
    return out;
  }

} // namespace norvald
