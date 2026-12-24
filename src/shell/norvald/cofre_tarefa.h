#pragma once

// Trabalho do Cofre fora da linha principal: a resposta volta para ela, e só se a página ainda existir.

#include "core/deferred_call.h"

#include <functional>
#include <memory>
#include <sodium.h>
#include <string>
#include <thread>
#include <utility>

namespace norvald {

  template <typename T>
  void emSegundoPlano(std::weak_ptr<bool> vivo, std::function<T()> trabalho, std::function<void(T&)> fim) {
    std::thread([vivo = std::move(vivo), trabalho = std::move(trabalho), fim = std::move(fim)] {
      auto r = std::make_shared<T>(trabalho());
      DeferredCall::callLater([vivo, fim, r] {
        if (!vivo.expired()) {
          fim(*r);
        }
      });
    }).detach();
  }

  inline void zerarTexto(std::string& s) {
    if (!s.empty()) {
      sodium_memzero(s.data(), s.size());
    }
    s.clear();
  }

} // namespace norvald
