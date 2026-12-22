#include "shell/norvald/sessao_janelas_logica.h"

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <utility>

namespace norvald::sessao {

  namespace {

    int inteiro(const nlohmann::json& j, const char* chave, int padrao = 0) {
      const auto it = j.is_object() ? j.find(chave) : j.end();
      return j.is_object() && it != j.end() && it->is_number() ? it->get<int>() : padrao;
    }

    std::string texto(const nlohmann::json& j, const char* chave) {
      const auto it = j.is_object() ? j.find(chave) : j.end();
      return j.is_object() && it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
    }

    bool sim(const nlohmann::json& j, const char* chave) {
      const auto it = j.is_object() ? j.find(chave) : j.end();
      return j.is_object() && it != j.end() && it->is_boolean() && it->get<bool>();
    }

    int dividirParaBaixo(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

  } // namespace

  std::vector<Saida> lerSaidas(const nlohmann::json& listOutputs) {
    std::vector<Saida> saidas;
    if (!listOutputs.is_array()) return saidas;
    for (const auto& o : listOutputs) {
      if (!o.is_object() || !o.contains("geometry") || !o.contains("workspace")) continue;
      Saida s;
      s.id = static_cast<std::uint64_t>(inteiro(o, "id"));
      s.nome = texto(o, "name");
      s.largura = inteiro(o["geometry"], "width");
      s.altura = inteiro(o["geometry"], "height");
      s.coluna = inteiro(o["workspace"], "x");
      s.linha = inteiro(o["workspace"], "y");
      if (!s.nome.empty() && s.largura > 0 && s.altura > 0) saidas.push_back(std::move(s));
    }
    return saidas;
  }

  std::vector<Janela> lerJanelas(const nlohmann::json& listViews, const std::vector<Saida>& saidas) {
    std::vector<Janela> janelas;
    if (!listViews.is_array()) return janelas;
    for (const auto& v : listViews) {
      // caixa de diálogo tem dono (parent) e volta com ele
      if (!v.is_object() || texto(v, "role") != "toplevel" || !sim(v, "mapped") || inteiro(v, "parent", -1) >= 0) continue;
      Janela j;
      j.app = texto(v, "app-id");
      j.saida = texto(v, "output-name");
      const auto saida = std::ranges::find(saidas, j.saida, &Saida::nome);
      if (j.app.empty() || saida == saidas.end() || !v.contains("geometry")) continue;
      const auto& g = v["geometry"];
      j.id = static_cast<std::uint64_t>(inteiro(v, "id"));
      j.largura = inteiro(g, "width");
      j.altura = inteiro(g, "height");
      if (j.largura <= 0 || j.altura <= 0) continue;
      // o Wayfire conta a partir do workspace à vista; quem manda é o meio da janela
      const int dc = dividirParaBaixo(inteiro(g, "x") + (j.largura / 2), saida->largura);
      const int dl = dividirParaBaixo(inteiro(g, "y") + (j.altura / 2), saida->altura);
      j.coluna = std::max(0, saida->coluna + dc);
      j.linha = std::max(0, saida->linha + dl);
      j.x = inteiro(g, "x") - (dc * saida->largura);
      j.y = inteiro(g, "y") - (dl * saida->altura);
      j.bordas = static_cast<unsigned>(inteiro(v, "tiled-edges")) & 15U;
      j.minimizada = sim(v, "minimized");
      janelas.push_back(std::move(j));
    }
    std::ranges::sort(janelas, {}, &Janela::id);
    return janelas;
  }

  nlohmann::json paraJson(const std::vector<Janela>& janelas) {
    auto lista = nlohmann::json::array();
    for (const auto& j : janelas) {
      lista.push_back({{"app", j.app}, {"saida", j.saida}, {"coluna", j.coluna}, {"linha", j.linha}, {"x", j.x},
                       {"y", j.y}, {"largura", j.largura}, {"altura", j.altura}, {"bordas", j.bordas},
                       {"minimizada", j.minimizada}});
    }
    return {{"versao", 1}, {"janelas", std::move(lista)}};
  }

  std::vector<Janela> deJson(const nlohmann::json& j) {
    std::vector<Janela> janelas;
    if (!j.is_object() || !j.contains("janelas") || !j["janelas"].is_array()) return janelas;
    for (const auto& i : j["janelas"]) {
      Janela n;
      n.app = texto(i, "app");
      n.saida = texto(i, "saida");
      n.coluna = std::max(0, inteiro(i, "coluna"));
      n.linha = std::max(0, inteiro(i, "linha"));
      n.x = inteiro(i, "x");
      n.y = inteiro(i, "y");
      n.largura = inteiro(i, "largura");
      n.altura = inteiro(i, "altura");
      n.bordas = static_cast<unsigned>(inteiro(i, "bordas")) & 15U;
      n.minimizada = sim(i, "minimizada");
      if (!n.app.empty() && n.largura > 0 && n.altura > 0) janelas.push_back(std::move(n));
    }
    return janelas;
  }

