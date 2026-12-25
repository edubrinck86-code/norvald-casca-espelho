#include "shell/norvald/chaves_logica.h"

#include "shell/norvald/armazenamento_pastas.h"
#include "shell/norvald/cofre_logica.h"

#include <charconv>
#include <ctime>
#include <fcntl.h>
#include <sodium.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace norvald {
  namespace {

    std::string dia(std::int64_t quando, const char* formato) {
      const std::time_t t = quando;
      std::tm d{};
      ::localtime_r(&t, &d);
      char b[32];
      return {b, std::strftime(b, sizeof(b), formato, &d)};
    }

    bool escrever(const std::filesystem::path& onde, const std::vector<unsigned char>& b) {
      const int fd = ::open(onde.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
      if (fd < 0) {
        return false;
      }
      std::size_t feito = 0;
      while (feito < b.size()) {
        const auto n = ::write(fd, b.data() + feito, b.size() - feito);
        if (n <= 0) {
          break;
        }
        feito += static_cast<std::size_t>(n);
      }
      const bool ok = feito == b.size() && ::fsync(fd) == 0;
      ::close(fd);
      if (!ok) {
        ::unlink(onde.c_str());
      }
      return ok;
    }

  } // namespace

  std::string ChavesLogica::frase(const std::string& falha, int espera) {
    if (falha.empty()) return "";
    if (falha == "senha_errada") return "Senha incorreta.";
    if (falha == "espere") return "Muitas tentativas. Tente de novo em " + std::to_string(espera) + " segundos.";
    if (falha == "trancado") return "O cofre trancou. Abra de novo com a sua senha.";
    if (falha == "estragado") return "O arquivo do cofre está danificado. As cinco versões anteriores estão guardadas ao lado dele.";
    if (falha == "disco") return "Não deu para gravar no disco. Nada foi mudado.";
    if (falha == "nao_achei") return "Este item não está mais no cofre.";
    if (falha == "endereco") return "Endereço inválido. Ele começa com https:// e tem o nome do site, como https://api.exemplo.com.";
    if (falha == "pedido_velho") return "O app desistiu ou o prazo de 2 minutos passou. Ele pode pedir de novo.";
    if (falha == "ausente") return "O serviço do Cofre não respondeu.";
    return "O cofre recusou o pedido.";
  }

  std::string ChavesLogica::falta(const CofreEntrada& item, bool mudaValor, const std::string& valor) {
    const bool semNome = item.nome.find_first_not_of(" \t\n\r") == std::string::npos;
    if (semNome) return "Dê um nome, para achar depois.";
    if (mudaValor && valor.empty()) return item.tipo == "chave" ? "Cole a chave." : "Digite ou gere uma senha.";
    return "";
  }

  std::string ChavesLogica::subtitulo(const CofreEntrada& item) {
    std::string r;
    const auto junta = [&r](const std::string& t) {
      if (!t.empty()) {
        r += (r.empty() ? "" : " · ") + t;
      }
    };
    junta(item.usuario);
    junta(item.site);
    if (item.tipo == "app") {
      return r;
    }
    if (item.valorDe > 0) {
      junta("desde " + dia(item.valorDe, "%d/%m/%Y"));
    }
    return r;
  }

  std::string ChavesLogica::hora(std::int64_t quando) {
    const std::int64_t agora = std::time(nullptr);
    return dia(quando, "%Y%m%d") == dia(agora, "%Y%m%d") ? dia(quando, "%H:%M") : dia(quando, "%d/%m %H:%M");
  }

  std::string ChavesLogica::uso(const CofreEntrada& c) {
    std::string r = c.usosHoje == 1 ? "1 chamada hoje" : std::to_string(c.usosHoje) + " chamadas hoje";
    r += c.limite > 0 ? ", limite de " + std::to_string(c.limite) : ", sem limite";
    if (c.ultimoUso > 0) {
      r += " · última: " + c.ultimoApp + ", " + hora(c.ultimoUso);
    }
    return r;
  }

  std::string ChavesLogica::evento(const CofreEvento& e) {
    if (e.feito == "usou") return e.app + " usou " + e.chave;
    if (e.feito == "negado") return e.app + " foi impedido de usar " + e.chave;
    if (e.feito == "limite") return e.app + " parou no limite de " + e.chave;
    if (e.feito == "sem_resposta") return e.app + " pediu " + e.chave + " e ficou sem resposta";
    if (e.feito == "regra") return "Você mudou: " + e.app + " com " + e.chave;
    return e.app + " · " + e.chave;
  }

  std::string ChavesLogica::textoDoPedido(const CofrePedido& p) {
    std::string onde = p.endereco.starts_with("https://") ? p.endereco.substr(8) : p.endereco;
    onde = onde.substr(0, onde.find('/'));
    return p.chaveNome + ", para falar com " + onde + ". " + (p.para.empty() ? "Ele não disse para quê." : "Ele diz: " + p.para);
  }

  std::string ChavesLogica::enderecoConhecido(const std::string& nome) {
    static constexpr std::pair<const char*, const char*> kConhecidos[] = {
        {"openrouter", "https://openrouter.ai"},      {"anthropic", "https://api.anthropic.com"},
        {"claude", "https://api.anthropic.com"},      {"openai", "https://api.openai.com"},
        {"deepseek", "https://api.deepseek.com"},     {"github", "https://api.github.com"},
        {"cloudflare", "https://api.cloudflare.com"}, {"gemini", "https://generativelanguage.googleapis.com"},
        {"mistral", "https://api.mistral.ai"},        {"cohere", "https://api.cohere.com"},
        {"groq", "https://api.groq.com"},             {"hugging face", "https://router.huggingface.co"},
    };
    const std::string n = CofreLogica::dobrar(nome);
    for (const auto& [marca, endereco] : kConhecidos) {
      if (n.find(marca) != std::string::npos) {
        return endereco;
      }
    }
    return "";
  }

  int ChavesLogica::limite(const std::string& texto) {
    int n = 0;
    const auto [fim, erro] = std::from_chars(texto.data(), texto.data() + texto.size(), n);
    return erro == std::errc{} && fim == texto.data() + texto.size() && n > 0 ? n : 0;
  }

  void ChavesLogica::aparar(std::string& s) {
    const auto fim = s.find_last_not_of(" \t\n\r");
    s.erase(fim == std::string::npos ? 0 : fim + 1);
    s.erase(0, s.find_first_not_of(" \t\n\r"));
  }

  std::string ChavesLogica::gravarCopia(const std::string& base64) {
    const auto pasta = ArmazenamentoPastas::daConta().documentos;
    return pasta.empty() ? "" : gravarCopia(base64, std::filesystem::path(pasta));
  }

  std::string ChavesLogica::gravarCopia(const std::string& base64, const std::filesystem::path& pasta) {
    std::vector<unsigned char> b(base64.size());
    std::size_t n = 0;
    if (sodium_base642bin(b.data(), b.size(), base64.data(), base64.size(), nullptr, &n, nullptr,
                          sodium_base64_VARIANT_ORIGINAL) != 0
        || n == 0) {
      return "";
    }
    b.resize(n);
    const std::string base = "Cofre " + dia(std::time(nullptr), "%Y-%m-%d");
    for (int k = 1; k < 100; ++k) {
      const auto nome = pasta / (base + (k == 1 ? "" : " (" + std::to_string(k) + ")") + ".kdbx");
      std::error_code erro;
      if (std::filesystem::exists(nome, erro)) {
        continue;
      }
      return escrever(nome, b) ? pasta.filename().string() + "/" + nome.filename().string() : "";
    }
    return "";
  }

} // namespace norvald
