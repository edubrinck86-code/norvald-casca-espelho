#pragma once

// Norvald OS: o que se manda ao Google Calendar (API v3). Só monta endereços e corpos: quem fala com a rede é
// google_agenda_escrita. Nunca há convidados, e todo endereço de escrita leva sendUpdates=none.

#include "shell/norvald/agenda_tempo.h"

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace norvald::agenda {

  [[nodiscard]] std::string urlDosEventos(std::string_view agendaId); // POST (criar)
  [[nodiscard]] std::string urlDoEvento(std::string_view agendaId, std::string_view eventoId); // PATCH, DELETE
  [[nodiscard]] std::string urlDeMover(
      std::string_view agendaId, std::string_view eventoId, std::string_view destino
  );
  [[nodiscard]] std::string urlDeLer(std::string_view agendaId, std::string_view eventoId); // GET (série)

  [[nodiscard]] nlohmann::json corpoDeCriar(const Rascunho& r, Fuso fuso);
  // Só o que mudou, para não reescrever por cima do que a tela não mostra inteiro. Objeto vazio = nada a mandar.
  [[nodiscard]] nlohmann::json corpoDeAlterar(const Rascunho& antes, const Rascunho& depois, Fuso fuso);

  // "Todos" numa série: a mudança de hora feita numa vez aplicada à primeira (o mestre), no fuso da série.
  // Sem valor quando mudou o dia ou o tipo (hora ↔ dia inteiro): aí só "este" é limpo.
  [[nodiscard]] bool serieAceita(const Rascunho& antes, const Rascunho& depois, Fuso fuso);
  [[nodiscard]] std::optional<nlohmann::json> corpoDaSerie(
      const nlohmann::json& mestre, const Rascunho& antes, const Rascunho& depois, Fuso fuso
  );

  // Texto puro a partir da descrição do Google (que pode vir em HTML).
  [[nodiscard]] std::string semHtml(std::string_view s);

} // namespace norvald::agenda
