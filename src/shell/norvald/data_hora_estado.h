#pragma once

// Norvald OS (20/12/2026): o que a página "Data, hora e idioma" lembra entre reconstruções (como armazenamento_estado.h).

#include "shell/norvald/data_hora.h"
#include "shell/norvald/idioma_sistema.h"

#include <string>
#include <vector>

namespace norvald {

  struct DataHoraEstado {
    std::string busca; // fuso: texto digitado
    std::string aviso; // última falha de escrita (senha cancelada, sem polkit...)
    std::vector<std::string> fusos; // lidos uma vez ao abrir a página
    std::vector<OpcaoIdioma> idiomas;
    std::string cidade; // localização do clima: texto digitado, só vale ao clicar em Usar
    EstadoDataHora hora;
    EscolhaLocale locale;
    int lendo = 0;       // respostas que faltam chegar
    bool fresco = false; // redesenho pedido pela própria leitura: não lê de novo
    bool redesenhar = false;
  };

} // namespace norvald
