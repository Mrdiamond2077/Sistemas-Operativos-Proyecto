#pragma once
// =============================================================================
//  MÓDULO 1 (Aracelis) - CpuScheduler.h
//  La Torre de Control actúa como una CPU monoprocesador. Este planificador
//  decide, tick a tick, qué vuelo usa la CPU (procesa su autorización).
//  Se usa igual en la comparación "offline" y en la simulación en tiempo real.
// =============================================================================
#include <deque>
#include <string>
#include <vector>

#include "../common/Config.h"
#include "FlightPCB.h"

class CpuScheduler {
public:
    CpuScheduler(CpuAlgorithm alg, int quantum, bool aging, int agingInterval,
                 FlightState onBurstDone = FlightState::TERMINADO);

    // Un vuelo entra a la cola de listos (estado LISTO)
    void admit(FlightPCB* p, int now);

    // Decide quién ejecuta el próximo tick (aplica desalojo si corresponde).
    // Devuelve nullptr si la CPU queda ociosa.
    FlightPCB* dispatch(int now);

    // Registra que el vuelo en ejecución consumió 1 tick. true = terminó su ráfaga.
    bool tickExecuted(int now);

    FlightPCB* running() const { return running_; }
    const std::deque<FlightPCB*>& readyQueue() const { return ready_; }
    std::string readyQueueString() const;
    int dispatches() const { return dispatches_; }
    int preemptions() const { return preemptions_; }
    CpuAlgorithm algorithm() const { return alg_; }

    // Eventos ocurridos (desalojos, aging) para registrarlos en la bitácora
    std::vector<std::string> takeEvents();

private:
    std::deque<FlightPCB*>::iterator bestCandidate();
    void preemptRunning(int now, const std::string& reason);

    CpuAlgorithm alg_;
    int quantum_;
    bool aging_;
    int agingInterval_;
    FlightState onBurstDone_;

    std::deque<FlightPCB*> ready_;
    std::vector<FlightPCB*> admitted_;  // todos los vuelos admitidos, para medir espera real
    FlightPCB* running_ = nullptr;
    int quantumUsed_ = 0;
    int dispatches_ = 0;
    int preemptions_ = 0;
    std::vector<std::string> events_;
};
