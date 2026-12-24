#include "shell/norvald/muninn_notas.h"

#include <cctype>

namespace norvald::muninn {
  namespace {

    std::string_view aparar(std::string_view s) {
      while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())) != 0) {
        s.remove_prefix(1);
      }
      while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())) != 0) {
        s.remove_suffix(1);
      }
      return s;
    }

  } // namespace

  bool ehMetadado(std::string_view linha) {
    if (!linha.empty() && linha.back() == '\r') {
      linha.remove_suffix(1);
    }
    const auto doisPontos = linha.find(':');
    if (doisPontos == std::string_view::npos || doisPontos == 0 || doisPontos + 1 >= linha.size()) {
      return false;
    }
    if (std::islower(static_cast<unsigned char>(linha[0])) == 0) {
      return false;
    }
    for (std::size_t i = 1; i < doisPontos; ++i) {
      const auto c = static_cast<unsigned char>(linha[i]);
      if (std::islower(c) == 0 && c != '_') {
        return false;
      }
    }
    for (std::size_t i = doisPontos + 1; i < linha.size(); ++i) {
      if (std::isspace(static_cast<unsigned char>(linha[i])) != 0) {
        return false;
      }
    }
    return true;
  }

  NotasSeparadas separar(std::string_view notas) {
    NotasSeparadas saida;
    std::string texto;
    std::size_t inicio = 0;
    while (inicio <= notas.size()) {
      const auto fim = notas.find('\n', inicio);
      const std::string_view linha =
          notas.substr(inicio, fim == std::string_view::npos ? std::string_view::npos : fim - inicio);
      if (ehMetadado(linha)) {
        std::string_view limpa = linha;
        if (!limpa.empty() && limpa.back() == '\r') {
          limpa.remove_suffix(1);
        }
        saida.meta.emplace_back(limpa);
      } else {
        texto.append(linha);
        texto.push_back('\n');
      }
      if (fim == std::string_view::npos) {
        break;
      }
      inicio = fim + 1;
    }
    saida.texto = std::string(aparar(texto));
    return saida;
  }

  std::string juntar(std::string_view texto, const std::vector<std::string>& meta) {
    std::string saida(aparar(texto));
    if (meta.empty()) {
      return saida;
    }
    if (!saida.empty()) {
      saida.append("\n\n");
    }
    for (std::size_t i = 0; i < meta.size(); ++i) {
      if (i > 0) {
        saida.push_back('\n');
      }
      saida.append(meta[i]);
    }
    return saida;
  }

} // namespace norvald::muninn
