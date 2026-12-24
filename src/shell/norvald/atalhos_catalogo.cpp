#include "shell/norvald/atalhos_catalogo.h"

#include "shell/norvald/tecla_wayfire.h"

#include <algorithm>
#include <cstring>

namespace norvald {

  namespace {

    // Em [command] o binding e o command andam juntos.
    constexpr const char* kBloquear = "sh -c '$HOME/.local/bin/noctalia msg session lock'";
    constexpr const char* kCapturaTela = "sh -c '$HOME/.local/bin/noctalia msg screenshot-fullscreen'";
    constexpr const char* kCapturaRegiao = "sh -c '$HOME/.local/bin/noctalia msg screenshot-region'";
    constexpr const char* kCapturaOpcoes = "sh -c '$HOME/.local/bin/noctalia msg panel-open central capture'";
    constexpr const char* kSair = "sh -c '$HOME/.local/bin/noctalia msg session-menu'";

    // Tabela Mac de 20/12/2026 (proposta do Opus; o Eduardo ajusta). A coluna `mac` é o que se tecla; `padrao` é o que
    // o keyd emite e o Wayfire recebe (keyd-norvald-20-12.conf + wayfire-atalhos-20-12.ini). Os três têm de andar juntos.
    // ordem = ordem na tela
    const std::vector<Atalho> kAtalhos = {
        {"fechar_app", "Fechar o app", "Janelas", "core", "close_top_view", "", "", "<alt> KEY_F4", "Cmd+Q", false},
        {"fechar_janela", "Fechar a janela (dentro do app)", "Janelas", "", "", "", "", "", "Cmd+W", false},
        {"minimizar", "Minimizar", "Janelas", "wm-actions", "minimize", "", "", "<super> KEY_H", "Cmd+H", false},
        {"slot_l", "Encaixar à esquerda", "Janelas", "grid", "slot_l", "", "", "<super> KEY_LEFT", "Ctrl+Cmd+←", false},
        {"slot_r", "Encaixar à direita", "Janelas", "grid", "slot_r", "", "", "<super> KEY_RIGHT", "Ctrl+Cmd+→", false},
        {"slot_c", "Maximizar", "Janelas", "grid", "slot_c", "", "", "<super> KEY_UP", "Ctrl+Cmd+↑", false},
        {"restore", "Voltar ao tamanho anterior", "Janelas", "grid", "restore", "", "", "<super> KEY_DOWN",
         "Ctrl+Cmd+↓", false},
        {"tela_cheia", "Tela cheia", "Janelas", "wm-actions", "toggle_fullscreen", "", "", "<super> KEY_F",
         "Ctrl+Cmd+F", false},
        {"tela_prox", "Mover a janela para a próxima tela", "Janelas", "oswitch", "next_output_with_win", "", "",
         "<super> <shift> KEY_RIGHT", "Ctrl+Cmd+Shift+→", false},
        {"tela_ant", "Mover a janela para a tela anterior", "Janelas", "oswitch", "prev_output_with_win", "", "",
         "<super> <shift> KEY_LEFT", "Ctrl+Cmd+Shift+←", false},
        {"alternar", "Alternar entre apps", "Janelas", "fast-switcher", "activate", "", "", "<alt> KEY_TAB", "Cmd+Tab",
         false},

        {"esp_ant", "Espaço anterior", "Espaços", "vswitch", "binding_left", "", "", "<ctrl> <alt> KEY_LEFT", "Ctrl+←",
         false},
        {"esp_prox", "Próximo espaço", "Espaços", "vswitch", "binding_right", "", "", "<ctrl> <alt> KEY_RIGHT",
         "Ctrl+→", false},
        {"expo", "Ver todos os espaços", "Espaços", "expo", "toggle", "", "", "<super> KEY_TAB", "Ctrl+↑", false},

        // 22/12 (ele): na seleção vale o Ctrl, como no Windows. São do app, não do Wayfire.
        {"arq_somar", "Marcar mais um", "Arquivos", "", "", "", "", "", "Ctrl+Clique", false},
        {"arq_ate", "Marcar até aqui", "Arquivos", "", "", "", "", "", "Shift+Clique", false},
        {"arq_tudo", "Marcar tudo", "Arquivos", "", "", "", "", "", "Cmd+A", false},
        {"arq_desfazer", "Desfazer", "Arquivos", "", "", "", "", "", "Cmd+Z", false},
        {"arq_tamanho", "Tamanho das miniaturas", "Arquivos", "", "", "", "", "", "Ctrl+Roda", false},

        {"lancador", "Lançador", "Sistema", "command", "binding_lancador", "", "", "<super> KEY_SPACE", "Cmd+Espaço",
         false},
        {"arquivos", "Arquivos", "Sistema", "command", "binding_arquivos", "", "", "<super> KEY_E", "Cmd+E", false},
        {"bloquear", "Bloquear a tela", "Sistema", "command", "binding_bloquear", "command_bloquear", kBloquear,
         "<super> KEY_L", "Ctrl+Cmd+Q", false},
        {"captura_tela", "Capturar a tela inteira", "Sistema", "command", "binding_captura_tela",
         "command_captura_tela", kCapturaTela, "<super> <shift> KEY_3", "Cmd+Shift+3", false},
        {"captura_regiao", "Capturar uma região", "Sistema", "command", "binding_captura_regiao",
         "command_captura_regiao", kCapturaRegiao, "<super> <shift> KEY_4", "Cmd+Shift+4", false},
        {"captura_opcoes", "Opções de captura", "Sistema", "command", "binding_captura_opcoes",
         "command_captura_opcoes", kCapturaOpcoes, "<super> <shift> KEY_5", "Cmd+Shift+5", false},
        {"sair", "Desligar ou sair", "Sistema", "command", "binding_sair", "command_sair", kSair,
         "<super> <alt> KEY_ESC", "Cmd+Option+Esc", false},
        // sem tecla no desenho Mac (Super+Q e Super+Enter nunca chegavam do teclado); o Eduardo decide em 21/12
        {"rapido", "Painel rápido", "Sistema", "command", "binding_rapido", "", "", "", "", false},
        {"terminal", "Terminal", "Sistema", "command", "binding_term", "", "", "<super> KEY_ENTER", "", false},
        {"vol_mais", "Volume +", "Sistema", "command", "repeatable_binding_volup", "", "", "KEY_VOLUMEUP", "Volume +",
         false},
        {"vol_menos", "Volume -", "Sistema", "command", "repeatable_binding_voldown", "", "", "KEY_VOLUMEDOWN",
         "Volume -", false},
        {"mudo", "Silenciar", "Sistema", "command", "binding_mute", "", "", "KEY_MUTE", "Mudo", false},
        {"luz_mais", "Brilho +", "Sistema", "command", "repeatable_binding_luzmais", "", "", "KEY_BRIGHTNESSUP",
         "Brilho +", false},
        {"luz_menos", "Brilho -", "Sistema", "command", "repeatable_binding_luzmenos", "", "", "KEY_BRIGHTNESSDOWN",
         "Brilho -", false},
    };

  } // namespace

