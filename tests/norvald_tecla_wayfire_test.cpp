// Norvald OS (18/12/2026): o texto do wayfire.ini e o acorde do gravador de teclas têm de ir e voltar sem perder nada;
// o Wayfire só lê nomes de evdev, então um nome errado deixa o atalho morto sem aviso.
#include "core/input/key_modifiers.h"
#include "shell/norvald/tecla_wayfire.h"
#include "tests/test_check.h"

#include <xkbcommon/xkbcommon-keysyms.h>

using namespace norvald::wayfire;

int main() {
  // o que o gravador entrega
  TEST_CHECK(comboDeAcorde({XKB_KEY_bracketleft, KeyMod::Alt}) == "<alt> KEY_LEFTBRACE");
  TEST_CHECK(comboDeAcorde({XKB_KEY_equal, KeyMod::Alt}) == "<alt> KEY_EQUAL");
  TEST_CHECK(comboDeAcorde({XKB_KEY_Left, KeyMod::Alt | KeyMod::Ctrl}) == "<ctrl> <alt> KEY_LEFT");
  TEST_CHECK(comboDeAcorde({XKB_KEY_Right, KeyMod::Shift | KeyMod::Super}) == "<super> <shift> KEY_RIGHT");
  // Shift+letra chega maiúscula
  TEST_CHECK(comboDeAcorde({XKB_KEY_Q, KeyMod::Super | KeyMod::Shift}) == "<super> <shift> KEY_Q");
  TEST_CHECK(comboDeAcorde({XKB_KEY_F5, KeyMod::Ctrl}) == "<ctrl> KEY_F5");
  TEST_CHECK(comboDeAcorde({XKB_KEY_3, KeyMod::Alt}) == "<alt> KEY_3");
  // símbolo com Shift (já é outro keysym) e tecla desconhecida não viram atalho
  TEST_CHECK(!comboDeAcorde({XKB_KEY_braceleft, KeyMod::Alt}).has_value());
  TEST_CHECK(!comboDeAcorde({XKB_KEY_eacute, KeyMod::Alt}).has_value());

  // normalizar: ordem e caixa não mudam o significado
  TEST_CHECK(normalizar("<alt> <ctrl> KEY_LEFT") == "<ctrl> <alt> KEY_LEFT");
  TEST_CHECK(normalizar("<ALT>   key_tab") == "<alt> KEY_TAB");
  TEST_CHECK(normalizar("<shift> <super> KEY_Q") == "<super> <shift> KEY_Q");
  TEST_CHECK(normalizar("disabled").empty());
  // alternativas do Wayfire: vale a de teclado; gesto sozinho não é tecla (20/12)
  TEST_CHECK(normalizar("<super> KEY_TAB | swipe up 3") == "<super> KEY_TAB");
  TEST_CHECK(normalizar("swipe up 3 | <super> KEY_TAB") == "<super> KEY_TAB");
  TEST_CHECK(normalizar("swipe up 3").empty());
  TEST_CHECK(contem("<super> KEY_TAB | swipe up 3", "<super> KEY_TAB"));
  TEST_CHECK(contem("<alt> KEY_SPACE | <super> KEY_SPACE", "<super> KEY_SPACE"));
  TEST_CHECK(!contem("<super> KEY_TAB", "<alt> KEY_TAB") && !contem("disabled", ""));
  TEST_CHECK(normalizar("").empty());
  TEST_CHECK(normalizar("<alt>").empty());
  TEST_CHECK(normalizar("<alt> KEY_A KEY_B").empty());

  // ida e volta
  for (const char* c : {"<alt> KEY_LEFTBRACE", "<super> KEY_L", "<ctrl> <alt> KEY_RIGHT", "<super> <shift> KEY_LEFT",
                        "<alt> KEY_MINUS", "<ctrl> KEY_F12", "<super> KEY_7", "<alt> KEY_TAB"}) {
    const auto a = acordeDeCombo(c);
    TEST_CHECK(a.has_value());
    TEST_CHECK(comboDeAcorde(*a) == c);
  }
  // tecla de mídia só existe no texto
  TEST_CHECK(!acordeDeCombo("KEY_MUTE").has_value());

  TEST_CHECK(legivel("<super> <shift> KEY_LEFT") == "Super+Shift+←");
  TEST_CHECK(legivel("<alt> KEY_LEFTBRACE") == "Alt+[");
  TEST_CHECK(legivel("<ctrl> <alt> KEY_RIGHT") == "Ctrl+Alt+→");
  TEST_CHECK(legivel("<super> KEY_L") == "Super+L");
  TEST_CHECK(legivel("KEY_VOLUMEUP") == "Volume +");
  TEST_CHECK(legivel("<alt> KEY_SPACE") == "Alt+Espaço");
  TEST_CHECK(legivel("") == "Sem atalho");

  TEST_CHECK(temModificador("<alt> KEY_A"));
  TEST_CHECK(!temModificador("KEY_PRINT"));
  TEST_CHECK(!temModificador("disabled"));
  return 0;
}
