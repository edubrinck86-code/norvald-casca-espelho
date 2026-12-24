#include "shell/norvald/arquivos_renomear.h"

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <stdio.h>

namespace fs = std::filesystem;

namespace norvald {

  std::string ArquivosRenomear::validar(const std::string& nome) {
    if (nome.empty() || std::ranges::all_of(nome, [](unsigned char c) { return c == ' '; })) return "Digite um nome.";
    if (nome == "." || nome == "..") return "Esse nome não vale.";
    if (nome.find('/') != std::string::npos) return "O nome não pode ter \"/\".";
    if (nome.find('\0') != std::string::npos) return "Esse nome não vale.";
    if (nome.size() > 255) return "O nome é longo demais.";
    return "";
  }

  ArquivosRenomear::Resultado ArquivosRenomear::aplicar(const fs::path& caminho, const std::string& novoNome) {
    // espaços nas pontas são quase sempre engano de digitação
    std::string nome = novoNome;
    const auto ini = nome.find_first_not_of(' ');
    if (ini != std::string::npos) nome = nome.substr(ini, nome.find_last_not_of(' ') - ini + 1);
    if (const auto erro = validar(nome); !erro.empty()) return {false, erro, {}};
    if (nome == caminho.filename().string()) return {true, "", caminho};

    const fs::path destino = caminho.parent_path() / nome;
    // RENAME_NOREPLACE: o próprio kernel recusa se já existe (sem corrida entre checar e renomear)
    if (renameat2(AT_FDCWD, caminho.c_str(), AT_FDCWD, destino.c_str(), RENAME_NOREPLACE) != 0) {
      if (errno == EEXIST) return {false, "Já existe um item com esse nome.", {}};
      if (errno == ENOENT) return {false, "O item não existe mais.", {}};
      if (errno == EACCES || errno == EPERM) return {false, "Sem permissão para renomear.", {}};
      return {false, "Não deu para renomear.", {}};
    }
    return {true, "", destino};
  }

} // namespace norvald
