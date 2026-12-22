#include "shell/norvald/arquivos_recortar.h"

#include <cerrno>
#include <fcntl.h>
#include <stdio.h>
#include <system_error>

namespace fs = std::filesystem;

namespace norvald {

  void ArquivosRecortar::guardar(const fs::path& arquivo, bool recortado, const Dependencias& dep) {
    if (arquivo.empty() || !dep.guardar) return;
    dep.guardar(arquivo.string(), recortado);
  }

  bool ArquivosRecortar::haRecortados(const Dependencias& dep) {
    return dep.recortados && !dep.recortados().empty();
  }

  ArquivosRecortar::Colagem ArquivosRecortar::colar(const fs::path& pastaAtual, const Dependencias& dep) {
    Colagem r;
    if (!dep.recortados || pastaAtual.empty()) return r;
    const auto lista = dep.recortados();
    if (lista.empty()) return r;

    for (const auto& texto : lista) {
      const fs::path origem{texto};
      if (dep.existe && !dep.existe(origem)) {
        ++r.sumiram;
        continue;
      }
      if (origem.parent_path() == pastaAtual) {
        ++r.jaAqui;
        continue;
      }
      const auto res = dep.mover ? dep.mover(origem, pastaAtual) : Resultado{false, "Não deu para mover."};
      if (res.ok) {
        ++r.movidos;
      } else {
        r.erros.push_back(origem.filename().string() + ": " + res.erro);
      }
    }

    if (r.erros.empty() && dep.soltar) dep.soltar();

    if (!r.erros.empty()) {
      r.aviso = r.erros.front();
      if (r.erros.size() > 1) r.aviso += " (e mais " + std::to_string(r.erros.size() - 1) + ")";
    } else if (r.movidos > 0) {
      r.aviso = r.movidos == 1 ? "1 item movido para cá." : std::to_string(r.movidos) + " itens movidos para cá.";
    } else if (r.jaAqui > 0) {
      r.aviso = "Já está nesta pasta.";
    } else {
      r.aviso = "O que estava recortado não existe mais.";
    }
    return r;
  }

  ArquivosRecortar::Resultado ArquivosRecortar::moverParaPasta(const fs::path& origem, const fs::path& pastaDestino) {
    std::error_code ec;
    if (!fs::is_directory(pastaDestino, ec)) return {false, "A pasta de destino não existe."};
    if (origem.filename().empty()) return {false, "Esse item não dá para mover."};
    const fs::path destino = pastaDestino / origem.filename();

    // pasta dentro dela mesma: o kernel recusa com EINVAL, mas a frase certa é nossa
    if (fs::is_directory(origem, ec) && !fs::is_symlink(origem, ec)) {
      const auto rel = fs::weakly_canonical(pastaDestino, ec).lexically_relative(fs::weakly_canonical(origem, ec));
      if (!rel.empty() && !rel.string().starts_with("..")) return {false, "Não dá para mover uma pasta para dentro dela mesma."};
    }

    // RENAME_NOREPLACE: o próprio kernel recusa se já existe
    if (renameat2(AT_FDCWD, origem.c_str(), AT_FDCWD, destino.c_str(), RENAME_NOREPLACE) == 0) return {true, ""};
    if (errno == EEXIST) return {false, "Já existe um item com esse nome aqui."};
    if (errno == ENOENT) return {false, "O item não existe mais."};
    if (errno == EACCES || errno == EPERM) return {false, "Sem permissão para mover."};
    if (errno != EXDEV) return {false, "Não deu para mover."};

    // outro disco: copia inteiro e só apaga a origem se a cópia terminou
    if (fs::exists(fs::symlink_status(destino, ec))) return {false, "Já existe um item com esse nome aqui."};
    fs::copy(origem, destino, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
    if (ec) {
      std::error_code lixo;
      fs::remove_all(destino, lixo); // não deixa cópia pela metade
      return {false, "Não deu para copiar para cá."};
    }
    fs::remove_all(origem, ec);
    if (ec) return {false, "Copiou, mas não deu para apagar o original."};
    return {true, ""};
  }

} // namespace norvald