  const std::vector<Atalho>& AtalhosCatalogo::todos() { return kAtalhos; }

  std::string AtalhosCatalogo::dobrar(std::string_view s) {
    // pares UTF-8 (2 bytes) dos acentos do português
    struct Par {
      const char* de;
      char para;
    };
    static constexpr Par kPares[] = {
        {"á", 'a'}, {"à", 'a'}, {"â", 'a'}, {"ã", 'a'}, {"ä", 'a'}, {"é", 'e'}, {"ê", 'e'}, {"è", 'e'},
        {"í", 'i'}, {"ì", 'i'}, {"ó", 'o'}, {"ô", 'o'}, {"õ", 'o'}, {"ò", 'o'}, {"ú", 'u'}, {"ù", 'u'},
        {"ü", 'u'}, {"ç", 'c'}, {"Á", 'a'}, {"À", 'a'}, {"Â", 'a'}, {"Ã", 'a'}, {"É", 'e'}, {"Ê", 'e'},
        {"Í", 'i'}, {"Ó", 'o'}, {"Ô", 'o'}, {"Õ", 'o'}, {"Ú", 'u'}, {"Ç", 'c'},
    };
    std::string o;
    o.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
      const auto c = static_cast<unsigned char>(s[i]);
      if (c >= 0xC3 && i + 1 < s.size()) {
        bool achou = false;
        for (const auto& p : kPares) {
          if (std::memcmp(s.data() + i, p.de, 2) == 0) {
            o += p.para;
            ++i;
            achou = true;
            break;
          }
        }
        if (achou) {
          continue;
        }
      }
      o += (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : static_cast<char>(c);
    }
    return o;
  }

  std::string AtalhosCatalogo::comboAtual(const Atalho& a) const {
    if (a.secao[0] == '\0') {
      return {};
    }
    const auto v = m_ini.ler(a.secao, a.chave);
    return v ? wayfire::normalizar(*v) : std::string{};
  }

