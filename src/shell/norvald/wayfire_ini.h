#pragma once

// Norvald OS (18/12/2026): leitura e gravação do wayfire.ini, usada por Mouse, Touchpad, Teclado e as demais telas de
// dispositivo. O Wayfire relê o arquivo sozinho, então gravar basta. Comentários, ordem e seções alheias não mudam.

#include <optional>
#include <string>
#include <string_view>

class WayfireIni {
public:
  // vazio = ~/.config/wayfire.ini
  explicit WayfireIni(std::string caminho = {});

  [[nodiscard]] std::optional<std::string> ler(std::string_view secao, std::string_view chave) const;
  // cria a seção e a chave se faltarem; false se não conseguiu escrever
  bool gravar(std::string_view secao, std::string_view chave, std::string_view valor);

  [[nodiscard]] const std::string& caminho() const noexcept { return m_caminho; }

private:
  std::string m_caminho;
};