  bool mesmoRetrato(const std::vector<Janela>& a, const std::vector<Janela>& b) {
    return std::ranges::equal(a, b, [](Janela x, Janela y) {
      x.id = y.id = 0;
      return x == y;
    });
  }

  bool siteDoChrome(std::string_view app) { return app.starts_with("chrome-"); }

  std::vector<std::string> appsAAbrir(const std::vector<Janela>& janelas) {
    std::vector<std::string> apps;
    std::set<std::string> vistos;
    for (const bool sites : {false, true}) {
      for (const auto& j : janelas) {
        if (siteDoChrome(j.app) == sites && vistos.insert(j.app).second) apps.push_back(j.app);
      }
    }
    return apps;
  }

  bool jaNaPartida(std::string_view exec, std::string_view wayfireIni) {
    const auto fim = exec.find(' ');
    auto programa = exec.substr(0, fim);
    if (const auto barra = programa.rfind('/'); barra != std::string_view::npos) programa.remove_prefix(barra + 1);
    // "sh" e "env" não dizem que app é
    if (programa.empty() || programa == "sh" || programa == "env") return false;
    std::istringstream ini{std::string(wayfireIni)};
    bool partida = false;
    for (std::string linha; std::getline(ini, linha);) {
      if (linha.starts_with('[')) {
        partida = linha.starts_with("[autostart]");
      } else if (partida && !linha.starts_with('#')) {
        for (auto p = linha.find(programa); p != std::string::npos; p = linha.find(programa, p + 1)) {
          const auto depois = p + programa.size();
          const bool inicio = p == 0 || linha[p - 1] == ' ' || linha[p - 1] == '/' || linha[p - 1] == '=';
          const bool acaba = depois == linha.size() || std::string_view(" '\";").contains(linha[depois]);
          if (inicio && acaba) return true;
        }
      }
    }
    return false;
  }

  std::optional<Janela> tomarLugar(std::vector<Janela>& faltam, std::string_view app) {
    const auto it = std::ranges::find(faltam, app, &Janela::app);
    if (it == faltam.end()) return std::nullopt;
    auto lugar = std::move(*it);
    faltam.erase(it);
    return lugar;
  }

  const char* encaixeDe(unsigned bordas) {
    switch (bordas) {
    case 15: return "grid/slot_c";
    case 7: return "grid/slot_l";
    case 11: return "grid/slot_r";
    case 13: return "grid/slot_t";
    case 14: return "grid/slot_b";
    case 5: return "grid/slot_tl";
    case 9: return "grid/slot_tr";
    case 6: return "grid/slot_bl";
    case 10: return "grid/slot_br";
    default: return nullptr;
    }
  }

  nlohmann::json posicao(const Janela& guardada, const Saida& saida, const Janela& medida) {
    const bool encaixada = encaixeDe(guardada.bordas) != nullptr;
    const Janela& base = encaixada ? medida : guardada;
    const int largura = std::min(base.largura, saida.largura);
    const int altura = std::min(base.altura, saida.altura);
    int x = base.x;
    int y = base.y;
    if (!encaixada) {
      x = std::clamp(x, 0, saida.largura - largura);
      y = std::clamp(y, 0, saida.altura - altura);
    }
    return {{"x", x + ((guardada.coluna - saida.coluna) * saida.largura)},
            {"y", y + ((guardada.linha - saida.linha) * saida.altura)},
            {"width", largura},
            {"height", altura}};
  }

  std::vector<nlohmann::json> acertosDeMaximizada(const nlohmann::json& listViews, const nlohmann::json& listOutputs) {
    std::vector<nlohmann::json> acertos;
    const auto saidas = lerSaidas(listOutputs);
    for (const auto& j : lerJanelas(listViews, saidas)) {
      const auto id = [&j](const nlohmann::json& v) { return static_cast<std::uint64_t>(inteiro(v, "id")) == j.id; };
      if (j.bordas != 15 || j.minimizada || sim(*std::ranges::find_if(listViews, id), "fullscreen")) continue;
      const auto saida = std::ranges::find(saidas, j.saida, &Saida::nome);
      const auto bruta = std::ranges::find_if(listOutputs, [&j](const auto& o) { return texto(o, "name") == j.saida; });
      if (!bruta->contains("workarea")) continue;
      const auto& util = (*bruta)["workarea"];
      Janela certa = j;
      certa.x = inteiro(util, "x");
      certa.y = inteiro(util, "y");
      certa.largura = inteiro(util, "width");
      certa.altura = inteiro(util, "height");
      if (certa == j || certa.largura <= 0 || certa.altura <= 0) continue;
      acertos.push_back({{"id", j.id}, {"geometry", posicao(certa, *saida, certa)}});
    }
    return acertos;
  }

} // namespace norvald::sessao
