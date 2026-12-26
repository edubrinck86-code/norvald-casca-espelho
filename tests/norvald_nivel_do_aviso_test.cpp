// Norvald OS: os níveis do vigia-chefe (24/12/2026). Gente inventada.

#include "shell/norvald/nivel_do_aviso.h"
#include "test_check.h"

using norvald::Nivel;

int main() {
  norvald::NivelDoAviso v;
  auto t = std::chrono::system_clock::from_time_t(1798200000);
  const auto zap = [](const char* quem, const char* texto) {
    Notification n{};
    n.appName = "WhatsApp";
    n.summary = quem;
    n.body = texto;
    n.urgency = Urgency::Normal;
    return n;
  };
  TEST_CHECK(v.chegou(zap("Oficina", "é urgente"), t).motivo == "disse urgente");
  TEST_CHECK(v.chegou(zap("Oficina", "Up"), t).motivo == "mandou up");
  TEST_CHECK(v.chegou(zap("Oficina", "oi"), t).motivo == "3 mensagens sem resposta");
  v.atendido(zap("Oficina", ""));
  TEST_CHECK(v.chegou(zap("Oficina", "oi"), t).motivo == "contato");
  TEST_CHECK(v.chegou(zap("Oficina", "oi"), t + std::chrono::hours(2)).motivo == "contato");
  TEST_CHECK(v.chegou(zap("Oficina", "oi"), t + std::chrono::hours(2)).nivel == Nivel::Agora); // na dúvida, sobe
  TEST_CHECK(v.chegou(zap("+55 00 90000-0000", "URGENTE"), t).nivel == Nivel::Quieto);

  using norvald::TomDoAviso;
  TEST_CHECK(norvald::tomDoAviso(zap("Oficina", "oi")) == TomDoAviso::Zap);
  TEST_CHECK(norvald::tomDoAviso(zap("Oficina", "é urgente")) == TomDoAviso::Urgente);
  TEST_CHECK(norvald::tomDoAviso(zap("+55 00 90000-0000", "URGENTE")) == TomDoAviso::Zap); // número de fora não acende

  Notification e{};
  e.appName = "E-mail";
  e.desktopEntry = "norvald-email";
  e.summary = "Loja";
  e.body = "URGENTE: última chance";
  e.urgency = Urgency::Normal;
  TEST_CHECK(v.chegou(e, t).nivel == Nivel::Quieto);
  TEST_CHECK(norvald::tomDoAviso(e) == TomDoAviso::Comum);

  Notification o{};
  o.appName = "Discos";
  o.urgency = Urgency::Critical;
  TEST_CHECK(norvald::tomDoAviso(o) == TomDoAviso::Urgente);
  TEST_CHECK(v.chegou(o, t).nivel == Nivel::Agora);
  o.urgency = Urgency::Low;
  TEST_CHECK(v.chegou(o, t).nivel == Nivel::Guardado);
  o.urgency = Urgency::Normal;
  TEST_CHECK(v.chegou(o, t).nivel == Nivel::Agora);
  return 0;
}
