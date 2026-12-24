#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace norvald::entrada {

  // A aparência que a pessoa usou por último, deixada pela casca para a tela de entrada (24/12/2026: "a tela de login
  // pode seguir o último tema do usuário"). O _greetd não lê a casa de ninguém: cada um tem uma pasta sua, fora dela,
  // criada pelo instalador. Sem a pasta, nada é gravado e a entrada usa a aparência da instalação.
  struct RecadoEntrada {
    static constexpr const char* kPasta = "/var/lib/norvald-entrada/pessoas";

    bool claro = false;
    std::string surfaceTint;
    std::string accent;
    std::string fundo; // ao gravar, a imagem original; ao ler, a cópia

    // Grava só o que mudou, trocando o arquivo inteiro de uma vez; false se não deu
    static bool gravar(const std::filesystem::path& pasta, const RecadoEntrada& recado);
    [[nodiscard]] static std::optional<RecadoEntrada> ler(const std::filesystem::path& pasta);
    // O papel de cada tema: "x.jpg" no claro e "x-escuro.jpg", ao lado, no escuro. Sem o par, o mesmo serve aos dois.
    [[nodiscard]] static std::string fundoDoModo(const std::string& fundo, bool claro);
    // A pasta de quem está rodando ("" se não tiver nome no sistema)
    [[nodiscard]] static std::filesystem::path minhaPasta();
  };

} // namespace norvald::entrada
