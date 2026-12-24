#include "shell/norvald/economia_bateria.h"

#include "dbus/power/power_profiles_service.h"
#include "dbus/upower/upower_service.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace norvald {

  namespace {
    constexpr const char* kEconomia = "power-saver";
  }

  std::string EconomiaBateria::caminhoPadrao() {
    const char* home = std::getenv("HOME");
    return std::string(home != nullptr ? home : "") + "/.config/norvald/energia.json";
  }

  bool EconomiaBateria::lerAtiva(const std::string& arquivo) {
    std::ifstream f(arquivo);
    if (!f) return false;
    const auto j = nlohmann::json::parse(f, nullptr, false);
    return j.is_object() && j.value("economia_automatica", false);
  }

  bool EconomiaBateria::gravarAtiva(bool ativa, const std::string& arquivo) {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(arquivo).parent_path(), ec);
    // preserva outras chaves que o arquivo venha a ter
    nlohmann::json j = nlohmann::json::object();
    if (std::ifstream f(arquivo); f) {
      auto lido = nlohmann::json::parse(f, nullptr, false);
      if (lido.is_object()) j = std::move(lido);
    }
    j["economia_automatica"] = ativa;
    std::ofstream o(arquivo, std::ios::trunc);
    o << j.dump(2) << "\n";
    return static_cast<bool>(o);
  }

  std::optional<std::string> EconomiaBateria::decidir(const Entrada& e) {
    const bool baixa = e.presente && e.naBateria && e.percentual <= kLimite;
    // carregou ou subiu acima do limite: a recusa acaba
    if (!baixa) m_recusou = false;

    if (m_forcou) {
      if (e.perfilAtivo == kEconomia) {
        m_confirmou = true;
      } else if (m_confirmou) {
        // estava em Economia e saiu: foi a pessoa
        m_forcou = false;
        m_recusou = true;
        m_anterior.clear();
        return std::nullopt;
      }
      if (!e.ativa || !e.presente || !e.naBateria) {
        m_forcou = false;
        m_confirmou = false;
        auto volta = std::move(m_anterior);
        m_anterior.clear();
        if (volta.empty() || e.perfilAtivo != kEconomia) return std::nullopt;
        return volta;
      }
      return std::nullopt;
    }

    if (e.ativa && baixa && !m_recusou && e.temEconomia && e.perfilAtivo != kEconomia) {
      m_forcou = true;
      m_confirmou = false;
      m_anterior = e.perfilAtivo;
      return std::string(kEconomia);
    }
    return std::nullopt;
  }

  void EconomiaBateria::avaliar(const UPowerService& upower, PowerProfilesService& perfis) {
    const auto& st = upower.state();
    Entrada e;
    e.ativa = lerAtiva();
    e.presente = st.isPresent;
    e.naBateria = st.onBattery;
    e.percentual = st.percentage;
    e.perfilAtivo = perfis.activeProfile();
    for (const auto& p : perfis.profiles()) {
      if (p == kEconomia) e.temEconomia = true;
    }
    if (const auto novo = decidir(e); novo.has_value()) {
      (void)perfis.setActiveProfile(*novo);
    }
  }

} // namespace norvald
