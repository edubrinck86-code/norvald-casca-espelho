#include "shell/norvald/prateleira_acoes.h"

#include "core/deferred_call.h"
#include "shell/norvald/arquivos_recortar.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/rodar_app.h"
#include "system/process.h"

#include <algorithm>
#include <chrono>

namespace fs = std::filesystem;

namespace norvald {

  namespace {
    std::string semFimDeLinha(std::string t) {
      while (!t.empty() && (t.back() == '\n' || t.back() == '\r')) t.pop_back();
      return t;
    }

    void virarPdf(const std::vector<std::string>& caminhos, const PrateleiraAcoes::Avisar& avisar) {
      std::vector<std::string> args{"norvald-porta", "--pdf"};
      args.insert(args.end(), caminhos.begin(), caminhos.end());
      process::RunCallbacks cb;
      cb.onExit = [avisar](process::RunResult r) {
        std::string frase = semFimDeLinha(r.exitCode == 0 ? r.out : r.err);
        if (frase.empty() || r.exitCode > 1) frase = "Não consegui fazer o PDF.";
        DeferredCall::callLater([avisar, frase] { avisar(frase); });
      };
      if (!process::runAsync(args, std::move(cb), {.timeout = std::chrono::minutes(5)})) {
        avisar("Não consegui fazer o PDF.");
      }
    }
  } // namespace

  std::function<void(std::function<void(const fs::path&)>)>& escolherPasta() {
    static std::function<void(std::function<void(const fs::path&)>)> f;
    return f;
  }

  std::string PrateleiraAcoes::levar(const std::vector<std::string>& caminhos, const fs::path& pasta, Guardar modo) {
    std::size_t certos = 0;
    std::string erro;
    auto lista = PrateleiraLista::ler();
    for (const auto& c : caminhos) {
      const fs::path origem(c);
      const fs::path destino = pasta / origem.filename();
      if (modo == Guardar::Mover) {
        const auto r = ArquivosRecortar::moverParaPasta(origem, pasta);
        if (!r.ok) {
          erro = r.erro;
          continue;
        }
        std::ranges::replace(lista, c, destino.string()); // Guardados aponta para o lugar novo
      } else {
        std::error_code e;
        if (fs::exists(destino, e)) {
          erro = "já existe um arquivo com esse nome lá";
          continue;
        }
        fs::copy(origem, destino, fs::copy_options::recursive, e);
        if (e) {
          erro = e.message();
          continue;
        }
      }
      ++certos;
    }
    if (modo == Guardar::Mover && certos > 0) PrateleiraLista::gravar(lista);
    const std::string verbo = modo == Guardar::Mover ? "Guardado em " : "Copiado para ";
    if (certos == caminhos.size()) return verbo + pasta.filename().string() + ".";
    const std::string falha = caminhos.size() == 1 ? "Não foi" : std::to_string(caminhos.size() - certos) + " não foram";
    return falha + ": " + erro + ".";
  }

  PrateleiraArrasto::Resultado PrateleiraAcoes::fazer(DestinoArrasto d, const std::vector<std::string>& caminhos,
                                                      Guardar modo, CompositorPlatform* plataforma, Avisar avisar) {
    std::vector<std::string> arquivos;
    std::error_code e;
    std::ranges::copy_if(caminhos, std::back_inserter(arquivos), [&](const std::string& c) {
      return d == DestinoArrasto::GuardarEm ? fs::exists(c, e) : fs::is_regular_file(c, e);
    });
    if (arquivos.empty()) {
      return {false, "Só arquivo, não pasta."};
    }
    switch (d) {
    case DestinoArrasto::Secretaria:
    case DestinoArrasto::Email: {
      const bool ela = d == DestinoArrasto::Secretaria;
      std::vector<std::string> comando{ela ? "norvald-secretaria" : "norvald-email"};
      comando.insert(comando.end(), arquivos.begin(), arquivos.end());
      const bool foi = rodarApp(std::move(comando), plataforma);
      return {foi, foi ? (ela ? "Entregue à Secretária." : "Abrindo uma mensagem com o anexo.") : "Não consegui abrir o app."};
    }
    case DestinoArrasto::Pdf:
      virarPdf(arquivos, avisar);
      return {true, "Fazendo o PDF…"};
    case DestinoArrasto::GuardarEm:
      if (!escolherPasta()) return {false, "Não há como escolher a pasta aqui."};
      escolherPasta()([arquivos, modo, avisar](const fs::path& pasta) {
        if (!pasta.empty()) avisar(levar(arquivos, pasta, modo));
      });
      return {true, {}};
    case DestinoArrasto::Nenhum: break;
    }
    return {};
  }

} // namespace norvald
