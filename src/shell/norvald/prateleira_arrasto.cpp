#include "shell/norvald/prateleira_arrasto.h"

#include "shell/norvald/prateleira_lista.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>

namespace norvald {

  namespace {
    std::string nomeDe(const std::string& caminho) { return std::filesystem::path(caminho).filename().string(); }
    std::string quantos(const std::vector<std::string>& c) {
      return c.size() == 1 ? "«" + nomeDe(c.front()) + "»" : std::to_string(c.size()) + " arquivos";
    }
  } // namespace

  bool& arrastoNoPainel() {
    static bool dentro = false;
    return dentro;
  }

  float PrateleiraArrasto::alturaDestinos(float escala) { return (3 * kAlturaDestino + 2 * kGap) * escala; }

  DestinoArrasto PrateleiraArrasto::destinoEm(float y, float alturaPainel, float escala) {
    const float fim = alturaPainel - kFolgaBase * escala;
    const float ini = fim - alturaDestinos(escala);
    if (y < ini || y > fim) {
      return DestinoArrasto::Nenhum;
    }
    const float passo = (kAlturaDestino + kGap) * escala;
    const int i = static_cast<int>((y - ini) / passo);
    // a faixa de 8 px entre dois destinos não é de nenhum
    if (y - ini - static_cast<float>(i) * passo > kAlturaDestino * escala || i > 2) {
      return DestinoArrasto::Nenhum;
    }
    return i == 0 ? DestinoArrasto::Motor : (i == 1 ? DestinoArrasto::Converter : DestinoArrasto::AbrirCom);
  }

  std::string PrateleiraArrasto::rotulo(DestinoArrasto d) {
    switch (d) {
    case DestinoArrasto::Motor: return "Mandar ao motor";
    case DestinoArrasto::Converter: return "Converter";
    case DestinoArrasto::AbrirCom: return "Abrir com…";
    case DestinoArrasto::Nenhum: break;
    }
    return {};
  }

  void PrateleiraArrasto::comecar() {
    m_ativo = true;
    m_sobre = DestinoArrasto::Nenhum;
  }

  void PrateleiraArrasto::cancelar() {
    m_ativo = false;
    m_sobre = DestinoArrasto::Nenhum;
  }

  void PrateleiraArrasto::sobre(DestinoArrasto d) {
    if (m_ativo) {
      m_sobre = d;
    }
  }

  PrateleiraArrasto::Resultado PrateleiraArrasto::soltar(DestinoArrasto d, const std::vector<std::string>& caminhos) {
    const bool estava = m_ativo;
    cancelar();
    if (!estava || caminhos.empty()) {
      return {};
    }
    switch (d) {
    case DestinoArrasto::Nenhum: {
      std::size_t novos = 0;
      for (const auto& c : caminhos) {
        novos += PrateleiraLista::guardar(c) ? 1 : 0;
      }
      return {true, novos == 0 ? "Já estava na prateleira." : quantos(caminhos) + " na prateleira."};
    }
    case DestinoArrasto::Motor:
    case DestinoArrasto::Converter:
      return anotarPedido(d, caminhos);
    case DestinoArrasto::AbrirCom: {
      if (!abrir) {
        return {false, "Não há como abrir arquivos aqui."};
      }
      std::size_t abertos = 0;
      for (const auto& c : caminhos) {
        abertos += abrir(c) ? 1 : 0;
      }
      return {abertos > 0, abertos > 0 ? "Abrindo " + quantos(caminhos) + "." : "Não consegui abrir."};
    }
    }
    return {};
  }

  PrateleiraArrasto::Resultado PrateleiraArrasto::anotarPedido(DestinoArrasto d,
                                                              const std::vector<std::string>& caminhos) const {
    namespace fs = std::filesystem;
    const fs::path pasta = PrateleiraLista::pastaEstado();
    std::error_code erro;
    fs::create_directories(pasta, erro);
    std::ofstream out(pasta / "prateleira-pedidos.jsonl", std::ios::app);
    if (!out) {
      return {false, "Não consegui anotar o pedido."};
    }
    const auto agora = std::chrono::duration_cast<std::chrono::seconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    for (const auto& c : caminhos) {
      out << nlohmann::json{{"destino", d == DestinoArrasto::Motor ? "motor" : "converter"},
                            {"caminho", c},
                            {"quando", agora}}
                 .dump()
          << '\n';
    }
    return {true, "Pedido anotado para " + quantos(caminhos) +
                      ". O " + (d == DestinoArrasto::Motor ? "motor" : "conversor") + " ainda não lê esta fila."};
  }

} // namespace norvald
