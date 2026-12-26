// 25/12/2026: a ilha reflete as notas do app Notas (só leitura).
#include "shell/norvald/notas_recentes.h"
#include "tests/test_check.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;

int main() {
  using norvald::primeiraLinhaDaNota;
  TEST_CHECK(primeiraLinhaDaNota("# Compras\n\n- [ ] Levar o **HD**\n", "Compras") == "Levar o HD");
  TEST_CHECK(primeiraLinhaDaNota("---\ncor: azul\n---\nTexto\n", "Nota") == "Texto");
  TEST_CHECK(primeiraLinhaDaNota("> ==grifo== da nota", "Nota") == "grifo da nota");
  TEST_CHECK(primeiraLinhaDaNota("# Nota\n\n", "Nota").empty());
  TEST_CHECK(primeiraLinhaDaNota("", "Nota").empty());

  const fs::path pasta = fs::temp_directory_path() / ("norvald-notas-" + std::to_string(::getpid()));
  fs::create_directories(pasta);
  const auto agora = fs::file_time_type::clock::now();
  const auto grava = [&](const char* nome, const char* texto, int horasAtras) {
    std::ofstream(pasta / nome) << texto;
    fs::last_write_time(pasta / nome, agora - std::chrono::hours(horasAtras));
  };
  grava("Velha.md", "um", 9);
  grava("Nova.md", "dois", 1);
  grava("Meio.md", "tres", 5);
  grava(".escondida.md", "x", 0);
  grava("figura.png", "x", 0);
  const auto notas = norvald::notasRecentes(pasta, 2);
  TEST_CHECK(notas.size() == 2);
  TEST_CHECK(notas[0].titulo == "Nova" && notas[0].trecho == "dois");
  TEST_CHECK(notas[1].titulo == "Meio");
  TEST_CHECK(norvald::notasRecentes(pasta / "nao-existe", 3).empty());
  fs::remove_all(pasta);
  return 0;
}
