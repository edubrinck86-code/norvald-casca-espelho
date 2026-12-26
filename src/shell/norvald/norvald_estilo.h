#pragma once

// Norvald OS (13/12/2026): cores e medidas do protótipo aprovado (norvald-distro/docs/os/prototipo-noctalia.html).
// Toda tela nossa tira daqui. 21/12/2026: tokens da v4 (cobre, vidro único, aro do espaço); o musgo/verde antigo saiu.

#include "shell/norvald/aro_espaco.h"
#include "ui/palette.h"

#include <cstdint>

namespace norvald::estilo {

  constexpr Color rgb(std::uint32_t hex, float alpha = 1.0F) noexcept {
    return rgba(
        static_cast<float>((hex >> 16) & 0xFF) / 255.0F, static_cast<float>((hex >> 8) & 0xFF) / 255.0F,
        static_cast<float>(hex & 0xFF) / 255.0F, alpha
    );
  }

  // ---- claro e escuro ----
  // Claro = a paleta em uso tem fundo claro. O escuro é o original; o claro é "biblioteca de dia".
  inline bool claro() noexcept { return isLightPalette(); }
  // cor já resolvida (para RoundedRectStyle e afins, que não guardam ColorSpec): vale no momento do desenho
  inline Color porModoCor(Color escuro, Color diurno) noexcept { return claro() ? diurno : escuro; }
  // ColorSpec que acompanha a troca de modo na hora, sem reconstruir a tela
  inline ColorSpec porModo(Color escuro, Color diurno) noexcept {
    ColorSpec s = fixedColorSpec(escuro);
    s.fixedLight = diurno;
    return s;
  }
  // literal que só existe no escuro; no claro vale o papel do tema (o escuro fica cor por cor)
  inline ColorSpec noEscuro(Color escuro, ColorRole diurno) noexcept {
    ColorSpec s = fixedColorSpec(escuro);
    s.lightRole = diurno;
    return s;
  }
  // tinta castanha das linhas no claro e creme dos cartões (nada de branco puro)
  inline constexpr std::uint32_t kLinhaClara = 0x3a2c1c;
  inline constexpr std::uint32_t kCartaoClaro = 0xfbf6ea;
  // fio/véu: no escuro a base é o pergaminho e2d2ba; no claro, a tinta castanha
  inline Color fioCor(float escuro, float diurno) noexcept {
    return porModoCor(rgb(0xe2d2ba, escuro), rgb(kLinhaClara, diurno));
  }
  inline ColorSpec fio(float escuro, float diurno) noexcept {
    return porModo(rgb(0xe2d2ba, escuro), rgb(kLinhaClara, diurno));
  }

  // ---- v4 "biblioteca na chuva" (21/12/2026): tokens do protótipo aprovado (docs/os/v4/casca/LOTE-UX-V4.md) ----
  // Vidro único: o Wayfire desfoca por trás (regra blur do noctalia-panel/dock); janelas e Central ficam mais fechadas.
  // 22/12 (ele: "padronização do blur e opacidade em todas as telas, como nos espaços"): o vidro é a cor Surface do
  // tema, a mesma que a Noctalia usa no fundo dos painéis; duas opacidades só, e o Wayfire desfoca todas
  // 22/12 (ele, print sobre mármore claro: "as pastas mais escuras, a ilha mais clara"): com papel claro, 0,56 e 0,80
  // viram dois materiais. Uma opacidade só para o OS inteiro; o nome "janela" fica só por compatibilidade.
  inline constexpr float kAlfaVidro = 0.72F;
  inline constexpr float kAlfaVidroJanela = kAlfaVidro;
  inline ColorSpec vidro(float a = kAlfaVidro) noexcept { return colorSpecFromRole(ColorRole::Surface, a); }
  // cartão cheio, para ficar sobre foto nítida: ali o vidro deixaria o detalhe da imagem brigar com o texto (24/12/2026)
  inline ColorSpec opaco() noexcept { return vidro(1.0F); }
  inline ColorSpec opacoHover() noexcept { return porModo(rgb(0x27322c), rgb(0xfffaf0)); }
  inline ColorSpec vidroJanela() noexcept { return vidro(kAlfaVidroJanela); }
  inline Color corVidro(float a = kAlfaVidro) noexcept { return colorForRole(ColorRole::Surface, a); }
  // aro: o fio de 1 px em volta do vidro. 22/12 (ele: "o aro cobre ao invés do sistema decidir"): sempre cobre, não
  // muda com a cor do tema nem com a do espaço. É o ÚNICO aro; painel, ilha, dica, aviso, dock e login usam este.
  inline constexpr float alfaAro = 0.38F; // era 0,60; ele: "deixa mais sutil"
  inline ColorSpec aro() noexcept { return fixedColorSpec(rgb(kCobreEspaco, alfaAro)); }
  inline ColorSpec aroCheio() noexcept { return fixedColorSpec(rgb(kCobreEspaco, 1.0F)); } // só o retrato da entrada

