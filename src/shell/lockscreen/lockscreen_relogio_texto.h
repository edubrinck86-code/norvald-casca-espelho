#pragma once

#include <chrono>
#include <ctime>
#include <string>

namespace lockscreen::relogio_texto {

  inline constexpr const char* kFrase = "A lealdade se mede pelo que se recusa.";

  // "07:05": dois dígitos sempre; quem escolhe os números de livro (onum) é a fonte, não a string.
  [[nodiscard]] std::string hora(const std::tm& tm);
  // "segunda-feira, 21 de dezembro": pt-BR escrito à mão, para não depender do locale de quem abriu a sessão.
  [[nodiscard]] std::string dataExtensa(const std::tm& tm);
  // Quanto falta para o próximo minuto fechar (+0,5 s de folga), para o relógio trocar sem ficar em polling.
  [[nodiscard]] std::chrono::milliseconds ateProximoMinuto(std::time_t agora);

} // namespace lockscreen::relogio_texto
