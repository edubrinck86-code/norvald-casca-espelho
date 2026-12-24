#include "shell/norvald/data_hora.h"

#include "core/deferred_call.h"
#include "system/process.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>

namespace norvald {

  namespace {

    std::string minusculo(std::string_view s) {
      std::string r(s);
      for (auto& c : r) {
        if (c == '_' || c == '/') c = ' ';
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      }
      return r;
    }

    // tira os acentos do português (UTF-8, 2 bytes) para "sao" achar "Sao"; o nome do fuso já é ASCII
    std::string semAcento(std::string_view s) {
      static constexpr std::pair<std::string_view, char> mapa[] = {
          {"á", 'a'}, {"à", 'a'}, {"ã", 'a'}, {"â", 'a'}, {"é", 'e'}, {"ê", 'e'}, {"í", 'i'}, {"ó", 'o'},
          {"ô", 'o'}, {"õ", 'o'}, {"ú", 'u'}, {"ç", 'c'}, {"Á", 'a'}, {"É", 'e'}, {"Ó", 'o'}, {"Ç", 'c'}};
      std::string r;
      for (size_t i = 0; i < s.size();) {
        bool achou = false;
        for (const auto& [de, para] : mapa) {
          if (s.compare(i, de.size(), de) == 0) {
            r += para;
            i += de.size();
            achou = true;
            break;
          }
        }
        if (!achou) r += s[i++];
      }
      return r;
    }

    std::vector<std::string> palavras(const std::string& s) {
      std::vector<std::string> r;
      std::istringstream in(s);
      for (std::string w; in >> w;) r.push_back(w);
      return r;
    }

  } // namespace

  EstadoDataHora DataHora::interpretarShow(std::string_view texto) {
    EstadoDataHora e;
    std::istringstream in{std::string(texto)};
    for (std::string l; std::getline(in, l);) {
      const auto eq = l.find('=');
      if (eq == std::string::npos) continue;
      const std::string k = l.substr(0, eq);
      const std::string v = l.substr(eq + 1);
      if (k == "Timezone") {
        e.fuso = v;
        e.lido = true;
      } else if (k == "CanNTP") {
        e.ntpDisponivel = v == "yes";
      } else if (k == "NTP") {
        e.ntpLigado = v == "yes";
      } else if (k == "NTPSynchronized") {
        e.sincronizado = v == "yes";
      }
    }
    return e;
  }

  std::vector<std::string> DataHora::interpretarFusos(std::string_view texto) {
    std::vector<std::string> r;
    std::istringstream in{std::string(texto)};
    for (std::string l; std::getline(in, l);) {
      while (!l.empty() && std::isspace(static_cast<unsigned char>(l.back()))) l.pop_back();
      if (!l.empty()) r.push_back(l);
    }
    return r;
  }

  std::vector<std::string> DataHora::filtrarFusos(const std::vector<std::string>& fusos, std::string_view busca, size_t limite) {
    const auto termos = palavras(minusculo(semAcento(busca)));
    std::vector<std::string> r;
    if (termos.empty()) return r;
    for (const auto& f : fusos) {
      const std::string alvo = minusculo(f);
      if (std::ranges::all_of(termos, [&](const std::string& t) { return alvo.find(t) != std::string::npos; })) {
        r.push_back(f);
        if (r.size() >= limite) break;
      }
    }
    return r;
  }

  std::string DataHora::nomeDoFuso(std::string_view fuso) {
    const auto barra = fuso.rfind('/');
    std::string cidade(barra == std::string_view::npos ? fuso : fuso.substr(barra + 1));
    std::ranges::replace(cidade, '_', ' ');
    if (barra == std::string_view::npos) return cidade;
    return cidade + " (" + std::string(fuso.substr(0, barra)) + ")";
  }

  std::string DataHora::formatoRelogio(bool h24) {
    return h24 ? "{:%H:%M  •  %a, %e de %b}" : "{:%I:%M %p  •  %a, %e de %b}";
  }

  bool DataHora::e24h(std::string_view formato) {
    // %H, %k, %R e %T são de 24 h; %I, %l e %p são de 12 h; sem nenhum, vale 24 h
    if (formato.find("%I") != std::string_view::npos || formato.find("%l") != std::string_view::npos ||
        formato.find("%p") != std::string_view::npos) {
      return false;
    }
    return true;
  }

  std::vector<std::string> DataHora::comandoFuso(const std::string& fuso) {
    return {"busctl", "--allow-interactive-authorization=true", "call", "org.freedesktop.timedate1",
            "/org/freedesktop/timedate1", "org.freedesktop.timedate1", "SetTimezone", "sb", fuso, "true"};
  }

  std::vector<std::string> DataHora::comandoNtp(bool ligar) {
    return {"busctl", "--allow-interactive-authorization=true", "call", "org.freedesktop.timedate1",
            "/org/freedesktop/timedate1", "org.freedesktop.timedate1", "SetNTP", "bb", ligar ? "true" : "false", "true"};
  }

  void DataHora::saidaDe(const std::vector<std::string>& comando, std::function<void(std::string)> pronto) {
    process::RunCallbacks cb;
    cb.onExit = [pronto](process::RunResult r) {
      DeferredCall::callLater([pronto, texto = r ? std::move(r.out) : std::string{}] { pronto(texto); });
    };
    if (!process::runAsync(comando, std::move(cb))) DeferredCall::callLater([pronto] { pronto({}); });
  }

  void DataHora::ler(std::function<void(EstadoDataHora)> pronto) {
    saidaDe({"timedatectl", "show"}, [pronto = std::move(pronto)](const std::string& t) { pronto(interpretarShow(t)); });
  }

  void DataHora::listarFusos(std::function<void(std::vector<std::string>)> pronto) {
    saidaDe({"timedatectl", "list-timezones"},
            [pronto = std::move(pronto)](const std::string& t) { pronto(interpretarFusos(t)); });
  }

  void DataHora::aplicar(const std::vector<std::string>& comando, std::function<void(bool, std::string)> aoTerminar) {
    process::RunCallbacks cb;
    cb.onExit = [aoTerminar](process::RunResult r) {
      if (aoTerminar) aoTerminar(static_cast<bool>(r), r.err);
    };
    if (!process::runAsync(comando, std::move(cb)) && aoTerminar) aoTerminar(false, "não foi possível iniciar o comando");
  }

} // namespace norvald
