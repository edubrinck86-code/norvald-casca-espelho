#pragma once

// Norvald: a lixeira no fim do dock, depois de uma linha cavada (pedido dele em 27/12/2026). É um lançador comum, o
// norvald-lixeira.desktop; aqui só se garante que ele fica por último, com a linha antes. Sem o arquivo, o dock é o deles.

#include "shell/dock/dock_model.h"

#include <cstdint>
#include <memory>
#include <string_view>

class Flex;

namespace norvald::dock {

  inline constexpr std::string_view kLixeira = "norvald-lixeira";

  [[nodiscard]] bool temLixeira(const shell::dock::DockSnapshot& itens) noexcept;
  // quanto o dock cresce para a linha caber, além da célula da lixeira
  [[nodiscard]] std::int32_t espacoDaLinha(const shell::dock::DockSnapshot& itens) noexcept;
  // calço na fileira; a linha mora dentro dele
  [[nodiscard]] std::unique_ptr<Flex> linha(const DockConfig& cfg, bool vertical);

} // namespace norvald::dock
