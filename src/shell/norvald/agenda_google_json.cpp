#include "shell/norvald/agenda_google_json.h"

#include "net/uri.h"

#include <charconv>

namespace norvald::agenda {

  using std::chrono::days;
  using std::chrono::minutes;

  namespace {
    constexpr std::string_view kBase = "https://www.googleapis.com/calendar/v3/calendars/";
    constexpr std::string_view kSemConvite = "sendUpdates=none";

    std::string evento(std::string_view agendaId, std::string_view eventoId) {
      return std::string(kBase) + uri::encodeComponent(agendaId) + "/events/" + uri::encodeComponent(eventoId);
    }

    // início e fim; `limpar` manda null no campo do outro tipo (um PATCH que troca hora por dia precisa disso)
    void porQuando(nlohmann::json& j, const Rascunho& r, Fuso fuso, bool limpar) {
      const auto ponta = [&](Instante t) {
        nlohmann::json n;
        if (r.diaInteiro) {
          n["date"] = isoData(paraLocal(fuso, t).dia);
          if (limpar) {
            n["dateTime"] = nullptr;
            n["timeZone"] = nullptr;
          }
        } else {
          n["dateTime"] = rfc3339(fuso, t);
          n["timeZone"] = std::string(fuso->name());
          if (limpar) {
            n["date"] = nullptr;
          }
        }
        return n;
      };
      j["start"] = ponta(r.inicio);
      j["end"] = ponta(r.fim);
    }
  } // namespace

  std::string urlDosEventos(std::string_view agendaId) {
    return std::string(kBase) + uri::encodeComponent(agendaId) + "/events?" + std::string(kSemConvite);
  }

  std::string urlDoEvento(std::string_view agendaId, std::string_view eventoId) {
    return evento(agendaId, eventoId) + "?" + std::string(kSemConvite);
  }

  std::string urlDeMover(std::string_view agendaId, std::string_view eventoId, std::string_view destino) {
    return evento(agendaId, eventoId) + "/move?destination=" + uri::encodeComponent(destino) + "&"
        + std::string(kSemConvite);
  }

  std::string urlDeLer(std::string_view agendaId, std::string_view eventoId) { return evento(agendaId, eventoId); }

  nlohmann::json corpoDeCriar(const Rascunho& r, Fuso fuso) {
    nlohmann::json j;
    j["summary"] = r.titulo;
    if (!r.local.empty()) {
      j["location"] = r.local;
    }
    if (!r.descricao.empty()) {
      j["description"] = r.descricao;
    }
    porQuando(j, r, fuso, false);
    return j;
  }

  nlohmann::json corpoDeAlterar(const Rascunho& antes, const Rascunho& depois, Fuso fuso) {
    nlohmann::json j = nlohmann::json::object();
    if (antes.titulo != depois.titulo) {
      j["summary"] = depois.titulo;
    }
    if (antes.local != depois.local) {
      j["location"] = depois.local;
    }
    if (antes.descricao != depois.descricao) {
      j["description"] = depois.descricao;
    }
    if (antes.inicio != depois.inicio || antes.fim != depois.fim || antes.diaInteiro != depois.diaInteiro) {
      porQuando(j, depois, fuso, true);
    }
    return j;
  }

  bool serieAceita(const Rascunho& antes, const Rascunho& depois, Fuso fuso) {
    if (antes.agendaId != depois.agendaId || antes.diaInteiro != depois.diaInteiro) {
      return false;
    }
    if (antes.diaInteiro) {
      return antes.inicio == depois.inicio;
    }
    return paraLocal(fuso, antes.inicio).dia == paraLocal(fuso, depois.inicio).dia;
  }

