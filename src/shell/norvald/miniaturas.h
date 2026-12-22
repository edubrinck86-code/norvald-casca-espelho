#pragma once

// Norvald OS (22/12/2026): miniatura de documento. Pedido dele: "a miniatura do PDF não tem como?" e o espaço que
// abre a prévia grande, como no macOS. PDF: a 1ª página desenhada pelo pdftoppm (poppler), uma vez, guardada em
// ~/.cache/norvald/miniaturas/ com o caminho, o tamanho e a data no nome (mudou o arquivo, muda a miniatura).
// Imagem: o próprio arquivo. O resto não tem miniatura (fica a ficha do tipo).

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace norvald {

  class Miniaturas {
  public:
    // 512 px no lado maior serve à grade, ao dock e à prévia; a prévia grande pede a sua própria, maior
    static constexpr int kLadoPequena = 512;
    static constexpr int kLadoGrande = 1600;

    enum class Tipo { Nenhuma, Pdf, Imagem };
    [[nodiscard]] static Tipo tipoDe(const std::filesystem::path& arquivo);

    // nome no cache: muda se o caminho, o tamanho, a data ou o lado mudarem (função pura, testada)
    [[nodiscard]] static std::string nomeNoCache(const std::string& caminho, std::uintmax_t tamanho,
                                                 long long dataSegundos, int lado);
    [[nodiscard]] static std::filesystem::path pastaDoCache();

    // a imagem a mostrar já pronta (PDF com miniatura feita, ou a própria imagem); vazio se não há (ainda)
    [[nodiscard]] static std::optional<std::filesystem::path> pronta(const std::filesystem::path& arquivo,
                                                                     int lado = kLadoPequena);
    // pede a miniatura do PDF em segundo plano; `aoFicar` roda no laço principal quando ela existir.
    // Pedido repetido do mesmo arquivo enquanto o primeiro roda não dispara outro pdftoppm.
    static void pedir(const std::filesystem::path& arquivo, int lado, std::function<void()> aoFicar);
  };

} // namespace norvald