  std::string AtalhosCatalogo::rotuloMac(const Atalho& a) { return a.mac[0] != '\0' ? a.mac : "Sem atalho"; }

  std::vector<AtalhoLinha> AtalhosCatalogo::linhas() const {
    std::vector<AtalhoLinha> r;
    r.reserve(kAtalhos.size());
    for (const auto& a : kAtalhos) {
      // sem seção (atalho do app) ou sem combinação esperada: nada a conferir no ini
      bool ativo = true;
      if (a.secao[0] != '\0' && a.padrao[0] != '\0') {
        const auto v = m_ini.ler(a.secao, a.chave);
        ativo = v && wayfire::contem(*v, a.padrao);
      }
      r.push_back({.def = &a, .combo = comboAtual(a), .ativo = ativo});
    }
    return r;
  }

  std::vector<AtalhoLinha> AtalhosCatalogo::filtrar(const std::vector<AtalhoLinha>& linhas, std::string_view termo) {
    const std::string t = dobrar(termo);
    if (t.empty()) {
      return linhas;
    }
    std::vector<AtalhoLinha> r;
    for (const auto& l : linhas) {
      const std::string alvo = dobrar(l.def->nome) + " " + dobrar(l.def->grupo) + " " + dobrar(rotuloMac(*l.def)) + " " + dobrar(wayfire::legivel(l.combo));
      if (alvo.find(t) != std::string::npos) {
        r.push_back(l);
      }
    }
    return r;
  }

  ResultadoTroca AtalhosCatalogo::trocar(std::string_view id, const KeyChord& acorde) {
    const auto it = std::ranges::find_if(kAtalhos, [&](const Atalho& a) { return id == a.id; });
    if (it == kAtalhos.end()) {
      return {.ok = false, .aviso = "Atalho desconhecido."};
    }
    if (!it->editavel) {
      return {.ok = false, .aviso = "Este atalho não pode ser trocado."};
    }
    const auto combo = wayfire::comboDeAcorde(acorde);
    if (!combo) {
      return {.ok = false, .aviso = "Essa tecla não serve para atalho. Use letras, números, setas ou F1 a F12."};
    }
    if (!wayfire::temModificador(*combo)) {
      return {.ok = false, .aviso = "Use pelo menos uma tecla de apoio (Ctrl, Alt, Super ou Shift)."};
    }
    for (const auto& outro : kAtalhos) {
      if (&outro != &*it && comboAtual(outro) == *combo) {
        return {.ok = false, .aviso = "Já é o atalho de \"" + std::string(outro.nome) + "\"."};
      }
    }
    if (!m_ini.gravar(it->secao, it->chave, *combo)) {
      return {.ok = false, .aviso = "Não consegui gravar o wayfire.ini."};
    }
    // em [command] o binding sem command não faz nada
    if (it->comandoChave[0] != '\0' && !m_ini.ler(it->secao, it->comandoChave)) {
      (void)m_ini.gravar(it->secao, it->comandoChave, it->comando);
    }
    return {.ok = true, .aviso = ""};
  }

  int AtalhosCatalogo::garantirPadroes() {
    int n = 0;
    for (const auto& a : kAtalhos) {
      if (a.secao[0] == '\0' || a.padrao[0] == '\0' || m_ini.ler(a.secao, a.chave)) {
        continue;
      }
      // em [command] um binding sem command não faz nada: só cria quando o catálogo sabe o comando
      if (std::strcmp(a.secao, "command") == 0 && a.comandoChave[0] == '\0') {
        continue;
      }
      // não repete um atalho que já pertence a outro: ficaria um dos dois sem funcionar
      const std::string padrao = wayfire::normalizar(a.padrao);
      bool ocupado = false;
      for (const auto& o : kAtalhos) {
        ocupado = ocupado || (&o != &a && comboAtual(o) == padrao);
      }
      if (ocupado) {
        continue;
      }
      if (m_ini.gravar(a.secao, a.chave, padrao)) {
        ++n;
      }
      if (a.comandoChave[0] != '\0' && !m_ini.ler(a.secao, a.comandoChave) &&
          m_ini.gravar(a.secao, a.comandoChave, a.comando)) {
        ++n;
      }
    }
    // mover janela entre telas é do plugin oswitch, que não vem na lista do core
    const auto plugins = m_ini.ler("core", "plugins");
    if (plugins && (" " + *plugins + " ").find(" oswitch ") == std::string::npos) {
      if (m_ini.gravar("core", "plugins", *plugins + " oswitch")) {
        ++n;
      }
    }
    return n;
  }

} // namespace norvald
