#include "shell/norvald/google_tarefas_api.h"

#include "net/uri.h"

#include <nlohmann/json.hpp>

namespace norvald::tarefas::api {
  namespace {

    std::string texto(const nlohmann::json& j, const char* campo) {
      const auto it = j.find(campo);
      return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
    }

    std::optional<nlohmann::json> objeto(std::string_view corpo) {
      auto j = nlohmann::json::parse(corpo, nullptr, false);
      if (!j.is_object() || (j.contains("items") && !j["items"].is_array())) {
        return std::nullopt;
      }
      return j;
    }

    // o Google guarda só o dia, mas quer o formato completo
    std::string due(std::string_view iso) { return std::string(iso) + "T00:00:00.000Z"; }

  } // namespace

  std::optional<Pagina<ListaDeTarefas>> lerListas(std::string_view corpo) {
    const auto j = objeto(corpo);
    if (!j) return std::nullopt;
    Pagina<ListaDeTarefas> p;
    for (const auto& l : j->value("items", nlohmann::json::array())) {
      if (l.is_object()) p.itens.push_back({texto(l, "id"), texto(l, "title")});
    }
    p.proxima = texto(*j, "nextPageToken");
    return p;
  }

  std::optional<Pagina<Tarefa>> lerTarefas(std::string_view corpo, const ListaDeTarefas& lista) {
    const auto j = objeto(corpo);
    if (!j) return std::nullopt;
    Pagina<Tarefa> p;
    for (const auto& t : j->value("items", nlohmann::json::array())) {
      if (!t.is_object()) continue;
      Tarefa s;
      s.listaId = lista.id;
      s.lista = lista.nome;
      s.id = texto(t, "id");
      s.titulo = texto(t, "title");
      s.notas = texto(t, "notes");
      s.vence = texto(t, "due").substr(0, 10);
      s.feita = texto(t, "status") == "completed";
      s.posicao = texto(t, "position");
      s.pai = texto(t, "parent");
      s.concluidaEm = texto(t, "completed");
      p.itens.push_back(std::move(s));
    }
    p.proxima = texto(*j, "nextPageToken");
    return p;
  }

  std::string lerId(std::string_view corpo) {
    const auto j = objeto(corpo);
    return j ? texto(*j, "id") : std::string{};
  }

  std::string urlDasListas() { return std::string(kBase) + "/users/@me/lists"; }

  std::string urlDaLista(std::string_view listaId) {
    return std::string(kBase) + "/lists/" + uri::encodeComponent(std::string(listaId)) + "/tasks";
  }

  std::string urlDaTarefa(std::string_view listaId, std::string_view id) {
    return urlDaLista(listaId) + "/" + uri::encodeComponent(std::string(id));
  }

  std::string urlDeMover(std::string_view listaId, std::string_view id, std::string_view destino,
                         std::string_view pai, std::string_view anterior) {
    std::string url = urlDaTarefa(listaId, id) + "/move";
    char sep = '?';
    const auto juntar = [&](std::string_view chave, std::string_view valor) {
      if (valor.empty()) return;
      url += sep;
      url += std::string(chave) + "=" + uri::encodeComponent(std::string(valor));
      sep = '&';
    };
    juntar("destinationTasklist", destino);
    juntar("parent", pai);
    juntar("previous", anterior);
    return url;
  }

  std::string corpoDeCriar(std::string_view titulo, std::string_view notas, std::string_view vence) {
    nlohmann::json j{{"title", std::string(titulo)}};
    if (!notas.empty()) j["notes"] = std::string(notas);
    if (!vence.empty()) j["due"] = due(vence);
    return j.dump();
  }

  std::string corpoDeEditar(const Edicao& e) {
    nlohmann::json j = nlohmann::json::object();
    if (e.titulo) j["title"] = *e.titulo;
    if (e.notas) j["notes"] = *e.notas;
    if (e.vence) {
      j["due"] = e.vence->empty() ? nlohmann::json(nullptr) : nlohmann::json(due(*e.vence));
    }
    return j.dump();
  }

  std::string corpoDeConcluir(bool feita) {
    const nlohmann::json j = feita ? nlohmann::json{{"status", "completed"}}
                                   : nlohmann::json{{"status", "needsAction"}, {"completed", nullptr}};
    return j.dump();
  }

  std::string corpoDeLista(std::string_view nome) { return nlohmann::json{{"title", std::string(nome)}}.dump(); }

} // namespace norvald::tarefas::api
