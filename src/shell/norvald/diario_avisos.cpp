#include "shell/norvald/diario_avisos.h"

#include "shell/norvald/tarefas_frase.h"

#include <algorithm>
#include <cctype>
#include <fcntl.h>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace norvald {

  namespace {
    namespace fs = std::filesystem;
    constexpr std::size_t kVivos = 500;

    std::chrono::local_seconds local(DiarioDeAvisos::Agora t) {
      return std::chrono::floor<std::chrono::seconds>(std::chrono::current_zone()->to_local(t));
    }

    std::vector<std::string> palavras(const std::string& s) {
      std::vector<std::string> saida(1);
      for (const char c : s) {
        if (std::isalnum(static_cast<unsigned char>(c)) != 0) {
          saida.back() += c;
        } else if (!saida.back().empty()) {
          saida.emplace_back();
        }
      }
      if (saida.back().empty()) {
        saida.pop_back();
      }
      return saida;
    }

    std::optional<std::chrono::sys_days> diaDoArquivo(const std::string& nome) {
      int a = 0;
      unsigned m = 0;
      unsigned d = 0;
      char resto = 0;
      if (nome.size() != 16 || std::sscanf(nome.c_str(), "%4d-%2u-%2u.json%c", &a, &m, &d, &resto) != 4 || resto != 'l') {
        return std::nullopt;
      }
      const std::chrono::year_month_day x{std::chrono::year(a), std::chrono::month(m), std::chrono::day(d)};
      return x.ok() ? std::optional(std::chrono::sys_days(x)) : std::nullopt;
    }

    const char* nome(MarcoDoAviso m) {
      switch (m) {
      case MarcoDoAviso::Chegou: return "chegou";
      case MarcoDoAviso::Abriu: return "abriu";
      case MarcoDoAviso::Respondeu: return "respondeu";
      case MarcoDoAviso::Dispensou: return "dispensou";
      case MarcoDoAviso::Expirou: return "expirou";
      case MarcoDoAviso::AppRetirou: return "app retirou";
      }
      return "";
    }
  } // namespace

  MarcasDoAviso marcasDoAviso(std::string_view texto) {
    const auto s = tarefas::semAcento(texto);
    const auto ps = palavras(s);
    MarcasDoAviso m;
    m.urgente = std::ranges::any_of(ps, [](const auto& p) { return p == "urgente" || p == "urgencia"; });
    m.up = !ps.empty() && std::ranges::all_of(ps, [](const auto& p) { return p == "up"; });
    m.pergunta = s.find('?') != std::string::npos;
    m.numero = std::ranges::any_of(s, [](char c) { return c >= '0' && c <= '9'; });
    return m;
  }

  std::string quemDoAviso(const Notification& aviso) {
    const auto app = tarefas::semAcento(aviso.appName + " " + aviso.desktopEntry.value_or(""));
    if (app.find("whatsapp") == std::string::npos && app.find("norvald-email") == std::string::npos) {
      return {};
    }
    return aviso.summary;
  }

  void DiarioDeAvisos::anotar(
      const Notification& aviso, MarcoDoAviso marco, bool naoPerturbe, Agora agora, const std::string& nivel,
      const std::string& motivo
  ) {
    nlohmann::json j{{"hora", std::format("{:%Y-%m-%dT%H:%M:%S}", local(agora))}, {"marco", nome(marco)}};
    const auto it = std::ranges::find(m_vivos, aviso.id, &Vivo::id);
    if (marco == MarcoDoAviso::Chegou) {
      // o número do aviso recomeça quando a casca reinicia; a hora junto deixa a chave única
      const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(agora.time_since_epoch()).count();
      Vivo v{aviso.id, std::format("{}-{}", ms, aviso.id), agora, false};
      j["aviso"] = v.chave;
      j["app"] = aviso.appName;
      j["quem"] = quemDoAviso(aviso);
      j["da_casca"] = aviso.origin == NotificationOrigin::Internal;
      j["critico"] = aviso.urgency == Urgency::Critical;
      j["nao_perturbe"] = naoPerturbe;
      j["letras"] = aviso.body.size();
      const auto m = marcasDoAviso(aviso.body);
      j["urgente"] = m.urgente;
      j["up"] = m.up;
      j["pergunta"] = m.pergunta;
      j["numero"] = m.numero;
      if (!nivel.empty()) {
        j["nivel"] = nivel;
        j["motivo"] = motivo;
      }
      if (it != m_vivos.end()) {
        m_vivos.erase(it);
      }
      m_vivos.push_back(std::move(v));
      if (m_vivos.size() > kVivos) {
        m_vivos.pop_front();
      }
    } else {
      // abrir também fecha o aviso: o fechamento que vem atrás não é "dispensou"
      if (it == m_vivos.end() || (it->agiu && marco != MarcoDoAviso::Abriu && marco != MarcoDoAviso::Respondeu)) {
        return;
      }
      it->agiu = it->agiu || marco == MarcoDoAviso::Abriu || marco == MarcoDoAviso::Respondeu;
      j["aviso"] = it->chave;
      j["segundos"] = std::chrono::duration_cast<std::chrono::seconds>(agora - it->chegou).count();
    }
    escrever(j.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) + "\n", agora);
  }

  void DiarioDeAvisos::escrever(const std::string& linha, Agora agora) {
    const std::chrono::year_month_day hoje{std::chrono::floor<std::chrono::days>(local(agora))};
    const auto dia = std::format("{:%Y-%m-%d}", std::chrono::sys_days(hoje));
    std::error_code ec;
    if (dia != m_dia) {
      fs::create_directories(m_pasta, ec);
      fs::permissions(m_pasta, fs::perms::owner_all, ec);
      faxina(hoje);
      m_dia = dia;
    }
    const int fd = ::open((m_pasta / (dia + ".jsonl")).c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) {
      return; // sem diário o aviso continua aparecendo: anotar nunca atrapalha
    }
    [[maybe_unused]] const auto n = ::write(fd, linha.data(), linha.size());
    ::close(fd);
  }

  void DiarioDeAvisos::faxina(std::chrono::year_month_day hoje) const {
    std::error_code ec;
    std::vector<fs::path> velhos;
    for (fs::directory_iterator it(m_pasta, ec), fim; !ec && it != fim; it.increment(ec)) {
      // só o que tem o nome de um dia do diário: outro arquivo na pasta não é meu
      if (const auto d = diaDoArquivo(it->path().filename().string());
          d && std::chrono::sys_days(hoje) - *d > std::chrono::days(kDiasGuardados)) {
        velhos.push_back(it->path());
      }
    }
    for (const auto& p : velhos) {
      fs::remove(p, ec);
    }
  }

} // namespace norvald
