#include "shell/norvald/ilha_apps_leitura.h"

#include "core/deferred_call.h"
#include "system/process.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>

namespace norvald::ilha {

  namespace {
    constexpr std::size_t kTeto = 4 * 1024 * 1024;

    std::string arquivoDoCorreio() {
      const char* pasta = std::getenv("XDG_RUNTIME_DIR");
      return pasta != nullptr && *pasta != '\0' ? std::string(pasta) + "/norvald-email.json" : std::string{};
    }

    Correio correioAgora() {
      const auto caminho = arquivoDoCorreio();
      std::error_code ec;
      if (caminho.empty() || !std::filesystem::is_regular_file(caminho, ec)
          || std::filesystem::file_size(caminho, ec) > 256 * 1024) {
        return {};
      }
      std::ifstream f(caminho, std::ios::binary);
      return lerCorreio(std::string{std::istreambuf_iterator<char>(f), {}});
    }
  } // namespace

  LeituraDosApps::LeituraDosApps(std::function<void()> aoMudar) : m_aoMudar(std::move(aoMudar)) {}
  LeituraDosApps::~LeituraDosApps() { *m_vivo = false; }

  void LeituraDosApps::pedir(const std::string& pedido, std::function<void(bool, const std::string&)> volta) {
    // o fim chega noutra linha de execução; tudo o que é da página volta para o laço principal
    const bool foi = process::runAsync(
        std::vector<std::string>{"norvald-tarefas", "--porta", pedido},
        process::RunCallbacks{
            .onExit =
                [vivo = m_vivo, volta](process::RunResult r) {
                  DeferredCall::callLater([vivo, volta, certo = static_cast<bool>(r), saida = std::move(r.out)] {
                    if (*vivo) {
                      volta(certo, saida);
                    }
                  });
                }
        },
        process::RunOptions{.timeout = std::chrono::seconds{20}, .maxOutputBytes = kTeto}
    );
    if (!foi) {
      DeferredCall::callLater([vivo = m_vivo, volta] {
        if (*vivo) {
          volta(false, {});
        }
      });
    }
  }

  void LeituraDosApps::assentar() {
    for (auto& t : m_tarefas.todas) {
      t.agora = false;
    }
  }

  void LeituraDosApps::atualizar() {
    m_correio = correioAgora();
    if (!m_lendo && m_marcando == 0) {
      lerTarefasDoApp();
    }
  }

  void LeituraDosApps::lerTarefasDoApp() {
    m_lendo = true;
    pedir(R"({"botao":"tarefas_ver"})", [this, vez = m_vez](bool, const std::string& saida) {
      m_lendo = false;
      if (vez == m_vez) {
        auto novas = lerTarefas(saida);
        if (novas.certo) {
          m_recado.clear();
          for (const auto& t : m_tarefas.todas) { // feita aqui fica à vista, para dar para voltar atrás
            const bool veio = std::ranges::any_of(novas.todas, [&t](const Tarefa& n) { return n.id == t.id; });
            if (t.feita && !veio) {
              novas.todas.push_back(t);
            }
          }
          m_tarefas = std::move(novas);
        } else if (m_tarefas.certo) {
          m_recado = novas.erro; // a lista de antes continua, com o aviso de que é a de antes
        } else {
          m_tarefas = std::move(novas);
        }
      }
      m_aoMudar();
    });
  }

  Tarefa* LeituraDosApps::achar(const std::string& id) {
    const auto it = std::ranges::find(m_tarefas.todas, id, &Tarefa::id);
    return it != m_tarefas.todas.end() ? &*it : nullptr;
  }

  void LeituraDosApps::concluir(const std::string& id, bool feita) {
    auto* t = achar(id);
    if (t == nullptr) {
      return;
    }
    t->feita = feita;
    t->agora = true;
    m_recado.clear();
    ++m_vez;
    ++m_marcando;
    pedir(pedidoDeConcluir(id, feita), [this, id, feita](bool certo, const std::string& saida) {
      --m_marcando;
      auto r = lerResposta(certo ? saida : std::string{});
      if (!r.empty()) {
        if (auto* x = achar(id); x != nullptr) {
          x->feita = !feita;
        }
        m_recado = std::move(r);
      }
      m_aoMudar();
    });
    m_aoMudar();
  }

  void LeituraDosApps::abrir(const std::string& app, const std::string& oque) {
    std::vector<std::string> args{"systemd-run", "--user", "--collect", "--quiet", "--", app};
    if (!oque.empty()) {
      args.push_back(oque);
    }
    (void)process::runAsync(args);
  }

} // namespace norvald::ilha
