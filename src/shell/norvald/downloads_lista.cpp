#include "shell/norvald/downloads_lista.h"

#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <ctime>
#include <format>
#include <set>

namespace fs = std::filesystem;

namespace norvald {

  namespace {
    std::string minusculo(std::string t) {
      std::ranges::transform(t, t.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return t;
    }

    bool nomeDeCaptura(const std::string& nome) {
      const auto n = minusculo(nome);
      return n.starts_with("screenshot") || n.starts_with("captura");
    }

    void juntar(const fs::path& pasta, bool soCapturas, std::vector<ItemRecente>& saida) {
      std::error_code erro;
      for (fs::directory_iterator it(pasta, fs::directory_options::skip_permission_denied, erro), fim; !erro && it != fim;
           it.increment(erro)) {
        const std::string nome = it->path().filename().string();
        struct stat st{};
        if (nome.starts_with('.') || ::stat(it->path().c_str(), &st) != 0 || !S_ISREG(st.st_mode)) {
          continue;
        }
        ItemRecente x{.caminho = it->path(), .nome = nome, .tamanho = static_cast<std::uintmax_t>(st.st_size),
                      // quando chegou aqui, não a data que o site gravou no arquivo
                      .quando = std::chrono::system_clock::from_time_t(st.st_ctime), .captura = nomeDeCaptura(nome)};
        if (soCapturas && !x.captura) {
          continue;
        }
        const auto ext = it->path().extension();
        if (ext == ".crdownload" || ext == ".part") {
          x.baixando = true;
          x.nome = it->path().stem().string();
        }
        saida.push_back(std::move(x));
      }
    }
  } // namespace

  std::vector<ItemRecente> itensRecentes(const fs::path& downloads, const fs::path& imagens, std::size_t quantos) {
    std::vector<ItemRecente> todos;
    juntar(downloads, false, todos);
    juntar(imagens, true, todos);
    juntar(imagens / "Capturas de tela", true, todos);
    // o navegador reserva o nome final com um arquivo vazio enquanto baixa
    std::set<std::string> chegando;
    for (const auto& x : todos) {
      if (x.baixando) chegando.insert(x.nome);
    }
    std::erase_if(todos, [&](const ItemRecente& x) { return !x.baixando && x.tamanho == 0 && chegando.contains(x.nome); });
    std::ranges::sort(todos, [](const ItemRecente& a, const ItemRecente& b) {
      if (a.baixando != b.baixando) return a.baixando;
      return a.quando != b.quando ? a.quando > b.quando : a.nome < b.nome;
    });
    if (todos.size() > quantos) {
      todos.resize(quantos);
    }
    return todos;
  }

  std::string haQuanto(std::chrono::system_clock::time_point quando, std::chrono::system_clock::time_point agora) {
    using namespace std::chrono;
    const auto min = duration_cast<minutes>(agora - quando).count();
    if (min < 1) return "agora";
    if (min < 60) return std::format("há {} min", min);
    const auto partes = [](system_clock::time_point t) {
      const std::time_t s = system_clock::to_time_t(t);
      std::tm out{};
      localtime_r(&s, &out);
      return out;
    };
    const auto dia = [](const std::tm& t) { return sys_days{year{t.tm_year + 1900} / (t.tm_mon + 1) / t.tm_mday}; };
    const std::tm q = partes(quando);
    const auto dias = (dia(partes(agora)) - dia(q)).count();
    if (dias == 0) return std::format("há {} h", min / 60);
    if (dias == 1) return "ontem";
    return std::format("{:02}/{:02}", q.tm_mday, q.tm_mon + 1);
  }

  std::string tamanhoCurto(std::uintmax_t bytes) {
    if (bytes < 1000) return std::format("{} B", bytes);
    double v = static_cast<double>(bytes) / 1000.0;
    for (const char* unidade : {"kB", "MB"}) {
      if (v < 1000.0) return std::format("{:.0f} {}", v, unidade);
      v /= 1000.0;
    }
    auto t = std::format("{:.1f} GB", v);
    std::ranges::replace(t, '.', ',');
    return t;
  }

} // namespace norvald
