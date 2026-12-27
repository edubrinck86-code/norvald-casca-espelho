// 20/12/2026 (G5): descoberta da pasta do Google Drive, só com texto e diretório temporário (nunca monta nada).
#include "shell/norvald/arquivos_drive.h"
#include "tests/test_check.h"

#include <filesystem>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace norvald;

int main() {
  const std::string conf = "[gdrive]\ntype = drive\nscope = drive.readonly\n\n[s3x]\ntype = s3\n";
  const auto remotes = ArquivosDrive::remotesDrive(conf);
  TEST_CHECK(remotes.size() == 1 && remotes[0] == "gdrive");

  const std::string mounts =
      "sysfs /sys sysfs rw 0 0\n"
      "s3x: /home/u/Bucket fuse.rclone rw 0 0\n"
      "gdrive: /home/u/Google\\040Drive fuse.rclone rw,nosuid 0 0\n";
  const auto m = ArquivosDrive::montagensRclone(mounts, remotes);
  TEST_CHECK(m.size() == 1 && m[0] == fs::path("/home/u/Google Drive"));
  TEST_CHECK(ArquivosDrive::montagensRclone("sysfs /sys sysfs rw 0 0\n", remotes).empty());

  const fs::path tmp = fs::temp_directory_path() / ("norvald-drive-" + std::to_string(::getpid()));
  fs::remove_all(tmp);
  fs::create_directories(tmp / "gvfs/sftp:host=x");
  // sem montagem: aviso claro, pasta vazia
  auto r = ArquivosDrive::resolver("", conf, tmp / "gvfs");
  TEST_CHECK(r.pasta.empty() && !r.aviso.empty());
  // gvfs montado
  fs::create_directories(tmp / "gvfs/google-drive:host=gmail.com,user=a");
  r = ArquivosDrive::resolver("", conf, tmp / "gvfs");
  TEST_CHECK(r.pasta == tmp / "gvfs/google-drive:host=gmail.com,user=a" && r.aviso.empty());
  // rclone tem prioridade sobre gvfs
  r = ArquivosDrive::resolver(mounts, conf, tmp / "gvfs");
  TEST_CHECK(r.pasta == fs::path("/home/u/Google Drive"));
  // pasta gvfs inexistente não quebra
  r = ArquivosDrive::resolver("", "", tmp / "nao-existe");
  TEST_CHECK(r.pasta.empty());

  fs::remove_all(tmp);
  return 0;
}
