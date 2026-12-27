#include "shell/norvald/prateleira_arrasto.h"

#include "shell/norvald/prateleira_lista.h"

#include <filesystem>

namespace norvald {

  bool& arrastoNoPainel() {
    static bool dentro = false;
    return dentro;
  }

  float PrateleiraArrasto::alturaDestino(float alturaPainel, float escala) {
    constexpr auto n = static_cast<float>(kDestinos.size());
    return (alturaPainel - (kTopo + kBase + (n - 1.0F) * kGap) * escala) / n;
  }

  DestinoArrasto PrateleiraArrasto::destinoEm(float y, float alturaPainel, float escala) {
    const float altura = alturaDestino(alturaPainel, escala);
    const float dentro = y - kTopo * escala;
    const float passo = altura + kGap * escala;
    if (dentro < 0.0F || altura <= 0.0F) {
      return DestinoArrasto::Nenhum;
    }
    const auto i = static_cast<std::size_t>(dentro / passo);
    // o vão entre dois destinos não é de nenhum
    if (i >= kDestinos.size() || dentro - static_cast<float>(i) * passo > altura) {
      return DestinoArrasto::Nenhum;
    }
    return kDestinos[i];
  }

  std::string PrateleiraArrasto::rotulo(DestinoArrasto d) {
    switch (d) {
    case DestinoArrasto::Secretaria: return "Secretária";
    case DestinoArrasto::Email: return "E-mail";
    case DestinoArrasto::Pdf: return "Virar PDF";
    case DestinoArrasto::GuardarEm: return "Guardar em…";
    case DestinoArrasto::Nenhum: break;
    }
    return {};
  }

  const char* PrateleiraArrasto::glifo(DestinoArrasto d) {
    switch (d) {
    case DestinoArrasto::Secretaria: return "message-2";
    case DestinoArrasto::Email: return "mail";
    case DestinoArrasto::Pdf: return "file-type-pdf";
    case DestinoArrasto::GuardarEm:
    case DestinoArrasto::Nenhum: break;
    }
    return "folder";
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
    if (d != DestinoArrasto::Nenhum) {
      return fazer ? fazer(d, caminhos) : Resultado{};
    }
    std::size_t novos = 0;
    for (const auto& c : caminhos) {
      novos += PrateleiraLista::guardar(c) ? 1 : 0;
    }
    return {true, novos == 0 ? "Já estava em Guardados."
                : caminhos.size() == 1 ? std::filesystem::path(caminhos.front()).filename().string() + " ficou em Guardados."
                                       : std::to_string(novos) + " arquivos em Guardados."};
  }

} // namespace norvald
