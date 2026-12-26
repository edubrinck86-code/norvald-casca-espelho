#include "shell/norvald/rede_senha.h"

#include <algorithm>
#include <cctype>

namespace norvald {

  namespace {
    bool tudoHex(const std::string& s) {
      return std::ranges::all_of(s, [](unsigned char c) { return std::isxdigit(c) != 0; });
    }
  } // namespace

  std::string redeSenhaProblema(network_manager_security::KeyManagement tipo, const std::string& senha) {
    using network_manager_security::KeyManagement;
    if (tipo == KeyManagement::Owe) {
      return {}; // Enhanced Open não tem senha
    }
    if (senha.empty()) {
      return "Digite a senha da rede.";
    }
    if (tipo == KeyManagement::Sae) {
      return {}; // WPA3 aceita qualquer tamanho
    }
    // WPA/WPA2: 8 a 63 caracteres, ou a chave crua de 64 dígitos hexadecimais
    if (senha.size() == 64 && tudoHex(senha)) {
      return {};
    }
    if (senha.size() < 8) {
      return "A senha precisa de pelo menos 8 caracteres.";
    }
    if (senha.size() > 63) {
      return "A senha passa de 63 caracteres.";
    }
    return {};
  }

} // namespace norvald
