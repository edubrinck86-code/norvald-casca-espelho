#include "shell/norvald/encaixe_lugares.h"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace norvald::encaixe {

  namespace {
    std::optional<Janela> ler(const nlohmann::json& v) {
      const auto g = v.find("geometry");
      if (g == v.end() || !g->is_object()) return std::nullopt;
      Janela j;
      j.id = v.value("id", static_cast<std::int64_t>(-1));
      j.saida = v.value("output-name", std::string{});
      j.x = g->value("x", 0);
      j.y = g->value("y", 0);
      if (j.id < 0 || j.saida.empty()) return std::nullopt;
      return j;
    }

    bool janelaNaTela(const nlohmann::json& v) {
      return v.is_object() && v.value("type", std::string{}) == "toplevel" && v.value("mapped", false)
          && !v.value("minimized", false);
    }
  } // namespace

  std::string_view metodo(Lugar lugar) noexcept {
    switch (lugar) {
    case Lugar::Esquerda: return "grid/slot_l";
    case Lugar::Direita: return "grid/slot_r";
    case Lugar::CimaEsquerda: return "grid/slot_tl";
    case Lugar::CimaDireita: return "grid/slot_tr";
    case Lugar::BaixoEsquerda: return "grid/slot_bl";
    case Lugar::BaixoDireita: return "grid/slot_br";
    case Lugar::Inteira: return "grid/slot_c";
    }
    return "grid/slot_c";
  }

  std::optional<Janela> porId(const nlohmann::json& janelas, std::int64_t id) {
    if (!janelas.is_array()) return std::nullopt;
    for (const auto& v : janelas) {
      if (janelaNaTela(v) && v.value("id", static_cast<std::int64_t>(-1)) == id) return ler(v);
    }
    return std::nullopt;
  }

  std::optional<Janela> porApp(const nlohmann::json& janelas, std::string_view appId) {
    if (!janelas.is_array()) return std::nullopt;
    std::optional<Janela> achada;
    std::int64_t foco = -1;
    for (const auto& v : janelas) {
      if (!janelaNaTela(v) || v.value("app-id", std::string{}) != appId) continue;
      const auto quando = v.value("last-focus-timestamp", static_cast<std::int64_t>(0));
      if (quando < foco) continue;
      if (auto j = ler(v)) {
        achada = std::move(j);
        foco = quando;
      }
    }
    return achada;
  }

  Ponto cantoDoMenu(int botaoCentroX, int botaoTopo, int botaoBase, int menuL, int menuA, int telaL, int telaA,
                    int folga, int margem) noexcept {
    Ponto p{botaoCentroX - menuL / 2, botaoBase + folga};
    if (p.y + menuA + margem > telaA) p.y = botaoTopo - folga - menuA;
    p.x = std::max(margem, std::min(p.x, telaL - menuL - margem));
    p.y = std::max(margem, p.y);
    return p;
  }

} // namespace norvald::encaixe
