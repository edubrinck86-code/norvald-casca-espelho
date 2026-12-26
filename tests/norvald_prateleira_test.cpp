// 21/12/2026 (U7): prateleira em trânsito (recortar/colar) e destinos do arrasto. Estado sempre em diretório temporário.
#include "shell/norvald/downloads_lista.h"
#include "shell/norvald/prateleira_acoes.h"
#include "shell/norvald/prateleira_arrasto.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/prateleira_transito.h"
#include "tests/test_check.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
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

  // 26/12, contrato mudou de propósito: Cmd+C e Cmd+X pousam em Copiados; Guardados é só o que a pessoa fixou
  prateleira::guardar(a, false);
  TEST_CHECK(PrateleiraLista::ler().empty());
  TEST_CHECK(prateleira::emTransito() == std::vector<std::string>{a});
  TEST_CHECK(prateleira::recortados().empty() && mostrou == 1);
  prateleira::guardar(b, true);
  prateleira::guardar(c, true);
  TEST_CHECK(prateleira::emTransito().size() == 3 && prateleira::emTransito().front() == c);
  TEST_CHECK(prateleira::recortados().size() == 2 && prateleira::ehRecortado(b));
  prateleira::guardar(c, false); // copiar de novo desfaz o recorte sem duplicar
  TEST_CHECK(!prateleira::ehRecortado(c) && prateleira::emTransito().size() == 3);
  prateleira::esquecer(b);
  TEST_CHECK(!prateleira::ehRecortado(b) && prateleira::emTransito().size() == 2);
  prateleira::guardar(b, true);
  for (int i = 0; i < 9; ++i) prateleira::guardar(arq(("n" + std::to_string(i)).c_str()), false);
  TEST_CHECK(prateleira::emTransito().size() == 6 && prateleira::ehRecortado(b));
  TEST_CHECK(std::ranges::count(prateleira::emTransito(), b) == 1); // o recortado não cai da lista

  // Cmd+V: só os recortados saem, daqui e de Guardados
  TEST_CHECK(PrateleiraLista::guardar(a) && PrateleiraLista::guardar(b) && !PrateleiraLista::guardar(a));
  prateleira::soltarRecortados();
  TEST_CHECK(prateleira::recortados().empty() && prateleira::emTransito().size() == 5);
  TEST_CHECK(PrateleiraLista::ler() == std::vector<std::string>{a});
  TEST_CHECK(redesenhou == 1);
  prateleira::soltarRecortados(); // sem nada recortado: não faz nada
  TEST_CHECK(redesenhou == 1);
  prateleira::guardar("", false); // caminho vazio é ignorado
  TEST_CHECK(prateleira::emTransito().size() == 5);

  // uri-list: file://, espaço codificado, caminho solto, e o que não existe fica de fora
  const auto cam = caminhosDoTexto("file://" + tmp.string() + "/docs/b%20b.txt\r\n" + a + "\n/nao/existe\n\n");
  TEST_CHECK(cam.size() == 2 && cam[0] == b && cam[1] == a);

  // os quatro destinos dividem a altura abaixo do título, na mesma conta do desenho, em qualquer escala
  for (const float escala : {1.0F, 2.0F}) {
    const float H = 590.0F * escala;
    const float alto = PrateleiraArrasto::alturaDestino(H, escala);
    float y = PrateleiraArrasto::kTopo * escala;
    TEST_CHECK(PrateleiraArrasto::destinoEm(y - 1, H, escala) == DestinoArrasto::Nenhum); // o título guarda
    for (const auto d : kDestinos) {
      TEST_CHECK(PrateleiraArrasto::destinoEm(y + 1, H, escala) == d);
      TEST_CHECK(PrateleiraArrasto::destinoEm(y + alto - 1, H, escala) == d);
      TEST_CHECK(PrateleiraArrasto::destinoEm(y + alto + 4, H, escala) == DestinoArrasto::Nenhum); // vão ou rodapé
      y += alto + PrateleiraArrasto::kGap * escala;
    }
  }
  TEST_CHECK(PrateleiraArrasto::destinoEm(10, 0.0F, 1.0F) == DestinoArrasto::Nenhum);

  // ciclo do arrasto: só reage depois de começar; Esc ou soltar fora cancela
  PrateleiraArrasto ar;
  std::vector<std::string> recebidos;
  ar.fazer = [&](DestinoArrasto d, const std::vector<std::string>& v) {
    recebidos = v;
    return PrateleiraArrasto::Resultado{d == DestinoArrasto::Email, "x"};
  };
  ar.sobre(DestinoArrasto::Pdf);
  TEST_CHECK(!ar.ativo() && ar.atual() == DestinoArrasto::Nenhum);
  ar.comecar();
  ar.sobre(DestinoArrasto::Pdf);
  TEST_CHECK(ar.ativo() && ar.atual() == DestinoArrasto::Pdf);
  ar.cancelar();
  TEST_CHECK(!ar.ativo() && !ar.soltar(DestinoArrasto::Email, {a}).feito && recebidos.empty());
  ar.comecar();
  TEST_CHECK(ar.soltar(DestinoArrasto::Email, {a, b}).feito && recebidos.size() == 2 && !ar.ativo());
  // soltar no título: Guardados; repetido avisa
  const std::string d = arq("d.csv");
  ar.comecar();
  TEST_CHECK(ar.soltar(DestinoArrasto::Nenhum, {d}).feito && PrateleiraLista::ler().size() == 2);
  ar.comecar();
  TEST_CHECK(ar.soltar(DestinoArrasto::Nenhum, {d}).aviso == "Já estava em Guardados.");

  // levar para uma pasta: move ou copia, nunca por cima, e Guardados acompanha a mudança
  {
    using G = PrateleiraAcoes::Guardar;
    const fs::path destino = tmp / "destino";
    fs::create_directories(destino);
    TEST_CHECK(PrateleiraAcoes::levar({c}, destino, G::Copiar) == "Copiado para destino.");
    TEST_CHECK(fs::exists(c) && fs::exists(destino / "c.md"));
    TEST_CHECK(PrateleiraAcoes::levar({c}, destino, G::Copiar).starts_with("Não foi"));
    TEST_CHECK(PrateleiraAcoes::levar({c}, destino, G::Mover).starts_with("Não foi") && fs::exists(c));
    TEST_CHECK(PrateleiraAcoes::levar({d}, destino, G::Mover) == "Guardado em destino.");
    TEST_CHECK(!fs::exists(d) && PrateleiraLista::ler().back() == (destino / "d.csv").string());
  }

  // Downloads: o que baixa primeiro, sem o nome reservado vazio, sem oculto nem pasta; das imagens, só captura
  {
    const fs::path baixados = tmp / "baixados", imagens = tmp / "imagens";
    fs::create_directories(baixados / "pasta");
    fs::create_directories(imagens / "Capturas de tela");
    const auto por = [](const fs::path& p, const char* texto) { std::ofstream(p) << texto; };
    por(baixados / "livro.epub", "abc");
    por(baixados / ".oculto", "x");
    por(baixados / "video.mp4", "");
    por(baixados / "video.mp4.crdownload", "12345");
    por(imagens / "foto.jpg", "x");
    por(imagens / "screenshot_1.png", "x");
    por(imagens / "Capturas de tela" / "Captura de tela 2.png", "x");
    const auto r = itensRecentes(baixados, imagens, 10);
    TEST_CHECK(r.size() == 4 && r[0].baixando && r[0].nome == "video.mp4" && r[0].tamanho == 5);
    TEST_CHECK(std::ranges::count_if(r, [](const auto& x) { return x.captura; }) == 2);
    TEST_CHECK(itensRecentes(baixados, imagens, 2).size() == 2);
    TEST_CHECK(itensRecentes(tmp / "nao-existe", tmp / "nem-esta", 5).empty());
  }
  {
    using namespace std::chrono;
    std::tm t{};
    t.tm_year = 126; t.tm_mon = 11; t.tm_mday = 26; t.tm_hour = 15; t.tm_isdst = -1;
    const auto agora = system_clock::from_time_t(std::mktime(&t));
    TEST_CHECK(haQuanto(agora, agora) == "agora" && haQuanto(agora - minutes(3), agora) == "há 3 min");
    TEST_CHECK(haQuanto(agora - hours(2), agora) == "há 2 h" && haQuanto(agora - hours(20), agora) == "ontem");
    TEST_CHECK(haQuanto(agora - hours(24 * 12), agora) == "14/12");
    TEST_CHECK(tamanhoCurto(12) == "12 B" && tamanhoCurto(12'400'000) == "12 MB" && tamanhoCurto(2'500'000'000) == "2,5 GB");
  }

  // a borda só espera enquanto o arrasto está no painel
  TEST_CHECK(!arrastoNoPainel());
  arrastoNoPainel() = true;
  TEST_CHECK(arrastoNoPainel());
  arrastoNoPainel() = false;

  prateleira::ganchoPrateleira() = nullptr;
  fs::remove_all(tmp);
  return 0;
}
