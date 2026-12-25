#include "shell/entrada/app_entrada.h"

#include "security/secure_buffer.h"
#include "shell/entrada/programa_entrada.h"

#include <cstdlib>
#include <exception>
#include <print>
#include <string_view>
#include <sys/prctl.h>

namespace norvald::entrada {

  int runCli(int argc, char* argv[]) {
    OpcoesEntrada opcoes;
    for (int i = 2; i < argc; ++i) {
      const std::string_view a = argv[i];
      const char* valor = i + 1 < argc ? argv[i + 1] : nullptr;
      if (a == "--ensaio") {
        opcoes.ensaio = true;
      } else if (a == "--usuario" && valor != nullptr) {
        opcoes.usuario = argv[++i];
      } else if (a == "--sessao" && valor != nullptr) {
        opcoes.sessao = argv[++i];
      } else if (a == "--aparencia" && valor != nullptr) {
        opcoes.aparencia = argv[++i];
      } else if (a == "--pessoas" && valor != nullptr) {
        opcoes.pessoas = argv[++i];
      } else if (a == "--estado" && valor != nullptr) {
        opcoes.estado = argv[++i];
      } else if (a == "--passwd" && valor != nullptr) {
        opcoes.passwd = argv[++i];
      } else {
        std::println(
            stderr, "uso: noctalia greeter [--usuario L] [--sessao ID] [--aparencia DIR] [--pessoas DIR] [--estado DIR] [--ensaio]"
        );
        return a == "--help" ? 0 : kSaidaFalha;
      }
    }
    const char* socket = std::getenv("GREETD_SOCK");
    if (socket == nullptr || *socket == '\0') {
      std::println(stderr, "erro: GREETD_SOCK ausente; a tela de entrada é iniciada pelo greetd");
      return kSaidaFalha;
    }
    opcoes.socket = socket;
    (void)::prctl(PR_SET_DUMPABLE, 0); // a senha passa pela memória: sem core dump nem ptrace
    if (!security::initializeSecurityPrimitives()) {
      return kSaidaFalha;
    }
    try {
      ProgramaEntrada programa(std::move(opcoes));
      return programa.rodar();
    } catch (const std::exception& e) {
      std::println(stderr, "erro na tela de entrada: {}", e.what());
      return kSaidaFalha;
    }
  }

} // namespace norvald::entrada
