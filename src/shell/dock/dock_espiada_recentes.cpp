#include "shell/dock/dock_espiada_recentes.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace shell::dock {
  namespace {

    // Valor de um atributo XML (aspas duplas) dentro de uma tag já isolada; vazio se não houver.
    std::string atributo(std::string_view tag, std::string_view nome) {
      const std::string chave = std::string(nome) + "=\"";
      std::size_t pos = 0;
      while ((pos = tag.find(chave, pos)) != std::string_view::npos) {
        // evita casar "xmlns:href=" quando se procura "href=": exige espaço antes
        if (pos == 0 || tag[pos - 1] == ' ' || tag[pos - 1] == '\n' || tag[pos - 1] == '\t') {
          const std::size_t ini = pos + chave.size();
          const std::size_t fim = tag.find('"', ini);
          if (fim == std::string_view::npos) {
            return {};
          }
          return std::string(tag.substr(ini, fim - ini));
        }
        pos += chave.size();
      }
      return {};
    }

    int hexVal(char c) {
      if (c >= '0' && c <= '9') {
        return c - '0';
      }
      if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
      }
      if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
      }
      return -1;
    }

    std::string decodificarUri(std::string_view uri) {
      constexpr std::string_view esquema = "file://";
      if (!uri.starts_with(esquema)) {
        return {};
      }
      uri.remove_prefix(esquema.size());
      std::string out;
      out.reserve(uri.size());
      for (std::size_t i = 0; i < uri.size(); ++i) {
        if (uri[i] == '%' && i + 2 < uri.size() && hexVal(uri[i + 1]) >= 0 && hexVal(uri[i + 2]) >= 0) {
          out.push_back(static_cast<char>(hexVal(uri[i + 1]) * 16 + hexVal(uri[i + 2])));
          i += 2;
        } else {
          out.push_back(uri[i]);
        }
      }
      return out;
    }

    std::string decodificarEntidades(std::string s) {
      const std::pair<std::string_view, char> trocas[] = {
          {"&amp;", '&'}, {"&quot;", '"'}, {"&apos;", '\''}, {"&lt;", '<'}, {"&gt;", '>'}
      };
      for (const auto& [de, para] : trocas) {
        std::size_t pos = 0;
        while ((pos = s.find(de, pos)) != std::string::npos) {
          s.replace(pos, de.size(), 1, para);
          ++pos;
        }
      }
      return s;
    }

    bool mimeEhDocumento(std::string_view mime) {
      if (mime.starts_with("text/") || mime == "application/pdf" || mime == "application/epub+zip") {
        return true;
      }
      return mime.starts_with("application/vnd.oasis.opendocument.")
          || mime.starts_with("application/vnd.openxmlformats-officedocument.")
          || mime == "application/msword" || mime == "application/rtf";
    }

    struct Marcado {
      std::string modificado; // ISO 8601 em UTC: ordem lexicográfica = ordem cronológica
      RecenteEspiada item;
    };

  } // namespace

  std::vector<RecenteEspiada> recentesDoXbel(std::string_view xbel, FiltroRecentes filtro, std::size_t maximo) {
    std::vector<Marcado> achados;
    std::size_t pos = 0;
    while ((pos = xbel.find("<bookmark ", pos)) != std::string_view::npos) {
      const std::size_t fimTag = xbel.find('>', pos);
      const std::size_t fimBloco = xbel.find("</bookmark>", pos);
      if (fimTag == std::string_view::npos || fimBloco == std::string_view::npos) {
        break;
      }
      const std::string_view tag = xbel.substr(pos, fimTag - pos);
      const std::string_view bloco = xbel.substr(pos, fimBloco - pos);
      pos = fimBloco + 11;

      std::string caminho = decodificarUri(decodificarEntidades(atributo(tag, "href")));
      if (caminho.empty()) {
        continue;
      }
      std::string mime;
      if (const std::size_t m = bloco.find("<mime:mime-type"); m != std::string_view::npos) {
        const std::size_t fimMime = bloco.find('>', m);
        if (fimMime != std::string_view::npos) {
          mime = atributo(bloco.substr(m, fimMime - m), "type");
        }
      }
      if (filtro == FiltroRecentes::Documentos && !mimeEhDocumento(mime)) {
        continue;
      }
      std::string modificado = atributo(tag, "modified");
      if (const std::string visitado = atributo(tag, "visited"); visitado > modificado) {
        modificado = visitado;
      }
      const std::size_t barra = caminho.find_last_of('/');
      std::string nome = barra == std::string::npos ? caminho : caminho.substr(barra + 1);
      if (nome.empty()) {
        continue;
      }
      achados.push_back(Marcado{.modificado = std::move(modificado), .item = {std::move(caminho), std::move(nome)}});
    }

    std::stable_sort(achados.begin(), achados.end(), [](const Marcado& a, const Marcado& b) {
      return a.modificado > b.modificado;
    });

    std::vector<RecenteEspiada> out;
    std::unordered_set<std::string> vistos;
    for (auto& a : achados) {
      if (out.size() >= maximo) {
        break;
      }
      if (vistos.insert(a.item.caminho).second) {
        out.push_back(std::move(a.item));
      }
    }
    return out;
  }

  bool appTemRecentes(std::string_view appIdLower, FiltroRecentes& filtroSaida) {
    if (appIdLower.ends_with(".desktop")) {
      appIdLower.remove_suffix(8);
    }
    // O id de janela é "norvald.arquivos"; o do .desktop é "norvald-arquivos".
    if (appIdLower == "norvald.arquivos" || appIdLower == "norvald-arquivos") {
      filtroSaida = FiltroRecentes::Tudo;
      return true;
    }
    if (appIdLower == "norvald.leitor" || appIdLower == "norvald-leitor") {
      filtroSaida = FiltroRecentes::Documentos;
      return true;
    }
    return false;
  }

  std::vector<RecenteEspiada> carregarRecentes(FiltroRecentes filtro, std::size_t maximo) {
    std::filesystem::path base;
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg != nullptr && *xdg != '\0') {
      base = xdg;
    } else if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') {
      base = std::filesystem::path(home) / ".local" / "share";
    } else {
      return {};
    }
    std::ifstream in(base / "recently-used.xbel");
    if (!in) {
      return {};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    // Pede além do máximo: parte do que está no histórico já foi apagada.
    auto todos = recentesDoXbel(ss.str(), filtro, maximo * 4 + 8);
    std::vector<RecenteEspiada> out;
    std::error_code ec;
    for (auto& r : todos) {
      if (out.size() >= maximo) {
        break;
      }
      if (std::filesystem::exists(r.caminho, ec)) {
        out.push_back(std::move(r));
      }
    }
    return out;
  }

} // namespace shell::dock
