#pragma once

// Norvald: a primeira página da ilha (Agenda, Tarefas, Hoje e Avisos), no lugar da página inicial deles. O mês e os
// eventos vêm do calendário do Noctalia; os avisos, do histórico deles. As tarefas esperam o app (27/12/2026).

#include "core/timer_manager.h"
#include "shell/calendar/calendar_view.h"
#include "shell/control_center/control_center_services.h"
#include "shell/control_center/tab.h"

#include <cstdint>

class Button;
class ScrollView;

namespace norvald::ilha {

  class Pagina : public Tab {
  public:
    explicit Pagina(const ControlCenterServices& servicos);

    std::unique_ptr<Flex> create() override;
    void setActive(bool active) override;
    void onClose() override;

  private:
    void doLayout(Renderer& renderer, float largura, float altura) override;
    void doUpdate(Renderer& renderer) override;

    std::unique_ptr<Flex> agenda(float s);
    std::unique_ptr<Flex> tarefas(float s);
    std::unique_ptr<Flex> hoje(float s);
    void horaEData();
    void refazerMes();
    void refazerEventos();
    void refazerAvisos();
    void escolher(calendar_view::Date dia, int mudaMes);
    void irParaHoje();
    void abrirAviso(std::uint32_t id);

    ControlCenterServices m_svc;
    bool m_ouvindo = false;

    Flex* m_raiz = nullptr;
    Flex* m_colAgenda = nullptr;
    Flex* m_colHoje = nullptr;
    Label* m_semana = nullptr;
    Label* m_numeroDaSemana = nullptr;
    Label* m_data = nullptr;
    Label* m_hora = nullptr;
    Button* m_proximo = nullptr;
    Label* m_proximoQuando = nullptr;
    Label* m_proximoNome = nullptr;
    Label* m_mes = nullptr;
    Flex* m_pocoDoMes = nullptr;
    Flex* m_grade = nullptr;
    Label* m_diaEscolhido = nullptr;
    Button* m_voltar = nullptr;
    ScrollView* m_eventos = nullptr;
    Label* m_quantosAvisos = nullptr;
    Flex* m_contaAvisos = nullptr;
    Button* m_limpar = nullptr;
    ScrollView* m_avisos = nullptr;

    calendar_view::Date m_escolhido;
    calendar_view::EventListState m_estadoDosEventos;
    int m_mesesAdiante = 0;
    int m_hojeDesenhado = 0;
    bool m_mesSujo = true;
    bool m_avisosSujos = true;
    std::uint64_t m_serieDosAvisos = 0;
    Timer m_minuto;
  };

} // namespace norvald::ilha
