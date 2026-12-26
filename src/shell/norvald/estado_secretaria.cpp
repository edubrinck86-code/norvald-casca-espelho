#include "shell/norvald/estado_secretaria.h"

#include "core/files/file_watcher.h"

#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>

namespace norvald {

  FichaSecretaria lerFichaSecretaria(const std::string& texto) {
    FichaSecretaria f;
    const auto j = nlohmann::json::parse(texto, nullptr, false);
    if (!j.is_object()) {
      return f;
    }
    const auto campo = [&](const char* nome) {
      const auto it = j.find(nome);
      return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
    };
    const auto estado = campo("estado");
    f.estado = estado == "trabalhando" ? EstadoDela::Trabalhando
        : estado == "espera"           ? EstadoDela::Espera
        : estado == "terminou"         ? EstadoDela::Terminou
                                       : EstadoDela::Parada;
    f.titulo = campo("titulo");
    f.detalhe = campo("detalhe");
    if (const auto it = j.find("pid"); it != j.end() && it->is_number_integer()) {
      f.pid = it->get<int>();
    }
    return f;
  }

  EstadoSecretaria& EstadoSecretaria::instancia() {
    static EstadoSecretaria unica;
    return unica;
  }

  void EstadoSecretaria::ligar(FileWatcher& vigia, std::function<void()> aoMudar) {
    const char* pasta = std::getenv("XDG_RUNTIME_DIR");
    if (pasta == nullptr || *pasta == '\0') {
      return;
    }
    m_aoMudar = std::move(aoMudar);
    m_caminho = std::string(pasta) + "/norvald-secretaria.json";
    vigia.watch(m_caminho, [this] { reler(); }, FileWatcher::WatchTrigger::WriteCompleted);
    reler();
  }

  void EstadoSecretaria::reler() {
    std::ifstream arq(m_caminho);
    const auto nova = lerFichaSecretaria({std::istreambuf_iterator<char>(arq), {}});
    if (nova == m_ficha) {
      return;
    }
    m_ficha = nova;
    if (m_aoMudar) {
      m_aoMudar();
    }
  }

  FichaSecretaria EstadoSecretaria::atual() const {
    if (m_ficha.pid <= 0 || (kill(m_ficha.pid, 0) != 0 && errno == ESRCH)) {
      return {};
    }
    return m_ficha;
  }

} // namespace norvald
