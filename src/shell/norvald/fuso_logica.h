#pragma once

// Conta dos relógios de fuso da ficha do clima: hora na cidade, diferença para o local, virada do dia e dia/noite.

#include <array>
#include <chrono>
#include <optional>
#include <string>

namespace norvald {

  struct CidadeDoFuso {
    const char* nome;
    const char* zona; // IANA
    double latitude;  // para saber se lá é dia ou noite
    double longitude;
  };

  // lista única das cidades; quando virar configuração, é só esta que passa a vir do config
  inline constexpr std::array<CidadeDoFuso, 4> kCidadesPadrao = {{
      {"Lisboa", "Europe/Lisbon", 38.72, -9.14},
      {"Londres", "Europe/London", 51.51, -0.13},
      {"Nova York", "America/New_York", 40.71, -74.01},
      {"Pequim", "Asia/Shanghai", 39.90, 116.41},
  }};

  struct LeituraDoFuso {
    int hora = 0;
    int minuto = 0;
    int diferencaMin = 0; // cidade menos local
    int dias = 0;         // -1 ontem, 0 hoje, +1 amanhã (em relação à data local)
    bool dia = true;
  };

  // nullopt se o sistema não conhece a zona
  std::optional<LeituraDoFuso> lerFuso(const CidadeDoFuso& cidade, const std::chrono::time_zone& local,
                                       std::chrono::system_clock::time_point agora);

  std::string textoHora(const LeituraDoFuso& l);   // "09:05"
  std::string textoRelacao(const LeituraDoFuso& l); // "+3 h", "−2 h 30 · ontem", "mesma hora"

} // namespace norvald