  namespace {
    // "2026-12-02T15:00:00-03:00" → instante
    std::optional<Instante> deRfc3339(std::string_view s) {
      if (s.size() < 19) {
        return std::nullopt;
      }
      const auto num = [&](std::size_t i, std::size_t n) {
        int v = 0;
        std::from_chars(s.data() + i, s.data() + i + n, v);
        return v;
      };
      const auto d = deIsoData(s.substr(0, 10));
      if (!d) {
        return std::nullopt;
      }
      Instante t{d->time_since_epoch() + std::chrono::hours(num(11, 2)) + minutes(num(14, 2))};
      const auto z = s.find_first_of("+-", 19);
      if (z != std::string_view::npos && z + 6 <= s.size()) {
        const int desvio = num(z + 1, 2) * 60 + num(z + 4, 2);
        t -= minutes(s[z] == '+' ? desvio : -desvio);
      }
      return t;
    }
  } // namespace

  std::optional<nlohmann::json>
  corpoDaSerie(const nlohmann::json& mestre, const Rascunho& antes, const Rascunho& depois, Fuso fuso) {
    if (!serieAceita(antes, depois, fuso)) {
      return std::nullopt;
    }
    nlohmann::json j = corpoDeAlterar(antes, depois, fuso);
    if (!j.contains("start")) {
      return j;
    }
    j.erase("start");
    j.erase("end");
    const auto inicio = mestre.find("start");
    if (inicio == mestre.end()) {
      return std::nullopt;
    }
    if (depois.diaInteiro) {
      // mudou só a duração em dias
      const auto d = inicio->find("date");
      const auto primeiro = d != inicio->end() && d->is_string() ? deIsoData(d->get<std::string>()) : std::nullopt;
      if (!primeiro) {
        return std::nullopt;
      }
      const auto quantos = paraLocal(fuso, depois.fim).dia - paraLocal(fuso, depois.inicio).dia;
      j["start"] = {{"date", isoData(*primeiro)}};
      j["end"] = {{"date", isoData(*primeiro + quantos)}};
      return j;
    }
    const auto dt = inicio->find("dateTime");
    const auto base = dt != inicio->end() && dt->is_string() ? deRfc3339(dt->get<std::string>()) : std::nullopt;
    if (!base) {
      return std::nullopt;
    }
    Fuso daSerie = fuso;
    if (const auto tz = inicio->find("timeZone"); tz != inicio->end() && tz->is_string()) {
      try {
        daSerie = std::chrono::locate_zone(tz->get<std::string>());
      } catch (const std::runtime_error&) {
      }
    }
    const int desloca = paraLocal(fuso, depois.inicio).minuto - paraLocal(fuso, antes.inicio).minuto;
    const auto m = paraLocal(daSerie, *base);
    const Instante novo = paraInstante(daSerie, m.dia, m.minuto + desloca);
    const Instante fim = novo + (depois.fim - depois.inicio);
    j["start"] = {{"dateTime", rfc3339(daSerie, novo)}, {"timeZone", std::string(daSerie->name())}};
    j["end"] = {{"dateTime", rfc3339(daSerie, fim)}, {"timeZone", std::string(daSerie->name())}};
    return j;
  }

  std::string semHtml(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size();) {
      if (s[i] == '<') {
        const auto f = s.find('>', i);
        const auto tag = f == std::string_view::npos ? std::string_view{} : s.substr(i + 1, f - i - 1);
        // "a < b" não é marca
        if (!tag.empty() && (tag[0] == '/' || (tag[0] >= 'a' && tag[0] <= 'z') || (tag[0] >= 'A' && tag[0] <= 'Z'))) {
          if (tag.starts_with("br") || tag == "/p" || tag == "/li") {
            out += '\n';
          }
          i = f + 1;
          continue;
        }
      }
      if (s[i] == '&') {
        const auto resto = s.substr(i);
        const auto trocar = [&](std::string_view de, char para) {
          if (!resto.starts_with(de)) {
            return false;
          }
          out += para;
          i += de.size();
          return true;
        };
        if (trocar("&amp;", '&') || trocar("&lt;", '<') || trocar("&gt;", '>') || trocar("&quot;", '"')
            || trocar("&#39;", '\'') || trocar("&nbsp;", ' ')) {
          continue;
        }
      }
      out += s[i++];
    }
    while (!out.empty() && (out.back() == '\n' || out.back() == ' ')) {
      out.pop_back();
    }
    return out;
  }

} // namespace norvald::agenda
