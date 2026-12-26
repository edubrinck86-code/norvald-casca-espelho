#include "shell/norvald/arquivos_lixeira.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <ctime>
#include <fcntl.h>
#include <format>
#include <fstream>
#include <sstream>
#include <unistd.h>

namespace fs = std::filesystem;

namespace norvald {

  namespace {
    bool existe(const fs::path& p) {
      std::error_code ec;
      return fs::symlink_status(p, ec).type() != fs::file_type::not_found;
    }

    // dentro de files/ não pode ter nome com "/" nem "." / ".."
    bool dentroDe(const fs::path& pai, const fs::path& filho) {
      const auto rel = filho.lexically_relative(pai);
      return !rel.empty() && *rel.begin() != "..";
    }

    std::string agora() {
      const std::time_t t = std::time(nullptr);
      std::tm tm{};
      localtime_r(&t, &tm);
      return std::format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                         tm.tm_hour, tm.tm_min, tm.tm_sec);
    }

    // cria o .trashinfo sem sobrescrever: a reserva do nome é o O_EXCL
    bool reservarInfo(const fs::path& info, const std::string& conteudo) {
      const int fd = ::open(info.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
      if (fd < 0) return false;
      const ssize_t n = ::write(fd, conteudo.data(), conteudo.size());
      ::close(fd);
      if (n != static_cast<ssize_t>(conteudo.size())) {
        ::unlink(info.c_str());
        return false;
      }
      return true;
    }
  } // namespace

  fs::path ArquivosLixeira::padrao() {
    if (const char* x = std::getenv("XDG_DATA_HOME"); x != nullptr && x[0] == '/') {
      return fs::path(x) / "Trash";
    }
    const char* h = std::getenv("HOME");
    return (h != nullptr ? fs::path(h) : fs::path("/")) / ".local/share/Trash";
  }

  bool ArquivosLixeira::nomeValido(const std::string& nome) {
    return !nome.empty() && nome != "." && nome != ".." && nome.find('/') == std::string::npos &&
           nome.find('\0') == std::string::npos;
  }

  std::string ArquivosLixeira::codificar(const std::string& caminho) {
    std::string out;
    for (const char ch : caminho) {
      const auto c = static_cast<unsigned char>(ch);
      if (std::isalnum(c) != 0 || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') {
        out += static_cast<char>(c);
      } else {
        out += std::format("%{:02X}", c);
      }
    }
    return out;
  }

  std::string ArquivosLixeira::decodificar(const std::string& texto) {
    std::string out;
    for (std::size_t i = 0; i < texto.size(); ++i) {
      if (texto[i] == '%' && i + 2 < texto.size() && std::isxdigit(static_cast<unsigned char>(texto[i + 1])) != 0 &&
          std::isxdigit(static_cast<unsigned char>(texto[i + 2])) != 0) {
        out += static_cast<char>(std::stoi(texto.substr(i + 1, 2), nullptr, 16));
        i += 2;
      } else {
        out += texto[i];
      }
    }
    return out;
  }

  ArquivosLixeira::Resultado ArquivosLixeira::enviar(const fs::path& caminho) const {
    std::error_code ec;
    const fs::path abs = fs::absolute(caminho, ec).lexically_normal();
    if (ec || abs.empty() || !abs.has_filename()) {
      return {false, "Caminho inválido."};
    }
    if (!existe(abs)) {
      return {false, "O item não existe mais."};
    }
    if (abs == m_raiz || dentroDe(m_raiz, abs)) {
      return {false, "Esse item já está na lixeira."};
    }
    // a própria lixeira ou uma pasta que a contém (ex.: ~/.local) não vai para dentro de si mesma
    if (dentroDe(abs, m_raiz) || abs == m_raiz) {
      return {false, "Essa pasta contém a lixeira."};
    }
    if (const char* h = std::getenv("HOME"); h != nullptr && abs == fs::path(h).lexically_normal()) {
      return {false, "A pasta pessoal não vai para a lixeira."};
    }

    const fs::path files = m_raiz / "files";
    const fs::path info = m_raiz / "info";
    fs::create_directories(files, ec);
    fs::create_directories(info, ec);
    if (!fs::is_directory(files) || !fs::is_directory(info)) {
      return {false, "Não deu para preparar a lixeira."};
    }

    const std::string base = abs.filename().string();
    const std::string corpo = std::format("[Trash Info]\nPath={}\nDeletionDate={}\n", codificar(abs.string()), agora());
    std::string nome;
    for (int n = 1; n < 10000; ++n) {
      const std::string cand = n == 1 ? base : std::format("{}.{}", base, n);
      if (existe(files / cand)) continue;
      if (reservarInfo(info / (cand + ".trashinfo"), corpo)) {
        nome = cand;
        break;
      }
    }
    if (nome.empty()) {
      return {false, "Não deu para reservar um nome na lixeira."};
    }
    fs::rename(abs, files / nome, ec);
    if (ec) {
      fs::remove(info / (nome + ".trashinfo"), ec);
      return {false, ec == std::errc::cross_device_link ? "Esse item está em outro disco; a lixeira dele ainda não existe aqui."
                                                        : "Não deu para mover para a lixeira."};
    }
    return {true, "", nome};
  }

