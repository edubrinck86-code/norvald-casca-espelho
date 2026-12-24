// 21/12/2026 (v4): fluxo Cmd+C / Cmd+X / Cmd+V do Arquivos com a prateleira, com a prateleira e o disco falsos,
// mais o mover de verdade num diretório temporário.
#include "shell/norvald/arquivos_recortar.h"
#include "tests/test_check.h"

#include <filesystem>
#include <fstream>
#include <set>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;

namespace {

  struct Falsa {
    std::vector<std::pair<std::string, bool>> prateleira;
    std::set<std::string> noDisco;
    std::vector<std::pair<std::string, std::string>> movidos;
    std::set<std::string> recusa; // nomes que o mover recusa
    int soltou = 0;

    ArquivosRecortar::Dependencias dep() {
      ArquivosRecortar::Dependencias d;
      d.guardar = [this](const std::string& c, bool r) {
        for (auto& [caminho, rec] : prateleira) {
          if (caminho == c) {
            rec = r;
            return;
          }
        }
        prateleira.emplace_back(c, r);
      };
      d.recortados = [this] {
        std::vector<std::string> r;
        for (const auto& [c, rec] : prateleira) {
          if (rec) r.push_back(c);
        }
        return r;
      };
      d.soltar = [this] {
        ++soltou;
        std::erase_if(prateleira, [](const auto& p) { return p.second; });
      };
      d.existe = [this](const fs::path& p) { return noDisco.contains(p.string()); };
      d.mover = [this](const fs::path& o, const fs::path& dst) -> ArquivosRecortar::Resultado {
        if (recusa.contains(o.filename().string())) return {false, "Já existe um item com esse nome aqui."};
        movidos.emplace_back(o.string(), dst.string());
        noDisco.erase(o.string());
        noDisco.insert((dst / o.filename()).string());
        return {true, ""};
      };
      return d;
    }
  };

} // namespace

