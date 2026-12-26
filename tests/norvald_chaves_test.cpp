// 22/12/2026: Cofre › Chaves e Senhas: resposta do serviço, frases, ficha, cópia de segurança e serviço ausente.
#include "shell/norvald/chaves_logica.h"
#include "shell/norvald/cofre_cliente.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <sys/stat.h>
#include <unistd.h>

using namespace norvald;
namespace fs = std::filesystem;

int main() {
  const auto r = CofreCliente::lerResposta(
      R"({"ok":true,"existe":true,"aberto":true,"falta":300,"espera":0,"valor":"sk-ç\n","itens":[{"id":"1","tipo":"chave","nome":"A","usuario":"","site":"s","nota":"","valor_de":5}]})"
      "\n");
  TEST_CHECK(r.ok() && r.existe && r.aberto && r.falta == 300);
  TEST_CHECK(r.valor.texto() == "sk-ç\n");
  TEST_CHECK(r.itens.size() == 1 && r.itens[0].nome == "A" && r.itens[0].valorDe == 5);
  TEST_CHECK(CofreCliente::lerResposta("{\"ok\":false,\"falha\":\"espere\",\"espera\":9}\n").falha == "espere");
  for (const char* ruim : {"", "{}\n", "lixo\n", "{\"ok\":true}", "{\"ok\":1}\n", "[]\n"}) {
    TEST_CHECK(CofreCliente::lerResposta(ruim).falha == "ausente");
  }
  TEST_CHECK(CofreCliente("/nao/existe.sock").estado().falha == "ausente");
  TEST_CHECK(CofreCliente(std::string(300, 'a')).estado().falha == "ausente");
  TEST_CHECK(CofreCliente("/nao/existe.sock").abrir("\xff").falha == "invalido");

  for (const char* f : {"senha_errada", "espere", "trancado", "estragado", "disco", "nao_achei", "ausente", "outra"}) {
    TEST_CHECK(!ChavesLogica::frase(f, 5).empty());
  }
  TEST_CHECK(ChavesLogica::frase("", 0).empty());

  CofreEntrada i{.id = "", .tipo = "chave", .nome = " ", .usuario = "", .site = "", .nota = "", .valorDe = 0};
  TEST_CHECK(!ChavesLogica::falta(i, true, "x").empty());
  i.nome = "A";
  TEST_CHECK(!ChavesLogica::falta(i, true, "").empty());
  TEST_CHECK(ChavesLogica::falta(i, false, "").empty());
  TEST_CHECK(ChavesLogica::falta(i, true, "x").empty());
  TEST_CHECK(ChavesLogica::subtitulo(i).empty());
  i.usuario = "u";
  i.site = "s";
  TEST_CHECK(ChavesLogica::subtitulo(i) == "u · s");

  TEST_CHECK(ChavesLogica::enderecoConhecido("Minha chave OpenRouter") == "https://openrouter.ai");
  TEST_CHECK(ChavesLogica::enderecoConhecido("padaria").empty());
  TEST_CHECK(ChavesLogica::limite("200") == 200);
  for (const char* t : {"", "0", "-3", "12a", " 5", "99999999999999"}) {
    TEST_CHECK(ChavesLogica::limite(t) == 0);
  }
  const auto u = CofreCliente::lerResposta(
      R"({"ok":true,"versao":7,"batidas":true,"itens":[{"id":"c","tipo":"chave","nome":"N","endereco":"https://a.org","limite":9,"apelido":"n","regras":{"a":"pedir"},"usos_hoje":1,"ultimo_uso":5,"ultimo_app":"R"}],"pedidos":[{"id":3,"app":"a","app_nome":"R","chave":"c","chave_nome":"N","endereco":"https://a.org/v1","para":"","caminho":"GET /"}],"historico":[{"quando":5,"dia":"d","app":"R","chave":"N","chave_id":"c","feito":"usou","detalhe":"GET /"}]})"
      "\n");
  TEST_CHECK(u.ok() && u.versao == 7 && u.batidas && u.itens[0].regras.at("a") == "pedir" && u.itens[0].limite == 9);
  TEST_CHECK(u.pedidos.size() == 1 && u.pedidos[0].id == 3);
  TEST_CHECK(ChavesLogica::textoDoPedido(u.pedidos[0]) == "N, para falar com a.org. Ele não disse para quê.");
  TEST_CHECK(ChavesLogica::evento(u.historico[0]) == "R usou N");
  TEST_CHECK(ChavesLogica::uso(u.itens[0]).starts_with("1 chamada hoje, limite de 9 · última: R, "));

  std::string chave = " \n sk 1\t\n";
  ChavesLogica::aparar(chave);
  TEST_CHECK(chave == "sk 1");
  chave = " \n";
  ChavesLogica::aparar(chave);
  TEST_CHECK(chave.empty());

  const auto pasta = fs::temp_directory_path() / ("chaves-" + std::to_string(::getpid()));
  fs::create_directory(pasta);
  const auto um = ChavesLogica::gravarCopia("YWJj", pasta);
  const auto dois = ChavesLogica::gravarCopia("ZGVm", pasta); // a segunda do dia não apaga a primeira
  TEST_CHECK(!um.empty() && !dois.empty() && um != dois);
  std::ifstream f(pasta.parent_path() / um);
  TEST_CHECK(std::string(std::istreambuf_iterator<char>(f), {}) == "abc");
  struct stat st{};
  TEST_CHECK(::stat((pasta.parent_path() / um).c_str(), &st) == 0 && (st.st_mode & 0777) == 0600);
  TEST_CHECK(ChavesLogica::gravarCopia("não é base64", pasta).empty());
  TEST_CHECK(ChavesLogica::gravarCopia("YWJj", pasta / "nao-existe").empty());
  fs::remove_all(pasta);
  return 0;
}