  // 22/12 (ele: "tem que verificar se a escolha reflete no OS todo… senão a UX fica fixa no que eu escolhi"):
  // o "cobre" é a COR DO TEMA escolhida em Configurações > Papel de parede > Cores do tema (theme.accent vira o papel
  // Primary da paleta). Nada na casca escreve #c8834f à mão: tudo passa por aqui e muda junto com a escolha.
  inline ColorSpec cobre(float alpha = 1.0F) noexcept { return colorSpecFromRole(ColorRole::Primary, alpha); }
  inline Color corDestaque(float alpha = 1.0F) noexcept { return colorForRole(ColorRole::Primary, alpha); }
  // tons da mesma cor (botão principal: hover mais claro, pressionado mais escuro)
  inline Color corDestaqueClara(float t = 0.18F) noexcept {
    const Color c = corDestaque();
    return rgba(c.r + (1.0F - c.r) * t, c.g + (1.0F - c.g) * t, c.b + (1.0F - c.b) * t, 1.0F);
  }
  inline Color corDestaqueEscura(float t = 0.12F) noexcept {
    const Color c = corDestaque();
    return rgba(c.r * (1.0F - t), c.g * (1.0F - t), c.b * (1.0F - t), 1.0F);
  }
  // no claro, clarear tiraria contraste: usa o próprio destaque
  inline ColorSpec cobreClaro() noexcept {
    ColorSpec s = fixedColorSpec(corDestaqueClara(0.35F));
    s.lightRole = ColorRole::Primary;
    return s;
  }
  inline ColorSpec sucesso() noexcept { return porModo(rgb(0x3d6b48), rgb(0x1f4029)); } // o que deu certo
  inline ColorSpec lareira() noexcept { return porModo(rgb(0xe0a15e), rgb(0x573700)); } // o que pede atenção
  inline ColorSpec erro() noexcept { return porModo(rgb(0xd9826f), rgb(0x701f17)); }

  // texto: vem da paleta (on_surface e on_surface_variant); o terceiro nível não tem papel no tema
  inline ColorSpec tinta() noexcept { return colorSpecFromRole(ColorRole::OnSurface); }
  inline ColorSpec tinta2() noexcept { return colorSpecFromRole(ColorRole::OnSurfaceVariant); }
  inline ColorSpec tinta3() noexcept { return porModo(rgb(0xa69c89), rgb(0x353d34)); }
  // linhas: rgba(226,210,186,.11) e .22
  inline ColorSpec linha() noexcept { return fio(0.11F, 0.14F); }
  inline ColorSpec linhaForte() noexcept { return fio(0.22F, 0.28F); }

  // fontes: corpo em Plex; hora, datas e títulos grandes em Caslon (o Opus instala e troca a do sistema)
  inline constexpr const char* fonteCorpo = "IBM Plex Sans";
  inline constexpr const char* fonteSerifa = "Libre Caslon Text";
  inline constexpr const char* fonteMono = "IBM Plex Mono,monospace"; // código; sem a Plex Mono, a mono do sistema
  // leitura de texto corrido: mesma largura confortável do nv-md (~72 letras), igual nos dois desenhistas
  inline constexpr float medidaLeitura = 680.0F;

  // régua única de espaçamento (4,8,12,16,20,24): texto >=16 do cartão, >=20 do painel; 8 entre linhas, 12 entre blocos
  // 22/12 (ele: "o respiro no ChromeOS conversa com tudo do OS, é algo que o nosso não faz"): a RÉGUA DE ESPAÇO.
  // Eram 293 espaçamentos em 19 valores diferentes. Agora quatro, com papel definido; nada fora deles:
  //   rColado 4  ícone e rótulo, coisas que andam juntas
  //   rGrupo  8  dentro de um grupo: linhas pequenas, chips, botões lado a lado
  //   rBloco 16  entre blocos; respiro de controle compacto (dock, dica, pílula, linha)
  //   rCartao 24 respiro de cartão e de painel; espaço entre cartões
  // 1–2 px ficam fora da régua: são fios e ajustes ópticos, não espaço.
  inline constexpr float rColado = 4.0F;
  inline constexpr float rGrupo = 8.0F;
  inline constexpr float rBloco = 16.0F;
  inline constexpr float rCartao = 24.0F;
  inline constexpr float alturaLinhaAjuste = 56.0F; // linha de ajuste da Central, como no ChromeOS
  inline constexpr float e1 = 4.0F;
  inline constexpr float e2 = 8.0F;
  inline constexpr float e3 = 12.0F;
  inline constexpr float e4 = 16.0F;
  inline constexpr float e5 = 20.0F;
  inline constexpr float e6 = 24.0F;

  // cantos: ilha/pílula 999, painel 26 (espiada) / 22, cartão 14 (concêntrico: dentro = fora - espaçamento), controle 10
  inline constexpr float raioIlha = 999.0F;
  inline constexpr float raioPainel = 22.0F; // todo painel que flutua
  inline constexpr float raioPainelEspiado = raioPainel;
  inline constexpr float raioFlutuante = 14.0F; // dica, aviso, menu
  inline constexpr float raioControle = 10.0F;

