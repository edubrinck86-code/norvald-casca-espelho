#pragma once

// Norvald OS (18/12/2026): converte entre o texto de atalho do wayfire.ini ("<super> <shift> KEY_LEFT"), o acorde que
// o gravador de teclas da Central devolve (keysym + máscara) e o texto que a pessoa lê ("Super+Shift+←").
// Por que não usar o keyChordToString da casca: o Wayfire só entende nomes de evdev (KEY_*), não keysyms.

#include "core/input/key_chord.h"

#include <optional>
#include <string>
#include <string_view>

namespace norvald::wayfire {

  // Valores com "|" (alternativas do Wayfire): vale a primeira que for tecla; gesto ("swipe up 3") fica de fora.
  // Texto canônico do wayfire.ini; nullopt se a tecla não existe na tabela (ex.: símbolo com Shift).
  std::optional<std::string> comboDeAcorde(const KeyChord& acorde);

  // O inverso, para o gravador mostrar o atalho de agora; nullopt se vazio, "disabled" ou ilegível.
  std::optional<KeyChord> acordeDeCombo(std::string_view combo);

  // Mesma combinação sempre vira o mesmo texto (ordem dos modificadores e caixa), para comparar conflitos.
  // "" quando o valor é vazio, "disabled"/"none" ou ilegível.
  std::string normalizar(std::string_view combo);

  // "Super+Shift+←"; "Sem atalho" quando vazio.
  std::string legivel(std::string_view combo);

  // O valor do ini (com alternativas separadas por "|") tem, entre elas, esta combinação de teclado?
  bool contem(std::string_view valor, std::string_view esperado);

  // Atalho sem modificador (só Print e teclas F) fica de fora do que a pessoa pode gravar nesta tela.
  bool temModificador(std::string_view combo);

} // namespace norvald::wayfire