  std::vector<ArquivosLixeira::Entrada> ArquivosLixeira::listar() const {
    std::vector<Entrada> out;
    std::error_code ec;
    fs::directory_iterator it(m_raiz / "files", fs::directory_options::skip_permission_denied, ec);
    if (ec) return out;
    for (const auto& ent : it) {
      Entrada e;
      e.nome = ent.path().filename().string();
      e.noLixo = ent.path();
      std::error_code e2;
      e.pasta = ent.is_directory(e2) && !ent.is_symlink(e2);
      if (!e.pasta) e.tamanho = ent.is_symlink(e2) ? 0 : ent.file_size(e2);
      std::ifstream in(m_raiz / "info" / (e.nome + ".trashinfo"));
      std::string ln;
      while (std::getline(in, ln)) {
        if (ln.starts_with("Path=")) e.origem = decodificar(ln.substr(5));
        if (ln.starts_with("DeletionDate=")) e.data = ln.substr(13);
      }
      out.push_back(std::move(e));
    }
    // mais recente primeiro
    std::ranges::sort(out, [](const Entrada& a, const Entrada& b) { return a.data > b.data; });
    return out;
  }

  ArquivosLixeira::Resultado ArquivosLixeira::restaurar(const std::string& nome) const {
    if (!nomeValido(nome)) return {false, "Nome inválido."};
    const fs::path no = m_raiz / "files" / nome;
    const fs::path info = m_raiz / "info" / (nome + ".trashinfo");
    if (!existe(no)) return {false, "O item não está mais na lixeira."};
    fs::path destino;
    {
      std::ifstream in(info);
      std::string ln;
      while (std::getline(in, ln)) {
        if (ln.starts_with("Path=")) destino = decodificar(ln.substr(5));
      }
    }
    // sem .trashinfo não se sabe de onde veio: não adivinha
    if (destino.empty() || !destino.is_absolute()) return {false, "Não se sabe de onde esse item veio."};
    std::error_code ec;
    fs::create_directories(destino.parent_path(), ec);
    if (existe(destino)) {
      const std::string stem = destino.stem().string();
      const std::string ext = destino.extension().string();
      for (int n = 1; n < 1000 && existe(destino); ++n) {
        destino = destino.parent_path() / std::format("{} (restaurado{}){}", stem, n == 1 ? "" : " " + std::to_string(n), ext);
      }
      if (existe(destino)) return {false, "Já existe algo no lugar de origem."};
    }
    fs::rename(no, destino, ec);
    if (ec) return {false, "Não deu para restaurar."};
    fs::remove(info, ec);
    return {true, "", destino.string()};
  }

  ArquivosLixeira::Resultado ArquivosLixeira::apagarDefinitivo(const std::string& nome) const {
    if (!nomeValido(nome)) return {false, "Nome inválido."};
    const fs::path no = m_raiz / "files" / nome;
    if (!existe(no)) return {false, "O item não está mais na lixeira."};
    std::error_code ec;
    fs::remove_all(no, ec);
    if (ec) return {false, "Não deu para apagar."};
    fs::remove(m_raiz / "info" / (nome + ".trashinfo"), ec);
    return {true, "", nome};
  }

  std::size_t ArquivosLixeira::esvaziar() const {
    std::size_t n = 0;
    for (const auto& e : listar()) {
      if (apagarDefinitivo(e.nome).ok) ++n;
    }
    // .trashinfo órfãos (sem arquivo) também saem
    std::error_code ec;
    fs::directory_iterator it(m_raiz / "info", ec);
    if (!ec) {
      for (const auto& ent : it) {
        const std::string f = ent.path().filename().string();
        if (f.ends_with(".trashinfo") && !existe(m_raiz / "files" / f.substr(0, f.size() - 10))) {
          fs::remove(ent.path(), ec);
        }
      }
    }
    return n;
  }

} // namespace norvald
