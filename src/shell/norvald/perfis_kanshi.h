#pragma once

// Norvald OS (18/12/2026): o que a tela Telas grava para valer. O sistema usa o kanshi (autostart do wayfire.ini):
// ele troca de perfil quando um monitor entra ou sai. Aqui fica a parte sem efeito colateral: montar o texto do
// perfil, a posição de cada monitor e a troca de um perfil dentro do arquivo existente sem apagar os outros.

#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace norvald::telas {

  struct SaidaKanshi {
    std::string nome;
    bool ativa = true;
    double escala = 1.0;
    int largura = 0; // 0 = não fixa o modo (o kanshi usa o preferido)
    int altura = 0;
    double hz = 0.0;
    int x = 0;
    int y = 0;
  };

  struct PerfilKanshi {
    std::string nome;
    std::vector<SaidaKanshi> saidas;
    std::vector<std::string> exec; // comandos de "exec" do perfil (tampa fechada)
  };

  // 'output HDMI-A-2 enable mode 1920x1080@60Hz position 2560,0 scale 1'
  [[nodiscard]] std::string linhaSaida(const SaidaKanshi& s);
  [[nodiscard]] std::string textoPerfil(const PerfilKanshi& p);

  // onde o externo fica em relação ao interno
  enum class Lado { Direita, Esquerda, Acima, Abaixo };

  struct Retangulo {
    int x = 0;
    int y = 0;
    int largura = 0;
    int altura = 0;
  };

  // Dispõe interno e externos em fila, sem buracos nem sobreposição; devolve [interno, externos...] na ordem de
  // entrada, em coordenadas lógicas. A fila fica alinhada pelo topo (ou pela esquerda, nos lados Acima e Abaixo).
  [[nodiscard]] std::vector<Retangulo> disposicao(
      int larguraInterno, int alturaInterno, const std::vector<std::pair<int, int>>& externos, Lado lado
  );

  // lado em que o primeiro externo está hoje, pelas posições atuais; Direita quando não dá para saber
  [[nodiscard]] Lado ladoAtual(const Retangulo& interno, const Retangulo& externo);

  [[nodiscard]] const char* rotuloLado(Lado l);

  // Arquivo do kanshi: tira os perfis que tratam do mesmo conjunto de saídas e acrescenta o novo no fim.
  // Perfis de outros conjuntos e comentários ficam como estavam.
  [[nodiscard]] std::string substituirPerfil(std::string_view arquivo, const PerfilKanshi& novo);

  // Argumentos do wlr-randr que põem as saídas assim agora, de uma vez só (vale até o kanshi mudar de perfil).
  [[nodiscard]] std::vector<std::string> argsWlrRandr(const std::vector<SaidaKanshi>& saidas);

  // nomes das saídas citadas num bloco de perfil (as linhas "output X ...")
  [[nodiscard]] std::set<std::string> saidasDoBloco(std::string_view bloco);

} // namespace norvald::telas