int main() {
  // Cmd+C guarda como cópia; Cmd+X como recortado; Cmd+C depois de Cmd+X no mesmo arquivo vira cópia
  {
    Falsa f;
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", false, d);
    ArquivosRecortar::guardar("/a/y.pdf", true, d);
    TEST_CHECK(f.prateleira.size() == 2);
    TEST_CHECK(ArquivosRecortar::haRecortados(d));
    ArquivosRecortar::guardar("/a/y.pdf", false, d);
    TEST_CHECK(!ArquivosRecortar::haRecortados(d));
    ArquivosRecortar::guardar("", true, d); // sem caminho: nada
    TEST_CHECK(f.prateleira.size() == 2);
  }

  // Cmd+V sem recortados não faz nada e não solta
  {
    Falsa f;
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", false, d);
    const auto r = ArquivosRecortar::colar("/b", d);
    TEST_CHECK(r.movidos == 0 && r.aviso.empty() && f.soltou == 0 && f.movidos.empty());
  }

  // recortar e colar em outra pasta: move, solta uma vez, prateleira sem recortados
  {
    Falsa f;
    f.noDisco = {"/a/x.pdf", "/a/y.pdf"};
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", true, d);
    ArquivosRecortar::guardar("/a/y.pdf", true, d);
    const auto r = ArquivosRecortar::colar("/b", d);
    TEST_CHECK(r.movidos == 2 && r.erros.empty());
    TEST_CHECK(f.movidos.size() == 2 && f.movidos[0].second == "/b");
    TEST_CHECK(f.soltou == 1 && !ArquivosRecortar::haRecortados(d));
    TEST_CHECK(r.aviso == "2 itens movidos para cá.");
  }

  // um só: frase no singular
  {
    Falsa f;
    f.noDisco = {"/a/x.pdf"};
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", true, d);
    TEST_CHECK(ArquivosRecortar::colar("/b", d).aviso == "1 item movido para cá.");
  }

  // colar na mesma pasta: nada se move, solta (o recorte acabou)
  {
    Falsa f;
    f.noDisco = {"/a/x.pdf"};
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", true, d);
    const auto r = ArquivosRecortar::colar("/a", d);
    TEST_CHECK(r.movidos == 0 && r.jaAqui == 1 && f.movidos.empty() && f.soltou == 1);
    TEST_CHECK(r.aviso == "Já está nesta pasta.");
  }

  // arquivo que sumiu é ignorado; os outros seguem
  {
    Falsa f;
    f.noDisco = {"/a/y.pdf"};
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", true, d);
    ArquivosRecortar::guardar("/a/y.pdf", true, d);
    const auto r = ArquivosRecortar::colar("/b", d);
    TEST_CHECK(r.movidos == 1 && r.sumiram == 1 && r.erros.empty() && f.soltou == 1);
  }

  // tudo sumiu: avisa
  {
    Falsa f;
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", true, d);
    const auto r = ArquivosRecortar::colar("/b", d);
    TEST_CHECK(r.movidos == 0 && r.aviso == "O que estava recortado não existe mais.");
  }

  // falha parcial: o que deu certo move; NÃO solta, para tentar o resto em outra pasta
  {
    Falsa f;
    f.noDisco = {"/a/x.pdf", "/a/y.pdf"};
    f.recusa = {"x.pdf"};
    const auto d = f.dep();
    ArquivosRecortar::guardar("/a/x.pdf", true, d);
    ArquivosRecortar::guardar("/a/y.pdf", true, d);
    const auto r = ArquivosRecortar::colar("/b", d);
    TEST_CHECK(r.movidos == 1 && r.erros.size() == 1 && f.soltou == 0);
    TEST_CHECK(r.erros[0].starts_with("x.pdf: "));
    TEST_CHECK(r.aviso == r.erros[0]);
    // na tentativa seguinte, o que já foi não conta de novo (sumiu da origem) e o que falhou segue recortado
    f.recusa.clear();
    const auto r2 = ArquivosRecortar::colar("/c", d);
    TEST_CHECK(r2.movidos == 1 && r2.sumiram == 1 && f.soltou == 1);
  }

  // mover de verdade: pasta temporária
  {
    const fs::path tmp = fs::temp_directory_path() / ("norvald-recortar-" + std::to_string(::getpid()));
    fs::remove_all(tmp);
    fs::create_directories(tmp / "a" / "pasta");
    fs::create_directories(tmp / "b");
    std::ofstream(tmp / "a" / "x.txt") << "x";
    std::ofstream(tmp / "a" / "pasta" / "f.txt") << "f";
    std::ofstream(tmp / "b" / "x.txt") << "outro";

    // nome já existe no destino: recusa e não apaga nada
    auto r = ArquivosRecortar::moverParaPasta(tmp / "a" / "x.txt", tmp / "b");
    TEST_CHECK(!r.ok && r.erro == "Já existe um item com esse nome aqui.");
    TEST_CHECK(fs::exists(tmp / "a" / "x.txt"));

    // pasta inteira
    r = ArquivosRecortar::moverParaPasta(tmp / "a" / "pasta", tmp / "b");
    TEST_CHECK(r.ok && fs::exists(tmp / "b" / "pasta" / "f.txt") && !fs::exists(tmp / "a" / "pasta"));

    // pasta para dentro dela mesma
    r = ArquivosRecortar::moverParaPasta(tmp / "b" / "pasta", tmp / "b" / "pasta");
    TEST_CHECK(!r.ok && r.erro == "Não dá para mover uma pasta para dentro dela mesma.");

    // destino que não existe, origem que sumiu
    r = ArquivosRecortar::moverParaPasta(tmp / "a" / "x.txt", tmp / "nada");
    TEST_CHECK(!r.ok && r.erro == "A pasta de destino não existe.");
    r = ArquivosRecortar::moverParaPasta(tmp / "a" / "sumiu.txt", tmp / "b");
    TEST_CHECK(!r.ok && r.erro == "O item não existe mais.");

    // arquivo simples
    fs::remove(tmp / "b" / "x.txt");
    r = ArquivosRecortar::moverParaPasta(tmp / "a" / "x.txt", tmp / "b");
    TEST_CHECK(r.ok && fs::exists(tmp / "b" / "x.txt") && !fs::exists(tmp / "a" / "x.txt"));

    fs::remove_all(tmp);
  }
  return 0;
}
