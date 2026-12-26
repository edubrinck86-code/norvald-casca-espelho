#include "shell/norvald/tarefas_datas.h"

#include <array>
#include <charconv>
#include <chrono>
#include <ctime>
#include <format>

namespace norvald::tarefas {
  namespace {

    using std::chrono::sys_days;
    using std::chrono::year_month_day;

    int numero(std::string_view s) {
      int v = 0;
      std::from_chars(s.data(), s.data() + s.size(), v);
      return v;
    }

    std::optional<sys_days> dias(std::string_view iso) {
      if (iso.size() < 10 || iso[4] != '-' || iso[7] != '-') {
        return std::nullopt;
      }
      const year_month_day d{std::chrono::year{numero(iso.substr(0, 4))},
                             std::chrono::month{static_cast<unsigned>(numero(iso.substr(5, 2)))},
                             std::chrono::day{static_cast<unsigned>(numero(iso.substr(8, 2)))}};
      return d.ok() ? std::optional<sys_days>(sys_days{d}) : std::nullopt;
    }

    std::string texto(const year_month_day& d) {
      return std::format("{:04}-{:02}-{:02}", static_cast<int>(d.year()), static_cast<unsigned>(d.month()),
                         static_cast<unsigned>(d.day()));
    }

  } // namespace

  std::string hojeIso() {
    const std::time_t agora = std::time(nullptr);
    std::tm tm{};
    localtime_r(&agora, &tm);
    return isoDe(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  }

  std::string isoDe(int ano, int mes, int dia) {
    if (mes < 1 || dia < 1) {
      return {};
    }
    const year_month_day d{std::chrono::year{ano}, std::chrono::month{static_cast<unsigned>(mes)},
                           std::chrono::day{static_cast<unsigned>(dia)}};
    return d.ok() ? texto(d) : std::string{};
  }

  std::string somarDias(std::string_view iso, int n) {
    const auto d = dias(iso);
    return d ? texto(year_month_day{*d + std::chrono::days{n}}) : std::string{};
  }

  int diasEntre(std::string_view a, std::string_view b) {
    const auto x = dias(a);
    const auto y = dias(b);
    return x && y ? static_cast<int>((*y - *x).count()) : 0;
  }

  int diaDaSemana(std::string_view iso) {
    const auto d = dias(iso);
    return d ? static_cast<int>(std::chrono::weekday{*d}.c_encoding()) : 0;
  }

  int anoDe(std::string_view iso) { return iso.size() >= 10 ? numero(iso.substr(0, 4)) : 0; }
  int mesDe(std::string_view iso) { return iso.size() >= 10 ? numero(iso.substr(5, 2)) : 0; }
  int diaDe(std::string_view iso) { return iso.size() >= 10 ? numero(iso.substr(8, 2)) : 0; }

  const char* nomeDoDia(int d) {
    static constexpr std::array<const char*, 7> nomes{"domingo", "segunda", "terça", "quarta",
                                                      "quinta",  "sexta",   "sábado"};
    return nomes[static_cast<std::size_t>(((d % 7) + 7) % 7)];
  }

  const char* nomeDoMes(int m) {
    static constexpr std::array<const char*, 12> nomes{"janeiro", "fevereiro", "março",    "abril",
                                                       "maio",    "junho",     "julho",    "agosto",
                                                       "setembro", "outubro",  "novembro", "dezembro"};
    return m >= 1 && m <= 12 ? nomes[static_cast<std::size_t>(m - 1)] : "";
  }

  std::string diaCurto(std::string_view iso) {
    const std::string mes = nomeDoMes(mesDe(iso));
    // "março" tem cedilha só depois da 3ª letra: cortar em 3 bytes é seguro
    return mes.empty() ? std::string{} : std::format("{} {}.", diaDe(iso), mes.substr(0, 3));
  }

  std::string rotuloData(std::string_view iso, std::string_view hoje) {
    const int n = diasEntre(hoje, iso);
    if (n == 0) return "Hoje";
    if (n == 1) return "Amanhã";
    if (n > 1 && n < 7) return nomeDoDia(diaDaSemana(iso));
    if (anoDe(iso) != anoDe(hoje)) {
      return std::format("{} {}", diaCurto(iso), anoDe(iso));
    }
    return diaCurto(iso);
  }

  std::string diaLocalDe(std::string_view s) {
    if (s.size() < 19) {
      return s.size() >= 10 ? std::string(s.substr(0, 10)) : std::string{};
    }
    std::tm tm{};
    tm.tm_year = numero(s.substr(0, 4)) - 1900;
    tm.tm_mon = numero(s.substr(5, 2)) - 1;
    tm.tm_mday = numero(s.substr(8, 2));
    tm.tm_hour = numero(s.substr(11, 2));
    tm.tm_min = numero(s.substr(14, 2));
    tm.tm_sec = numero(s.substr(17, 2));
    const std::time_t utc = timegm(&tm);
    std::tm local{};
    localtime_r(&utc, &local);
    return isoDe(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday);
  }

} // namespace norvald::tarefas
