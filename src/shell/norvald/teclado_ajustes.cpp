#include "shell/norvald/teclado_ajustes.h"

#include <fstream>

namespace norvald {

  namespace {

    constexpr const char* kLayoutNorvald = "norvald";
    // os padrões do input.xml do Wayfire 0.9
    constexpr const char* kRepeticaoAtraso = "400";
    constexpr const char* kRepeticaoTaxa = "40";

    // tira espaços para comparar "leftmeta = layer(cmd)" com "leftmeta=layer(cmd)"
    bool temLinha(const std::string& arquivo, const std::string& alvo) {
      std::ifstream f(arquivo);
      std::string linha;
      while (std::getline(f, linha)) {
        std::string s;
        for (const char c : linha) {
          if (c != ' ' && c != '\t') {
            s += c;
          }
        }
        if (s == alvo) {
          return true;
        }
      }
      return false;
    }

  } // namespace

  std::string TecladoAjustes::layoutAtual() const { return m_ini.ler("input", "xkb_layout").value_or("us"); }

  std::string TecladoAjustes::nomeDoLayout(const std::string& codigo) {
    if (codigo == kLayoutNorvald) return "Norvald GB Mac";
    if (codigo == "br") return "Português (Brasil)";
    if (codigo == "us") return "Inglês (EUA)";
    if (codigo == "gb") return "Inglês (Reino Unido)";
    return codigo;
  }

  bool TecladoAjustes::restaurar() {
    bool ok = m_ini.gravar("input", "xkb_layout", kLayoutNorvald);
    ok = m_ini.gravar("input", "kb_repeat_delay", kRepeticaoAtraso) && ok;
    ok = m_ini.gravar("input", "kb_repeat_rate", kRepeticaoTaxa) && ok;
    // variante e opções só se alguém pôs algo: o layout próprio já traz o que precisa
    for (const char* chave : {"xkb_variant", "xkb_options"}) {
      const auto v = m_ini.ler("input", chave);
      if (v && !v->empty()) {
        ok = m_ini.gravar("input", chave, "") && ok;
      }
    }
    return ok;
  }

  std::string TecladoAjustes::descricaoCommand(const std::string& arquivoKeyd) {
    if (temLinha(arquivoKeyd, "leftmeta=layer(cmd)")) {
      return "Faz os atalhos de sempre: copiar, colar, abrir, salvar";
    }
    return "Tecla Super do sistema";
  }

  std::string TecladoAjustes::descricaoOption(const std::string& arquivoKeyd) {
    if (temLinha(arquivoKeyd, "leftalt=layer(opt)")) {
      return "Escreve acentos e símbolos (#, €), como no Mac";
    }
    return "Tecla Alt do sistema";
  }

} // namespace norvald
