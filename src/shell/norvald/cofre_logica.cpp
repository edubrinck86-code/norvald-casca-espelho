#include "shell/norvald/cofre_logica.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>

namespace norvald {
  namespace {

    std::string primeiro(const CofreItem& item, std::initializer_list<const char*> chaves) {
      for (const char* chave : chaves) {
        const auto it = item.atributos.find(chave);
        if (it != item.atributos.end() && !it->second.empty()) {
          return it->second;
        }
      }
      return {};
    }

    std::string dominio(std::string v) {
      if (const auto p = v.find("://"); p != std::string::npos) {
        v.erase(0, p + 3);
      }
      v.erase(std::min(v.find_first_of("/?#"), v.size()));
      if (const auto p = v.rfind('@'); p != std::string::npos) {
        v.erase(0, p + 1);
      }
      return v;
    }

  } // namespace

  std::string CofreLogica::dobrar(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
      const auto c = static_cast<unsigned char>(s[i]);
      if (c == 0xC3 && i + 1 < s.size()) {
        const auto d = static_cast<unsigned char>(s[i + 1]) | 0x20;
        char base = 0;
        if (d >= 0xA0 && d <= 0xA5) base = 'a';
        else if (d == 0xA7) base = 'c';
        else if (d >= 0xA8 && d <= 0xAB) base = 'e';
        else if (d >= 0xAC && d <= 0xAF) base = 'i';
        else if (d >= 0xB2 && d <= 0xB6) base = 'o';
        else if (d >= 0xB9 && d <= 0xBC) base = 'u';
        if (base != 0) {
          out.push_back(base);
          ++i;
          continue;
        }
      }
      out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
  }

  std::string CofreLogica::origem(const CofreItem& item) {
    if (const auto site = primeiro(item, {"signon_realm", "origin_url", "url", "server", "domain"}); !site.empty()) {
      return dominio(site);
    }
    if (const auto app = primeiro(item, {"application", "app_id", "service"}); !app.empty()) {
      return dominio(app);
    }
    return primeiro(item, {"xdg:schema"});
  }

  std::string CofreLogica::usuario(const CofreItem& item) {
    return primeiro(item, {"username_value", "username", "user", "account", "email"});
  }

  std::string CofreLogica::nome(const CofreItem& item) {
    if (!item.rotulo.empty()) {
      return item.rotulo;
    }
    const auto o = origem(item);
    return o.empty() ? "Sem nome" : o;
  }

  std::string CofreLogica::subtitulo(const CofreItem& item) {
    const auto o = origem(item);
    const auto u = usuario(item);
    if (o.empty()) {
      return u;
    }
    return u.empty() ? o : o + " · " + u;
  }

  std::string CofreLogica::nomeColecao(const CofreColecao& colecao) {
    if (colecao.caminho.ends_with("/session")) {
      return "Temporário (some ao sair)";
    }
    return colecao.rotulo.empty() ? "Cofre sem nome" : colecao.rotulo;
  }

  bool CofreLogica::bate(const CofreItem& item, std::string_view busca) {
    if (busca.empty()) {
      return true;
    }
    const auto alvo = dobrar(nome(item) + " " + origem(item) + " " + usuario(item));
    return alvo.find(dobrar(busca)) != std::string::npos;
  }

  std::vector<CofreColecao> CofreLogica::agrupar(std::vector<CofreColecao> colecoes, std::string_view busca) {
    std::vector<CofreColecao> out;
    for (auto& c : colecoes) {
      std::erase_if(c.itens, [busca](const CofreItem& i) { return !bate(i, busca); });
      // o cofre temporário vazio e, na busca, o cofre sem achado não aparecem
      if (c.itens.empty() && (!busca.empty() || c.caminho.ends_with("/session"))) {
        continue;
      }
      std::ranges::stable_sort(c.itens, {}, [](const CofreItem& i) { return dobrar(nome(i)); });
      out.push_back(std::move(c));
    }
    std::ranges::stable_sort(out, [](const CofreColecao& a, const CofreColecao& b) {
      if (a.padrao != b.padrao) {
        return a.padrao;
      }
      return dobrar(nomeColecao(a)) < dobrar(nomeColecao(b));
    });
    return out;
  }

  bool CofreLogica::ehTexto(std::string_view bytes) {
    for (std::size_t i = 0; i < bytes.size();) {
      const auto c = static_cast<unsigned char>(bytes[i]);
      if (c < 0x80) {
        if ((c < 0x20 && c != '\t' && c != '\n' && c != '\r') || c == 0x7F) {
          return false;
        }
        ++i;
        continue;
      }
      const std::size_t n = (c >= 0xC2 && c <= 0xDF) ? 2 : (c >= 0xE0 && c <= 0xEF) ? 3 : (c >= 0xF0 && c <= 0xF4) ? 4 : 0;
      if (n == 0 || i + n > bytes.size()) {
        return false;
      }
      for (std::size_t k = 1; k < n; ++k) {
        if ((static_cast<unsigned char>(bytes[i + k]) & 0xC0) != 0x80) {
          return false;
        }
      }
      i += n;
    }
    return true;
  }

} // namespace norvald
