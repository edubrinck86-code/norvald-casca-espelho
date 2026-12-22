// 21/12/2026 (U7): prateleira em trânsito (recortar/colar) e destinos do arrasto. Estado sempre em diretório temporário.
#include "shell/norvald/prateleira_arrasto.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/prateleira_transito.h"
#include "tests/test_check.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;

int main() {
  const fs::path tmp = fs::temp_directory_path() / ("norvald-prateleira-" + std::to_string(::getpid()));
  fs::remove_all(tmp);
  fs::create_directories(tmp / "docs");
  ::setenv("XDG_STATE_HOME", (tmp / "estado").c_str(), 1);
  const auto arq = [&](const char* nome) {
    const fs::path p = tmp / "docs" / nome;
    std::ofstream(p) << "x";
    return p.string();
  };
  const std::string a = arq("a.pdf"), b = arq("b b.txt"), c = arq("c.md");

  // gancho: guardar pede para mostrar; soltar só redesenha
  int mostrou = 0, redesenhou = 0;
  prateleira::ganchoPrateleira() = [&](bool m) { (m ? mostrou : redesenhou)++; };

  // Cmd+C: entra na lista, não é recortado
  prateleira::guardar(a, false);
  TEST_CHECK(PrateleiraLista::ler() == std::vector<std::string>{a});
  TEST_CHECK(prateleira::recortados().empty());
  TEST_CHECK(mostrou == 1);

  // Cmd+X: entra e fica recortado; copiar de novo desfaz o recorte sem duplicar
  prateleira::guardar(b, true);
  prateleira::guardar(c, true);
  TEST_CHECK(PrateleiraLista::ler().size() == 3);
  TEST_CHECK(prateleira::recortados().size() == 2 && prateleira::ehRecortado(b));
  prateleira::guardar(c, false);
  TEST_CHECK(!prateleira::ehRecortado(c) && PrateleiraLista::ler().size() == 3);

  // ✕ numa recortada: deixa de ser recortada
  prateleira::esquecer(b);
  TEST_CHECK(!prateleira::ehRecortado(b));
  prateleira::guardar(b, true);

  // Cmd+V: só os recortados saem da prateleira; o copiado fica
  prateleira::soltarRecortados();
  TEST_CHECK(prateleira::recortados().empty());
  const auto resto = PrateleiraLista::ler();
  TEST_CHECK(resto.size() == 2 && resto[0] == a && resto[1] == c);
  TEST_CHECK(redesenhou == 1);
  prateleira::soltarRecortados(); // sem nada recortado: não faz nada
  TEST_CHECK(redesenhou == 1);
  prateleira::guardar("", false); // caminho vazio é ignorado
  TEST_CHECK(PrateleiraLista::ler().size() == 2);

  // uri-list: file://, espaço codificado, caminho solto, e o que não existe fica de fora
  const auto cam = caminhosDoTexto("file://" + tmp.string() + "/docs/b%20b.txt\r\n" + a + "\n/nao/existe\n\n");
  TEST_CHECK(cam.size() == 2 && cam[0] == b && cam[1] == a);

  // destino sob o arrasto: três faixas de 40 px com 8 de vão, coladas ao rodapé (folga 20), escala 1 e 2
  const float H = 560.0F;
  const float ini = H - 20.0F - (3 * 40.0F + 2 * 8.0F);
  TEST_CHECK(PrateleiraArrasto::destinoEm(ini + 5, H, 1.0F) == DestinoArrasto::Motor);
  TEST_CHECK(PrateleiraArrasto::destinoEm(ini + 44, H, 1.0F) == DestinoArrasto::Nenhum); // vão
  TEST_CHECK(PrateleiraArrasto::destinoEm(ini + 48 + 10, H, 1.0F) == DestinoArrasto::Converter);
  TEST_CHECK(PrateleiraArrasto::destinoEm(ini + 96 + 39, H, 1.0F) == DestinoArrasto::AbrirCom);
  TEST_CHECK(PrateleiraArrasto::destinoEm(H - 19, H, 1.0F) == DestinoArrasto::Nenhum); // folga da base
  TEST_CHECK(PrateleiraArrasto::destinoEm(ini - 1, H, 1.0F) == DestinoArrasto::Nenhum); // área de guardar
  const float ini2 = 1120.0F - 40.0F - (3 * 40.0F + 2 * 8.0F) * 2;
  TEST_CHECK(PrateleiraArrasto::destinoEm(ini2 + 10, 1120.0F, 2.0F) == DestinoArrasto::Motor);

  // ciclo do arrasto: só reage depois de começar; Esc/soltar fora cancela
  PrateleiraArrasto ar;
  ar.sobre(DestinoArrasto::Motor);
  TEST_CHECK(!ar.ativo() && ar.atual() == DestinoArrasto::Nenhum);
  ar.comecar();
  ar.sobre(DestinoArrasto::Converter);
  TEST_CHECK(ar.ativo() && ar.atual() == DestinoArrasto::Converter);
  ar.cancelar();
  TEST_CHECK(!ar.ativo() && ar.atual() == DestinoArrasto::Nenhum);
  TEST_CHECK(!ar.soltar(DestinoArrasto::Motor, {a}).feito); // sem arrasto em curso, nada acontece

  // Mandar ao motor e Converter: pedido anotado (uma linha por arquivo) e aviso honesto
  ar.comecar();
  auto r = ar.soltar(DestinoArrasto::Motor, {a, b});
  TEST_CHECK(r.feito && r.aviso.find("ainda não lê") != std::string::npos && !ar.ativo());
  ar.comecar();
  r = ar.soltar(DestinoArrasto::Converter, {c});
  std::ifstream fila(tmp / "estado" / "noctalia" / "prateleira-pedidos.jsonl");
  int linhas = 0;
  for (std::string ln; std::getline(fila, ln);) {
    ++linhas;
  }
  TEST_CHECK(r.feito && linhas == 3);

  // Abrir com…: usa o que a casca ligou
  std::vector<std::string> abertos;
  ar.abrir = [&](const std::string& p) {
    abertos.push_back(p);
    return true;
  };
  ar.comecar();
  r = ar.soltar(DestinoArrasto::AbrirCom, {a});
  TEST_CHECK(r.feito && abertos == std::vector<std::string>{a});
  ar.abrir = nullptr;
  ar.comecar();
  TEST_CHECK(!ar.soltar(DestinoArrasto::AbrirCom, {a}).feito);

  // soltar na área de guardar: vai para a prateleira; repetido avisa
  ar.comecar();
  const std::string d = arq("d.csv");
  r = ar.soltar(DestinoArrasto::Nenhum, {d});
  TEST_CHECK(r.feito && PrateleiraLista::ler().size() == 3);
  ar.comecar();
  TEST_CHECK(ar.soltar(DestinoArrasto::Nenhum, {d}).aviso == "Já estava na prateleira.");

  // a borda só espera enquanto o arrasto está no painel
  TEST_CHECK(!arrastoNoPainel());
  arrastoNoPainel() = true;
  TEST_CHECK(arrastoNoPainel());
  arrastoNoPainel() = false;

  prateleira::ganchoPrateleira() = nullptr;
  fs::remove_all(tmp);
  return 0;
}
