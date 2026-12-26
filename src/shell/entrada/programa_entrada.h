#pragma once

#include "core/timer_manager.h"
#include "render/core/async_texture_cache.h"
#include "render/gl_shared_context.h"
#include "render/render_context.h"
#include "shell/entrada/campo_senha.h"
#include "shell/entrada/estado_tela.h"
#include "shell/entrada/fluxo_entrada.h"
#include "shell/entrada/opcoes_entrada.h"
#include "shell/entrada/sinais_maquina.h"
#include "shell/entrada/tela_entrada.h"
#include "shell/entrada/usuarios_entrada.h"
#include "wayland/wayland_connection.h"

#include <memory>
#include <string>
#include <thread>
#include <vector>

struct KeyboardEvent;
struct wl_output;

namespace norvald::entrada {

  // O programa da tela de entrada: liga Wayland e GL, roda o laço e junta teclado, telas e greetd.
  class ProgramaEntrada {
  public:
    explicit ProgramaEntrada(OpcoesEntrada opcoes);
    ~ProgramaEntrada();
    ProgramaEntrada(const ProgramaEntrada&) = delete;
    ProgramaEntrada& operator=(const ProgramaEntrada&) = delete;

    int rodar(); // devolve um dos kSaida*

  private:
    void vestir(); // as cores e o fundo da pessoa escolhida
    void abrirTelas();
    void laco();
    void tecla(const KeyboardEvent& evento);
    void entrar();
    void concluir(const ResultadoEntrada& resultado);
    void energia(const char* acao, bool& confirmacao);
    void sair(int codigo);
    void publicar();
    void verSenha(bool ver);
    void marcar(const char* nome) const;
    [[nodiscard]] const Sessao& sessaoAtual() const { return m_sessoes[m_sessao]; }

    OpcoesEntrada m_opcoes;
    WaylandConnection m_wayland;
    GlSharedContext m_gl;
    RenderContext m_render;
    AsyncTextureCache m_texturas;
    std::string m_fundo;
    std::vector<std::unique_ptr<TelaEntrada>> m_telas;
    std::vector<wl_output*> m_saidas;
    std::vector<Usuario> m_usuarios;
    std::vector<Sessao> m_sessoes;
    std::size_t m_usuario = 0;
    std::size_t m_sessao = 0;
    CampoSenha m_campo;
    EstadoTela m_estado;
    FluxoEntrada m_fluxo;
    bool m_respondendo = false; // o PAM fez outra pergunta: o próximo Enter a responde
    bool m_perguntaSecreta = true;
    bool m_refazerTelas = false;
    bool m_prontaMarcada = false;
    bool m_vendo = false; // olho aberto
    Timer m_sinais;
    Timer m_fecharOlho;
    Timer m_esquecer; // desfaz a confirmação de desligar/reiniciar
    int m_saida = -1;
    std::jthread m_trabalho; // por último: espera a conversa com o greetd antes de o resto morrer
  };

} // namespace norvald::entrada
