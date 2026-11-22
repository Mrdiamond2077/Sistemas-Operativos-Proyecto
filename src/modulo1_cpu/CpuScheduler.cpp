#include "CpuScheduler.h"

#include "../modulo2_sync/Aging.h"

CpuScheduler::CpuScheduler(CpuAlgorithm alg, int quantum, bool aging, int agingInterval, FlightState onBurstDone)
    : alg_(alg), quantum_(quantum < 1 ? 1 : quantum), aging_(aging), agingInterval_(agingInterval),
      onBurstDone_(onBurstDone) {}

void CpuScheduler::admit(FlightPCB* p, int now) {
    p->state = FlightState::LISTO;
    if (p->arrivalTime < 0) p->arrivalTime = now;
    ready_.push_back(p);
    admitted_.push_back(p);
}

// Elige el mejor candidato de la cola de listos según el algoritmo.
// En empates gana el que está antes en la cola (orden de llegada).
std::deque<FlightPCB*>::iterator CpuScheduler::bestCandidate() {
    auto best = ready_.begin();
    switch (alg_) {
        case CpuAlgorithm::FCFS:
        case CpuAlgorithm::ROUND_ROBIN:
            return ready_.begin();  // el primero que llegó / el siguiente en la cola circular
        case CpuAlgorithm::SJF:
        case CpuAlgorithm::SRTF:
            for (auto it = ready_.begin(); it != ready_.end(); ++it)
                if ((*it)->remainingTime < (*best)->remainingTime) best = it;
            return best;
        case CpuAlgorithm::PRIORIDAD:
            for (auto it = ready_.begin(); it != ready_.end(); ++it)
                if ((*it)->priority < (*best)->priority) best = it;
            return best;
    }
    return best;
}

void CpuScheduler::preemptRunning(int now, const std::string& reason) {
    events_.push_back("DESALOJO: " + running_->flightId + " vuelve a LISTO (" + reason + ")");
    running_->state = FlightState::LISTO;
    ready_.push_back(running_);
    running_ = nullptr;
    preemptions_++;
    (void)now;
}

FlightPCB* CpuScheduler::dispatch(int now) {
    // 1) ¿Hay que desalojar al vuelo que está en la CPU?
    if (running_ && !ready_.empty()) {
        switch (alg_) {
            case CpuAlgorithm::SRTF: {
                FlightPCB* c = *bestCandidate();
                if (c->remainingTime < running_->remainingTime)
                    preemptRunning(now, c->flightId + " tiene rafaga restante menor: " +
                                            std::to_string(c->remainingTime) + " < " +
                                            std::to_string(running_->remainingTime));
                break;
            }
            case CpuAlgorithm::PRIORIDAD: {
                FlightPCB* c = *bestCandidate();
                if (c->priority < running_->priority)
                    preemptRunning(now, c->flightId + " tiene mayor prioridad: " + std::to_string(c->priority) +
                                            " < " + std::to_string(running_->priority));
                break;
            }
            case CpuAlgorithm::ROUND_ROBIN:
                if (quantumUsed_ >= quantum_) preemptRunning(now, "quantum de " + std::to_string(quantum_) + " agotado");
                break;
            default:  // FCFS y SJF son NO expropiativos
                break;
        }
    }
    if (running_ && alg_ == CpuAlgorithm::ROUND_ROBIN && quantumUsed_ >= quantum_) quantumUsed_ = 0;  // nadie más: nuevo quantum

    // 2) Si la CPU está libre, seleccionar el siguiente vuelo
    if (!running_ && !ready_.empty()) {
        auto it = bestCandidate();
        running_ = *it;
        ready_.erase(it);
        running_->state = FlightState::EJECUCION;
        if (running_->startTime < 0) running_->startTime = now;
        quantumUsed_ = 0;
        dispatches_++;
    }
    return running_;
}

bool CpuScheduler::tickExecuted(int now) {
    if (!running_) return false;
    running_->remainingTime--;
    quantumUsed_++;

    // Espera real: todo vuelo admitido que no esté en CPU ni haya terminado.
    // Antes solo se contaban los vuelos en ready_, subestimando la espera.
    for (FlightPCB* p : admitted_) {
        if (p == running_ || p->finishTime >= 0) continue;
        p->waitingTime++;
        if (aging_ && alg_ == CpuAlgorithm::PRIORIDAD && !p->emergency) {
            int aged = Aging::agedPriority(p->basePriority, p->waitingTime, agingInterval_);
            if (aged < p->priority) {
                events_.push_back("AGING: " + p->flightId + " lleva " + std::to_string(p->waitingTime) +
                                  " ticks esperando -> prioridad " + std::to_string(p->priority) + " => " +
                                  std::to_string(aged));
                p->priority = aged;
            }
        }
    }

    if (running_->remainingTime <= 0) {
        running_->finishTime = now + 1;
        running_->state = onBurstDone_;
        running_ = nullptr;
        return true;
    }
    return false;
}

std::string CpuScheduler::readyQueueString() const {
    std::string s = "[";
    for (size_t i = 0; i < ready_.size(); ++i) {
        if (i) s += ", ";
        s += ready_[i]->flightId + "(p" + std::to_string(ready_[i]->priority) + ",r" +
             std::to_string(ready_[i]->remainingTime) + ")";
    }
    return s + "]";
}

std::vector<std::string> CpuScheduler::takeEvents() {
    std::vector<std::string> out;
    out.swap(events_);
    return out;
}
