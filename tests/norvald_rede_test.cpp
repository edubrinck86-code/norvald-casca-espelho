// 20/12/2026: Central › Rede. Senha, lista sem corte, tentativa (sucesso/falha), formulário e perfil de rede oculta.
#include "shell/norvald/rede_formulario.h"
#include "shell/norvald/rede_lista.h"
#include "shell/norvald/rede_oculta.h"
#include "shell/norvald/rede_senha.h"
#include "shell/norvald/rede_tentativa.h"
#include "tests/test_check.h"

#include <string>

using namespace norvald;
using network_manager_security::KeyManagement;
using namespace std::chrono_literals;

namespace {
  AccessPointInfo ponto(const std::string& ssid, int forca, bool ativo = false) {
    AccessPointInfo ap;
    ap.ssid = ssid;
    ap.strength = static_cast<std::uint8_t>(forca);
    ap.active = ativo;
    ap.secured = true;
    return ap;
  }
} // namespace

int main() {
  // senha
  TEST_CHECK(!redeSenhaProblema(KeyManagement::Psk, "").empty());
  TEST_CHECK(!redeSenhaProblema(KeyManagement::Psk, "curta").empty());
  TEST_CHECK(redeSenhaProblema(KeyManagement::Psk, "12345678").empty());
  TEST_CHECK(!redeSenhaProblema(KeyManagement::Psk, std::string(64, 'z')).empty());
  TEST_CHECK(redeSenhaProblema(KeyManagement::Psk, std::string(64, 'a')).empty());
  TEST_CHECK(!redeSenhaProblema(KeyManagement::Psk, std::string(70, 'a').substr(0, 65)).empty());
  TEST_CHECK(redeSenhaProblema(KeyManagement::Sae, "abc").empty());
  TEST_CHECK(redeSenhaProblema(KeyManagement::Owe, "").empty());

  // lista: sem corte em 8, uma por nome, ativa e salvas primeiro
  std::vector<AccessPointInfo> aps;
  for (int i = 0; i < 12; ++i) {
    aps.push_back(ponto("rede" + std::to_string(i), 10 + i));
  }
  aps.push_back(ponto("rede3", 90)); // mesmo nome, mais forte
  aps.push_back(ponto("", 99));
  aps.push_back(ponto("ativa", 5, true));
  const auto lista = redeListaCompleta(aps, [](const std::string& s) { return s == "rede0"; });
  TEST_CHECK(lista.size() == 13);
  TEST_CHECK(lista[0].ssid == "ativa");
  TEST_CHECK(lista[1].ssid == "rede0");
  TEST_CHECK(lista[2].ssid == "rede3" && lista[2].strength == 90);

  // tentativa: sucesso
  const auto t0 = RedeTentativa::Instante{};
  RedeTentativa t;
  t.iniciar("casa", true, t0);
  TEST_CHECK(t.ativa());
  TEST_CHECK(t.observar({false, true}, t0 + 1s) == RedeTentativa::Fim::Andamento);
  TEST_CHECK(t.observar({true, false}, t0 + 5s) == RedeTentativa::Fim::Sucesso);
  TEST_CHECK(!t.ativa());

  // falha: ativou, parou sem conectar; uma conferência só não basta (o estado "conectado" atrasa)
  t.iniciar("casa", true, t0);
  t.observar({false, true}, t0 + 1s);
  TEST_CHECK(t.observar({false, false}, t0 + 2s) == RedeTentativa::Fim::Andamento);
  TEST_CHECK(t.observar({true, false}, t0 + 3s) == RedeTentativa::Fim::Sucesso);
  t.iniciar("casa", true, t0);
  t.observar({false, true}, t0 + 1s);
  t.observar({false, false}, t0 + 2s);
  TEST_CHECK(t.observar({false, false}, t0 + 3s) == RedeTentativa::Fim::Falha);
  TEST_CHECK(t.motivo().find("senha") != std::string::npos);

  // nunca começou
  t.iniciar("casa", false, t0);
  TEST_CHECK(t.observar({false, false}, t0 + 5s) == RedeTentativa::Fim::Andamento);
  TEST_CHECK(t.observar({false, false}, t0 + 11s) == RedeTentativa::Fim::Falha);
  TEST_CHECK(t.motivo().find("senha") == std::string::npos);

  // limite de ativação
  t.iniciar("casa", true, t0);
  TEST_CHECK(t.observar({false, true}, t0 + 46s) == RedeTentativa::Fim::Falha);

  // o NM pediu a senha de novo: só vale se a senha era nossa
  t.iniciar("casa", true, t0);
  TEST_CHECK(t.senhaRecusada() && !t.ativa() && t.motivo() == "Senha incorreta.");
  t.iniciar("casa", false, t0);
  TEST_CHECK(!t.senhaRecusada() && t.ativa());

  // formulário: abrir, fechar limpa a senha, alvo do painel rápido é consumido uma vez
  RedeFormulario f;
  TEST_CHECK(f.modo() == RedeModo::Nenhum);
  f.abrirSenha(ponto("casa", 50));
  f.senha = "segredo123";
  TEST_CHECK(f.modo() == RedeModo::Senha && f.alvo() == "casa" && f.pedeSenha());
  f.abrirOculta();
  TEST_CHECK(f.senha.empty() && f.modo() == RedeModo::Oculta);
  f.segurancaOculta = SegurancaOculta::Aberta;
  TEST_CHECK(!f.pedeSenha());
  f.fechar();
  TEST_CHECK(f.modo() == RedeModo::Nenhum && f.nomeOculto.empty());
  RedeFormulario::pedirAlvo("casa");
  TEST_CHECK(RedeFormulario::consumirAlvo() == std::optional<std::string>("casa"));
  TEST_CHECK(!RedeFormulario::consumirAlvo().has_value());
  NetworkSecretAgent::SecretRequest pedido;
  pedido.ssid = "casa";
  pedido.settingName = "802-11-wireless-security";
  f.abrirSistema(pedido);
  TEST_CHECK(f.modo() == RedeModo::Sistema && f.alvo() == "casa");

  // perfil de rede oculta
  const auto a = RedeOculta::montarAjustes("Escondida", SegurancaOculta::Wpa2, "senha1234");
  TEST_CHECK(a.at("802-11-wireless").at("hidden").get<bool>());
  TEST_CHECK(a.at("802-11-wireless-security").at("key-mgmt").get<std::string>() == "wpa-psk");
  TEST_CHECK(a.at("802-11-wireless-security").at("psk").get<std::string>() == "senha1234");
  const auto w3 = RedeOculta::montarAjustes("X", SegurancaOculta::Wpa3, "abc");
  TEST_CHECK(w3.at("802-11-wireless-security").at("key-mgmt").get<std::string>() == "sae");
  const auto aberta = RedeOculta::montarAjustes("X", SegurancaOculta::Aberta, "");
  TEST_CHECK(aberta.find("802-11-wireless-security") == aberta.end());
  return 0;
}
