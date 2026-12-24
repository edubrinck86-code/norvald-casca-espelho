#include "shell/norvald/teste_microfone.h"

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace norvald {

  TesteMicrofone::TesteMicrofone(Executor executor, std::string arquivo)
      : m_executor(std::move(executor)), m_arquivo(std::move(arquivo)) {}

  std::string TesteMicrofone::arquivoPadrao() {
    const char* run = std::getenv("XDG_RUNTIME_DIR");
    return std::string(run != nullptr && *run != '\0' ? run : "/tmp") + "/norvald-teste-microfone.wav";
  }

  std::vector<std::string> TesteMicrofone::comandoGravar(const std::string& arquivo) {
    // o pw-record não tem duração: o timeout manda INT e ele fecha o arquivo direito (sai com 124)
    return {"timeout", "-s", "INT", std::to_string(kSegundos), "pw-record", "--channels", "1", arquivo};
  }

  std::vector<std::string> TesteMicrofone::comandoTocar(const std::string& arquivo) { return {"pw-play", arquivo}; }

  void TesteMicrofone::mudar(Fase f) {
    m_fase = f;
    if (m_aoMudar) {
      m_aoMudar();
    }
  }

  bool TesteMicrofone::iniciar(std::function<void()> aoMudar) {
    if (m_fase != Fase::Parado) {
      return false;
    }
    m_aoMudar = std::move(aoMudar);
    m_erro.clear();
    mudar(Fase::Gravando);
    m_executor(comandoGravar(m_arquivo), [this](int codigo) {
      // 124 = o timeout encerrou a gravação no tempo, que é o caminho normal
      if (codigo != 0 && codigo != 124) {
        m_erro = codigo == 127 ? "O PipeWire não está instalado" : "Não consegui gravar do microfone";
        mudar(Fase::Parado);
        return;
      }
      mudar(Fase::Tocando);
      m_executor(comandoTocar(m_arquivo), [this](int tocou) {
        if (tocou != 0) {
          m_erro = "Gravei, mas não consegui tocar";
        }
        std::remove(m_arquivo.c_str());
        mudar(Fase::Parado);
      });
    });
    return true;
  }

} // namespace norvald
