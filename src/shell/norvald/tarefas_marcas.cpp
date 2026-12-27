#include "shell/norvald/tarefas_marcas.h"

#include "shell/norvald/muninn_notas.h"

#include <algorithm>
#include <cctype>

namespace norvald::tarefas {
  namespace {

    std::string_view chaveDe(std::string_view linha) { return linha.substr(0, linha.find(':')); }
    std::string_view valorDe(std::string_view linha) { return linha.substr(linha.find(':') + 1); }

    // o Muninn lê estas de trás para a frente e para na primeira que não conhece: têm de ficar por último
    bool doMuninn(std::string_view chave) {
      return chave == "cliente" || chave == "anexo" || chave == "prioridade" || chave == "nota" || chave == "hora";
    }

    int prioridadeDe(std::string_view v) {
      if (v == "urgente") return 1;
      if (v == "alta") return 2;
      if (v == "media") return 3;
      return 4;
    }

    bool horaValida(std::string_view h) {
      const auto digito = [&](std::size_t i) { return std::isdigit(static_cast<unsigned char>(h[i])) != 0; };
      return h.size() == 5 && h[2] == ':' && digito(0) && digito(1) && digito(3) && digito(4) && h.substr(0, 2) < "24"
          && h[3] < '6';
    }

  } // namespace

  Marcas lerMarcas(std::string_view notas) {
    Marcas m;
    for (const auto& linha : muninn::separar(notas).meta) {
      const auto chave = chaveDe(linha);
      const auto valor = valorDe(linha);
      if (chave == "prioridade") {
        m.prioridade = prioridadeDe(valor);
      } else if (chave == "hora" && horaValida(valor)) {
        m.hora = std::string(valor);
      } else if (chave == "etiqueta") {
        std::size_t i = 0;
        while (i <= valor.size()) {
          const auto fim = std::min(valor.find(',', i), valor.size());
          const std::string nome(valor.substr(i, fim - i));
          if (!nome.empty() && std::ranges::find(m.etiquetas, nome) == m.etiquetas.end()) {
            m.etiquetas.push_back(nome);
          }
          i = fim + 1;
        }
      }
    }
    return m;
  }

  std::string textoDasNotas(std::string_view notas) { return muninn::separar(notas).texto; }

  std::string escreverNotas(std::string_view antigas, std::string_view texto, const Marcas& marcas) {
    const auto antes = muninn::separar(antigas);
    const Marcas eram = lerMarcas(antigas);
    std::vector<std::string> outras;
    std::vector<std::string> muninnLinhas;
    for (const auto& linha : antes.meta) {
      const auto chave = chaveDe(linha);
      // o que não mudou fica como estava (ex.: "prioridade:baixa")
      if ((chave == "prioridade" && marcas.prioridade != eram.prioridade)
          || (chave == "hora" && marcas.hora != eram.hora)
          || (chave == "etiqueta" && marcas.etiquetas != eram.etiquetas)) {
        continue;
      }
      (doMuninn(chave) ? muninnLinhas : outras).push_back(linha);
    }
    if (marcas.etiquetas != eram.etiquetas && !marcas.etiquetas.empty()) {
      std::string linha = "etiqueta:";
      for (const auto& e : marcas.etiquetas) {
        if (linha.back() != ':') linha += ',';
        for (const char c : e) {
          if (std::isspace(static_cast<unsigned char>(c)) == 0 && c != ',') linha += c;
        }
      }
      outras.push_back(std::move(linha));
    }
    if (marcas.prioridade != eram.prioridade && marcas.prioridade >= 1 && marcas.prioridade <= 3) {
      static constexpr const char* nomes[] = {"urgente", "alta", "media"};
      muninnLinhas.push_back(std::string("prioridade:") + nomes[marcas.prioridade - 1]);
    }
    if (marcas.hora != eram.hora && horaValida(marcas.hora)) {
      muninnLinhas.push_back("hora:" + marcas.hora);
    }
    outras.insert(outras.end(), muninnLinhas.begin(), muninnLinhas.end());
    return muninn::juntar(texto, outras);
  }

} // namespace norvald::tarefas
