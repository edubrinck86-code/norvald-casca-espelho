// Norvald OS: as tarefas inventadas do NORVALD_DEMO. Nada aqui é de ninguém.
#include "shell/norvald/google_tarefas.h"

#include "shell/norvald/tarefas_datas.h"

#include <format>

namespace norvald {

  void GoogleTarefas::semearDemo(const std::string& modo) {
    if (modo == "carregando") {
      return;
    }
    if (modo == "sem-conta") {
      m_situacao = Situacao::SemConta;
      m_erro = "Sem acesso ao Google pelas Contas on-line";
      return;
    }
    m_lido = true;
    m_listas = {{"l0", "Minhas tarefas"}, {"l1", "Casa"}, {"l2", "Estudos"}, {"l3", "Sistema"}};
    if (modo == "sem-rede") {
      m_situacao = Situacao::SemRede;
      m_erro = "Google sem resposta";
    }
    if (modo == "vazio") {
      return;
    }
    const std::string hoje = tarefas::hojeIso();
    int n = 0;
    const auto nova = [&](std::size_t lista, const char* titulo, const char* notas, int dias, bool temData = true,
                          const char* pai = "") {
      Tarefa t;
      t.listaId = m_listas[lista].id;
      t.lista = m_listas[lista].nome;
      t.id = std::format("demo-{}", ++n);
      t.titulo = titulo;
      t.notas = notas;
      t.vence = temData ? tarefas::somarDias(hoje, dias) : std::string{};
      t.posicao = std::format("{:020}", n);
      t.pai = pai;
      m_tarefas.push_back(std::move(t));
    };
    nova(3, "Atualizar o conversor de documentos", "Trocar o arquivo de exemplo e rodar os testes.\n\n"
         "etiqueta:lab\n\nprioridade:urgente", -3);
    nova(1, "Ligar para o contador", "prioridade:media", -1);
    nova(3, "Rodar a bateria de testes", "Depois da conversão.\n\netiqueta:lab\n\nprioridade:alta\n\nhora:14:00", 0);
    nova(3, "Desenhar as telas novas", "prioridade:urgente", 0);          // demo-4
    nova(1, "Responder sobre o orçamento", "prioridade:media\n\netiqueta:email", 0);
    nova(2, "Conferir a lista de leitura", "", 0);
    nova(2, "Revisar o artigo", "etiqueta:escrita\n\nprioridade:alta", 1);
    nova(1, "Pagar a conta de luz", "prioridade:alta\n\nhora:09:00", 1);
    nova(3, "Painel de custo", "prioridade:media", 2);
    nova(0, "Revisar a semana", "hora:22:00", 4);
    nova(1, "Pagar a fatura do cartão", "prioridade:alta", 8);
    nova(2, "Enviar o resumo do curso", "prioridade:urgente", 22);
    nova(2, "Organizar as anotações", "", 0, false);
    nova(0, "Comprar tinta", "etiqueta:rua", 0, false);
    nova(0, "Ideia: tela de atividade", "", 0, false);
    nova(3, "Tela de e-mail", "", 0, true, "demo-4");
    nova(3, "Tela de agenda", "", 0, true, "demo-4");
    // uma com origem, para o botão "Abrir origem" (link de exemplo, não aponta para nada)
    m_tarefas[2].origem = "norvald://exemplo/relatorio.md#2:1?v=1&t=bateria";
    const auto feita = [&](std::size_t lista, const char* titulo, int diasAtras, std::vector<Tarefa>& onde) {
      Tarefa t;
      t.listaId = m_listas[lista].id;
      t.lista = m_listas[lista].nome;
      t.id = std::format("demo-{}", ++n);
      t.titulo = titulo;
      t.feita = true;
      t.concluidaEm = tarefas::somarDias(hoje, -diasAtras) + "T15:00:00Z";
      onde.push_back(std::move(t));
    };
    feita(3, "Conversão com OCR", 0, m_tarefas);
    feita(3, "Esquema do banco de dados", 2, m_antigas);
    feita(1, "Trocar a lâmpada da sala", 5, m_antigas);
  }

} // namespace norvald
