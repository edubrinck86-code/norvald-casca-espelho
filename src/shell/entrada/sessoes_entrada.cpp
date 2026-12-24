#include "shell/entrada/sessoes_entrada.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <unistd.h>

namespace norvald::entrada {

  namespace {
    bool programaExiste(const std::string& nome) {
      if (nome.find('/') != std::string::npos) {
        return ::access(nome.c_str(), X_OK) == 0;
      }
      const char* path = std::getenv("PATH");
      std::string resto = path != nullptr ? path : "/usr/local/bin:/usr/bin:/bin";
      for (std::size_t ini = 0; ini <= resto.size();) {
        const std::size_t fim = std::min(resto.find(':', ini), resto.size());
        if (::access((resto.substr(ini, fim - ini) + "/" + nome).c_str(), X_OK) == 0) {
          return true;
        }
        ini = fim + 1;
      }
      return false;
    }

    std::string semCodigos(const std::string& exec) {
      std::string saida;
      for (std::size_t i = 0; i < exec.size(); ++i) {
        if (exec[i] == '%' && i + 1 < exec.size()) {
          if (exec[++i] == '%') {
            saida.push_back('%');
          }
          continue;
        }
        saida.push_back(exec[i]);
      }
      while (!saida.empty() && saida.back() == ' ') {
        saida.pop_back();
      }
      return saida;
    }
  } // namespace

  std::vector<Sessao> SessoesEntrada::listar(const std::vector<std::filesystem::path>& pastas) {
    std::vector<Sessao> sessoes;
    std::set<std::string> vistos;
    for (const auto& pasta : pastas) {
      std::error_code ec;
      std::vector<std::filesystem::path> arquivos;
      for (std::filesystem::directory_iterator it(pasta, ec), fim; !ec && it != fim; it.increment(ec)) {
        if (it->path().extension() == ".desktop") {
          arquivos.push_back(it->path());
        }
      }
      std::ranges::sort(arquivos);
      for (const auto& arquivo : arquivos) {
        Sessao s;
        s.id = arquivo.stem().string();
        if (!vistos.insert(s.id).second) {
          continue;
        }
        std::ifstream entrada(arquivo);
        std::string linha;
        std::string tentar;
        bool principal = false;
        bool escondida = false;
        while (std::getline(entrada, linha)) {
          if (linha.starts_with("[")) {
            principal = linha == "[Desktop Entry]";
            continue;
          }
          const auto igual = linha.find('=');
          if (!principal || igual == std::string::npos) {
            continue;
          }
          const std::string chave = linha.substr(0, igual);
          std::string valor = linha.substr(igual + 1);
          if (chave == "Name") {
            s.nome = valor;
          } else if (chave == "Exec") {
            s.comando = semCodigos(valor);
          } else if (chave == "TryExec") {
            tentar = valor;
          } else if (chave == "DesktopNames") {
            while (!valor.empty() && valor.back() == ';') {
              valor.pop_back();
            }
            std::ranges::replace(valor, ';', ':');
            s.desktops = valor;
          } else if ((chave == "Hidden" || chave == "NoDisplay") && valor == "true") {
            escondida = true;
          }
        }
        if (escondida || s.comando.empty() || (!tentar.empty() && !programaExiste(tentar))) {
          continue;
        }
        if (s.nome.empty()) {
          s.nome = s.id;
        }
        sessoes.push_back(std::move(s));
      }
    }
    return sessoes;
  }

  std::size_t SessoesEntrada::preferida(const std::vector<Sessao>& sessoes, std::string_view id) {
    const auto it = std::ranges::find(sessoes, id, &Sessao::id);
    return it == sessoes.end() ? 0 : static_cast<std::size_t>(it - sessoes.begin());
  }

  std::vector<std::string> SessoesEntrada::ambiente(const Sessao& sessao) {
    std::vector<std::string> env{
        "XDG_SESSION_TYPE=wayland", "XDG_SESSION_DESKTOP=" + sessao.id, "DESKTOP_SESSION=" + sessao.id
    };
    if (!sessao.desktops.empty()) {
      env.push_back("XDG_CURRENT_DESKTOP=" + sessao.desktops);
    }
    return env;
  }

} // namespace norvald::entrada
