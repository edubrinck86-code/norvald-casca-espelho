#pragma once

// Norvald: grade de apps aprovada em 21/12 (docs/os/v4/claro/capturas/papel-claro/06-grade-apps.png). Abre pelo botão
// de apps do dock; a lista deles (LauncherPanel) segue inteira no Cmd+Espaço e na lupa da barra.
// Quem lista, procura e abre é o AppProvider deles; aqui só há a tela.

#include "launcher/app_provider.h"
#include "render/animation/animation_manager.h"
#include "shell/panel/panel.h"
#include "system/icon_resolver.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

class Box;
class CompositorPlatform;
class ConfigService;
class Flex;
class Image;
class Input;
class ScrollView;

class GradeApps : public Panel {
public:
  GradeApps(ConfigService* config, CompositorPlatform* platform);

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;
  void onIconThemeChanged() override;

  float preferredWidth() const override;
  float preferredHeight() const override;
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::Exclusive; }
  InputArea* initialFocusArea() const override;

  void setOnAppLaunch(std::function<void()> callback) { m_onAppLaunch = std::move(callback); }

private:
  struct Item {
    LauncherResult app;
    Flex* linha = nullptr;
    Flex* corpo = nullptr;
    Flex* quadro = nullptr;
    Image* imagem = nullptr;
    std::string caminho;
    bool pronto = false;
  };

  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;
  void refazerGrade();
  void animarEntrada();
  void pararEntrada();
  void escolher(std::size_t indice);
  void pintar(std::size_t indice, bool sobre);
  void apertar(Flex* quadro, bool baixo);
  void abrir(std::size_t indice);
  bool tecla(std::uint32_t sym, std::uint32_t modifiers);
  [[nodiscard]] std::size_t contarApps() const;

  AppProvider m_apps;
  IconResolver m_icones{true};
  std::function<void()> m_onAppLaunch;

  Flex* m_raiz = nullptr;
  Input* m_entrada = nullptr;
  ScrollView* m_rolagem = nullptr;
  std::vector<Item> m_itens;
  std::vector<Flex*> m_linhas;
  std::vector<AnimationManager::Id> m_entradaIds;
  std::string m_busca;
  std::size_t m_escolhido = 0;
  bool m_temEscolha = false;
  bool m_gradeSuja = false;
  bool m_entradaPendente = false;
};