  // movimento (ms): hover <=90; entrada 240-380; saída 140-200; intenção de hover; folga ao fechar
  inline constexpr int msHover = 90;
  inline constexpr int msEntrada = 280;
  inline constexpr int msSaida = 180;
  inline constexpr int msIntencaoIlha = 250;
  inline constexpr int msIntencaoEstante = 320;
  inline constexpr int msIntencaoDock = 450;
  inline constexpr int msFolgaFechar = 280;

  // ---- nomes antigos (outros arquivos ainda usam): reapontados para os valores v4 ----
  // cartões (.rp-desl, .rp-tog, .rp-linha): .05; quadro do ícone: .09; hover: .08/.10; navHover/busca: .07
  // 22/12 (auditoria, AUDITORIA-UX-22-12.md): três níveis de superfície. O cartão a 5% sumia no vidro (medido: a
  // tela dava 92% escuro e 8% papel); a 9% ele lê como camada e forma os "30%".
  //   nível 0: o vidro (vidro / vidroJanela) · nível 1: cartão 9% · nível 2: elevado ou hover 13%
  // no claro o cartão é papel mais claro (sobe o nível e ajuda o contraste); o resto escurece com tinta
  inline ColorSpec cartao() noexcept { return porModo(rgb(0xe2d2ba, 0.09F), rgb(kCartaoClaro, 0.50F)); }
  inline ColorSpec cartaoHover() noexcept { return porModo(rgb(0xe2d2ba, 0.13F), rgb(kCartaoClaro, 0.75F)); }
  inline ColorSpec quadro() noexcept { return fio(0.11F, 0.08F); }
  inline ColorSpec iconeHover() noexcept { return fio(0.13F, 0.10F); }
  inline ColorSpec navHover() noexcept { return fio(0.09F, 0.07F); }
  inline ColorSpec fioCartao() noexcept { return fio(0.10F, 0.13F); }

  // escala de tipo (auditoria 22/12): eram 24 tamanhos; agora 5 papéis + herói
  inline constexpr float tLegenda = 11.5F;   // rótulos, horários, contagens
  inline constexpr float tCorpo = 13.0F;     // listas, botões, texto
  inline constexpr float tSubtitulo = 15.0F; // nome em cartão, cabeçalho de coluna (Plex 600)
  inline constexpr float tTitulo = 18.0F;    // nome do painel/app (Caslon)
  inline constexpr float tDisplay = 28.0F;   // dia da semana, hora grande (Caslon)
  inline constexpr float tHeroi = 34.0F;     // exceção: temperatura, hora da Central (Caslon); o bloqueio tem a sua (88)
  // 22/12 (ele: "padronizar o tamanho das letras e o estilo"): só estes tamanhos. Caslon só em tTitulo, tDisplay e
  // tHeroi; o resto é Plex. Peso 600 só em tSubtitulo e títulos; o corpo é 400. Rótulo apagado = tinta2, nunca cinza.
  // ícones: dentro de texto · botão · lista · destaque
  inline constexpr float iTexto = 14.0F;
  inline constexpr float iBotao = 16.0F;
  inline constexpr float iLista = 20.0F;
  inline constexpr float iDestaque = 24.0F;
  // botão: 3 tipos (principal em cobre cheio, secundário em cartão, fantasma), 2 alturas
  inline constexpr float alturaBotao = 32.0F;
  inline constexpr float alturaBotaoCompacto = 28.0F;
  inline constexpr float raioBotao = 10.0F;
  inline constexpr float respiroBotao = 14.0F;
  inline constexpr float respiroBotaoCompacto = 12.0F;
  inline ColorSpec transparente() noexcept { return fixedColorSpec(clearColor()); }
  // 21/12: o destaque (antigo musgo, que seguia o papel de parede) agora é o cobre fixo; a tinta por cima é o on_primary da paleta
  inline ColorSpec destaque(float alpha = 1.0F) noexcept { return cobre(alpha); }
  inline ColorSpec sobreDestaque() noexcept { return colorSpecFromRole(ColorRole::OnPrimary); }
  // o --ambar antigo vira a luz de lareira
  inline ColorSpec ambar() noexcept { return lareira(); }

  // medidas do #rapido
  inline constexpr float larguraRapido = 380.0F;
  inline constexpr float raioCartao = 14.0F; // v4: cartão 14
  inline constexpr float raioLinha = 12.0F;
  inline constexpr float raioQuadro = 10.0F;
  inline constexpr float raioIcone = 9.0F;
  inline constexpr float ladoQuadro = 36.0F;
  inline constexpr float ladoIcone = 32.0F;
  inline constexpr float alturaInterruptor = 58.0F;

  // medidas do #central (Configurações)
  inline constexpr float larguraNav = 210.0F;
  inline constexpr float raioPilula = 20.0F;
  inline constexpr float raioCartaoAjustes = 13.0F;
  inline constexpr float tituloSecao = tTitulo; // 22/12: era 20, fora da escala

} // namespace norvald::estilo
