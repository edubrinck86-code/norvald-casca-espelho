#pragma once
// 20/12/2026 (G5): descobre onde o Google Drive está montado para o Arquivos navegar nele. Só lê (nunca monta, nunca
// chama rclone/nautilus). O motor NUNCA lê o Drive: aqui é só o navegador de pastas.
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  struct DriveResolvido {
    std::filesystem::path pasta; // vazio = sem montagem
    std::string aviso;           // preenchido quando pasta está vazia
  };

  class ArquivosDrive {
  public:
    // Remotes do tipo "drive" no texto de rclone.conf (nomes, sem os dois pontos).
    static std::vector<std::string> remotesDrive(std::string_view rcloneConf);

    // Pontos de montagem fuse.rclone no texto de /proc/self/mounts, só os de remote do tipo drive.
    // Lê o texto, não toca no disco: stat em FUSE morto trava a casca.
    static std::vector<std::filesystem::path> montagensRclone(std::string_view mounts,
                                                              const std::vector<std::string>& remotesDrive);

    // Entradas "google-drive:*" dentro de <gvfs> (montagem do GNOME Contas on-line).
    static std::vector<std::filesystem::path> montagensGvfs(const std::filesystem::path& gvfs);

    static DriveResolvido resolver(std::string_view mounts, std::string_view rcloneConf,
                                   const std::filesystem::path& gvfs);

    // Lê /proc/self/mounts, ~/.config/rclone/rclone.conf e $XDG_RUNTIME_DIR/gvfs.
    static DriveResolvido resolverDoSistema();

    static constexpr std::string_view kAvisoDesconectado =
        "Drive não está conectado. Conecte em Configurações › Contas ou monte o rclone.";
  };

} // namespace norvald
