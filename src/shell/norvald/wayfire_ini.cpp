#include "shell/norvald/wayfire_ini.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>
#include <vector>

namespace {

  std::string_view aparar(std::string_view s) {
    const char* esp = " \t\r";
    const auto ini = s.find_first_not_of(esp);
    if (ini == std::string_view::npos) {
      return {};
    }
    return s.substr(ini, s.find_last_not_of(esp) - ini + 1);
  }

  // "[nome]" -> nome; nullopt se a linha não é cabeçalho de seção
  std::optional<std::string_view> nomeDaSecao(std::string_view linha) {
    const auto l = aparar(linha);
    if (l.size() < 2 || l.front() != '[' || l.back() != ']') {
      return std::nullopt;
    }
    return aparar(l.substr(1, l.size() - 2));
  }

  // "chave = valor" -> {chave, valor}; comentários (# ou ;) e linhas sem "=" não são chave
  std::optional<std::pair<std::string_view, std::string_view>> chaveEValor(std::string_view linha) {
    const auto l = aparar(linha);
    if (l.empty() || l.front() == '#' || l.front() == ';' || l.front() == '[') {
      return std::nullopt;
    }
    const auto igual = l.find('=');
    if (igual == std::string_view::npos) {
      return std::nullopt;
    }
    return std::pair{aparar(l.substr(0, igual)), aparar(l.substr(igual + 1))};
  }

  std::vector<std::string> lerLinhas(const std::string& caminho) {
    std::vector<std::string> linhas;
    std::ifstream in(caminho);
    std::string l;
    while (std::getline(in, l)) {
      linhas.push_back(std::move(l));
    }
    return linhas;
  }

  // limites [primeira linha depois do cabeçalho, fim) da seção; nullopt se ela não existe
  std::optional<std::pair<std::size_t, std::size_t>> limitesDaSecao(const std::vector<std::string>& linhas,
                                                                   std::string_view secao) {
    std::optional<std::size_t> ini;
    for (std::size_t i = 0; i < linhas.size(); ++i) {
      const auto nome = nomeDaSecao(linhas[i]);
      if (!nome) {
        continue;
      }
      if (ini) {
        return std::pair{*ini, i};
      }
      if (*nome == secao) {
        ini = i + 1;
      }
    }
    if (ini) {
      return std::pair{*ini, linhas.size()};
    }
    return std::nullopt;
  }

} // namespace

WayfireIni::WayfireIni(std::string caminho) : m_caminho(std::move(caminho)) {
  if (m_caminho.empty()) {
    const char* home = std::getenv("HOME");
    m_caminho = std::string(home != nullptr ? home : "") + "/.config/wayfire.ini";
  }
}

std::optional<std::string> WayfireIni::ler(std::string_view secao, std::string_view chave) const {
  const auto linhas = lerLinhas(m_caminho);
  const auto lim = limitesDaSecao(linhas, secao);
  if (!lim) {
    return std::nullopt;
  }
  for (std::size_t i = lim->first; i < lim->second; ++i) {
    const auto kv = chaveEValor(linhas[i]);
    if (kv && kv->first == chave) {
      return std::string(kv->second);
    }
  }
  return std::nullopt;
}

bool WayfireIni::gravar(std::string_view secao, std::string_view chave, std::string_view valor) {
  auto linhas = lerLinhas(m_caminho);
  const std::string nova = std::string(chave) + " = " + std::string(valor);

  const auto lim = limitesDaSecao(linhas, secao);
  if (lim) {
    bool achou = false;
    for (std::size_t i = lim->first; i < lim->second; ++i) {
      const auto kv = chaveEValor(linhas[i]);
      if (kv && kv->first == chave) {
        if (kv->second == valor) {
          return true; // já está assim: não reescreve, o Wayfire não precisa reler
        }
        linhas[i] = nova;
        achou = true;
        break;
      }
    }
    if (!achou) {
      // entra depois da última linha com conteúdo da seção, antes das linhas em branco que a separam da próxima
      std::size_t pos = lim->second;
      while (pos > lim->first && aparar(linhas[pos - 1]).empty()) {
        --pos;
      }
      linhas.insert(linhas.begin() + static_cast<std::ptrdiff_t>(pos), nova);
    }
  } else {
    if (!linhas.empty() && !aparar(linhas.back()).empty()) {
      linhas.emplace_back();
    }
    linhas.push_back("[" + std::string(secao) + "]");
    linhas.push_back(nova);
  }

  std::ostringstream saida;
  for (const auto& l : linhas) {
    saida << l << '\n';
  }

  // escreve num temporário ao lado e renomeia: um corte no meio não deixa o ini pela metade (o Wayfire relê ao mudar).
  // Se o ini é um link (dotfiles), grava no destino do link.
  namespace fs = std::filesystem;
  std::error_code ec;
  fs::path alvo = fs::weakly_canonical(m_caminho, ec);
  if (ec) {
    alvo = m_caminho;
  }
  fs::create_directories(alvo.parent_path(), ec);
  const fs::path tmp = alvo.string() + ".norvald-tmp";
  {
    std::ofstream out(tmp, std::ios::trunc);
    out << saida.str();
    out.flush();
    if (!out) {
      fs::remove(tmp, ec);
      return false;
    }
  }
  fs::rename(tmp, alvo, ec);
  if (ec) {
    fs::remove(tmp, ec);
    return false;
  }
  return true;
}
