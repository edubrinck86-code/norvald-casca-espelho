// 22/12/2026: o que os botões do aviso prometem, os avisos que já não respondem e a repetição da faixa.
#include "dbus/mpris/mpris_service.h"
#include "notification/notification_manager.h"
#include "shell/norvald/musica_site.h"
#include "shell/norvald/aviso_janela.h"
#include "system/desktop_entry.h"
#include "shell/norvald/repetir_faixa.h"
#include "tests/test_check.h"

using namespace norvald;

int main() {
  TEST_CHECK(avisoPedeJanela("default", ""));
  TEST_CHECK(avisoPedeJanela("app.abrir", "Abrir"));
  TEST_CHECK(avisoPedeJanela("x", "Ver mensagem"));
  TEST_CHECK(avisoPedeJanela("x", "Open"));
  TEST_CHECK(!avisoPedeJanela("mark-as-read-moz", "Marcar como lida"));
  TEST_CHECK(!avisoPedeJanela("x", "Verificar depois"));
  TEST_CHECK(!avisoPedeJanela("x", "Excluir"));

  Notification n{};
  n.appName = "Thunderbird";
  TEST_CHECK(appDoAviso(n) == "thunderbird");
  n.desktopEntry = "org.Exemplo.App.desktop";
  TEST_CHECK(appDoAviso(n) == "org.exemplo.app");
  n.desktopEntry = "google-chrome";
  TEST_CHECK(appDoAviso(n).empty());

  // o Chrome assina tudo; o site instalado como app passa a assinar o próprio aviso
  {
    const auto app = [](const char* id, const char* nome, const char* exec) {
      DesktopEntry e;
      e.id = id;
      e.name = nome;
      e.exec = e.execLower = exec;
      return e;
    };
    const std::vector<DesktopEntry> apps = {
        app("google-chrome", "Google Chrome", "/usr/bin/google-chrome-stable %u"),
        app("web", "Web", "epiphany"),
        app("chrome-aaa-Default", "WhatsApp Web", "google-chrome --app-id=aaa"),
        app("chrome-bbb-Default", "Apple Music", "google-chrome --app-id=bbb"),
    };
    TEST_CHECK(appDoSite("web.whatsapp.com", apps) == &apps[2]);
    TEST_CHECK(appDoSite("music.apple.com", apps) == &apps[3]);
    TEST_CHECK(appDoSite("exemplo.com", apps) == nullptr);
    TEST_CHECK(appDoSite("", apps) == nullptr && appDoSite("web", apps) == nullptr);

    const auto pedido = [](const char* corpo) {
      NotificationRequest r;
      r.appName = "Google Chrome";
      r.desktopEntry = "google-chrome";
      r.body = corpo;
      return r;
    };
    auto zap = pedido("web.whatsapp.com\n\nmusic.apple.com\n\nduas linhas");
    zap.actions = {"default", "Activate", "settings", "Configurações"};
    vestirAvisoDeSite(zap, apps);
    TEST_CHECK(zap.actions == std::vector<std::string>({"default", "Activate"}));
    TEST_CHECK(zap.appName == "WhatsApp Web" && zap.desktopEntry == "chrome-aaa-Default");
    TEST_CHECK(zap.body == "music.apple.com\n\nduas linhas"); // só a primeira linha diz a origem
    Notification deSite{};
    deSite.appName = zap.appName;
    deSite.desktopEntry = zap.desktopEntry;
    TEST_CHECK(appDoAviso(deSite) == "chrome-aaa-default");
    auto semTexto = pedido("web.whatsapp.com");
    vestirAvisoDeSite(semTexto, apps);
    TEST_CHECK(semTexto.appName == "WhatsApp Web" && semTexto.body.empty());
    auto outro = pedido("exemplo.com\n\noi");
    vestirAvisoDeSite(outro, apps);
    TEST_CHECK(outro.appName == "Google Chrome" && outro.body == "exemplo.com\n\noi");
    auto alheio = pedido("web.whatsapp.com\n\noi"); // outro app escrevendo o endereço não vira WhatsApp
    alheio.appName = "correio";
    alheio.desktopEntry.reset();
    vestirAvisoDeSite(alheio, apps);
    TEST_CHECK(alheio.appName == "correio");
  }

  // clique: a ação do app primeiro; sem ela, a origem; sem origem, o aviso fica
  {
    NotificationManager m;
    std::string aberta;
    m.setOrigem({.chegou = {},
                 .tem = [](const Notification& a) { return a.appName == "correio"; },
                 .abrir = [&](const Notification& a) { aberta = a.summary; }});
    const auto novo = [&](const char* de, const char* titulo, bool comAcao) {
      NotificationRequest r;
      r.appName = de;
      r.summary = titulo;
      r.sender = ":1.7";
      if (comAcao) {
        r.actions = {"default", ""};
      }
      return m.addOrReplace(std::move(r));
    };
    const auto sem = novo("correio", "sem acao", false);
    TEST_CHECK(m.clicavel(sem) && m.clicar(sem, "") && aberta == "sem acao");
    aberta.clear();
    const auto com = novo("correio", "com acao", true);
    TEST_CHECK(m.clicar(com, "") && aberta.empty()); // o app cuida
    const auto velho = novo("correio", "velho", true);
    m.remetenteSaiu(":1.7");
    TEST_CHECK(m.clicavel(velho) && m.clicar(velho, "") && aberta == "velho");
    const auto script = novo("script", "nada", false);
    TEST_CHECK(!m.clicavel(script) && !m.clicar(script, ""));
  }

  Notification daCasca{};
  daCasca.origin = NotificationOrigin::Internal;
  daCasca.appName = "Motor";
  TEST_CHECK(comandoDoAviso(daCasca) == "settings-open motor");
  daCasca.appName = "Norvald";
  TEST_CHECK(comandoDoAviso(daCasca).empty());
  daCasca.origin = NotificationOrigin::External;
  daCasca.appName = "Motor";
  TEST_CHECK(comandoDoAviso(daCasca).empty()); // app de fora não comanda a casca

  // a ação avisa quem sobe a janela; depois que o app fecha, o aviso guardado perde os botões
  {
    NotificationManager m;
    std::string feita;
    m.setAcaoFeitaCallback([&](const Notification& aviso, const std::string& chave) {
      feita = aviso.appName + ":" + chave;
    });
    const auto novo = [&](const char* titulo) {
      NotificationRequest r;
      r.appName = "correio";
      r.summary = titulo;
      r.sender = ":1.7";
      r.actions = {"default", "", "lida", "Marcar como lida"};
      return m.addOrReplace(std::move(r));
    };
    const auto a = novo("um");
    TEST_CHECK(m.responde(a));
    TEST_CHECK(m.invokeAction(a, "lida"));
    TEST_CHECK(feita == "correio:lida");
    TEST_CHECK(!m.responde(a));

    const auto b = novo("dois");
    TEST_CHECK(m.close(b, CloseReason::Expired));
    TEST_CHECK(m.responde(b)); // o balão sumiu, mas o app ainda escuta
    m.remetenteSaiu(":1.9");
    TEST_CHECK(m.responde(b));
    m.remetenteSaiu(":1.7");
    TEST_CHECK(!m.responde(b));
    TEST_CHECK(!m.invokeAction(b, "lida"));
  }

  // repetir: com LoopStatus o player faz; sem ele (Chrome) a casca repete só a faixa
  {
    MprisPlayerInfo p;
    p.temLoop = true;
    TEST_CHECK(proximaRepeticao(p, false) == Repeticao::Lista);
    p.loopStatus = "Playlist";
    TEST_CHECK(proximaRepeticao(p, false) == Repeticao::Faixa);
    p.loopStatus = "Track";
    TEST_CHECK(proximaRepeticao(p, false) == Repeticao::Nao);

    MprisPlayerInfo c;
    TEST_CHECK(!proximaRepeticao(c, false).has_value());
    c.canSeek = true;
    c.lengthUs = 200'000'000;
    TEST_CHECK(proximaRepeticao(c, false) == Repeticao::Faixa);
    TEST_CHECK(repeticaoDe(c, true) == Repeticao::Faixa);
    TEST_CHECK(proximaRepeticao(c, true) == Repeticao::Nao);
    // com a extensão, o player do Chrome passa a valer como os outros
    c.busName = "org.mpris.MediaPlayer2.chromium.instance1";
    c.title = "Um";
    const auto site = lerEstadoDoSite(R"({"repetir":"lista","modos":["nao","lista","faixa"],"titulo":"Um"})");
    TEST_CHECK(site.has_value() && repeticaoDe(comSite(c, site), false) == Repeticao::Lista);
    TEST_CHECK(proximaRepeticao(comSite(c, site), false) == Repeticao::Faixa);
    TEST_CHECK(proximoModoDoSite(*site) == "faixa");
    c.title = "Outra"; // quem toca é outra aba
    TEST_CHECK(!comSite(c, site).temLoop && !comSite(c, std::nullopt).temLoop);
    c.playbackStatus = "Playing"; // na troca de faixa o título chega depois; o site tocando decide
    auto trocando = *site;
    trocando.tocando = true;
    TEST_CHECK(comSite(c, trocando).temLoop);
    c.playbackStatus = "Paused";
    TEST_CHECK(!comSite(c, trocando).temLoop);
    const auto tempo = lerEstadoDoSite(
        R"({"repetir":"nao","modos":["nao"],"titulo":"Um","tocando":true,"posicao":60.5,"duracao":200,"em":1000})");
    TEST_CHECK(tempo.has_value() && tempo->duracao == 200.0 && posicaoDoSite(*tempo, 11000) == 70.5);
    TEST_CHECK(posicaoDoSite(*tempo, 0) == 60.5 && posicaoDoSite(*tempo, 999000) == 200.0); // relógio atrasado; fim da faixa
    auto parado = *tempo;
    parado.tocando = false;
    TEST_CHECK(posicaoDoSite(parado, 11000) == 60.5);
    const auto video = lerEstadoDoSite(R"({"repetir":"nao","modos":["nao","faixa"],"titulo":""})");
    TEST_CHECK(video.has_value() && proximoModoDoSite(*video) == "faixa"); // sem lista, pula
    for (const char* ruim : {"", "[]", "{}", R"({"repetir":null,"modos":["nao"]})", R"({"repetir":"x","modos":["nao"]})", R"({"repetir":"nao","modos":7})"}) {
      TEST_CHECK(!lerEstadoDoSite(ruim).has_value());
    }
  }
  TEST_CHECK(!esperaParaRepetir(0, 0, 1.0).has_value());
  TEST_CHECK(esperaParaRepetir(0, 200'000'000, 1.0) == 4000);
  TEST_CHECK(esperaParaRepetir(197'000'000, 200'000'000, 1.0) == 2100);
  TEST_CHECK(esperaParaRepetir(199'500'000, 200'000'000, 1.0) == 0);
  TEST_CHECK(esperaParaRepetir(197'000'000, 200'000'000, 2.0) == 600);
  return 0;
}
