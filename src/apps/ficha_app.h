#pragma once

#include <string>

namespace norvald::apps {

  // Quem o app é para o sistema: o nome da janela, o do barramento e o da pasta onde guarda o que é só dele.
  struct FichaApp {
    std::string id;     // "norvald-tarefas": app_id, .desktop e pasta de estado
    std::string barramento; // "br.com.norvald.Tarefas"
    std::string titulo;
    bool guardaSegredo = false; // sem core dump nem ptrace
  };

} // namespace norvald::apps
