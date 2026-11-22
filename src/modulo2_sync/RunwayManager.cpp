#include "RunwayManager.h"

#include <iostream>

#include "../common/Console.h"
#include "../common/Logger.h"

RunwayManager::RunwayManager(int numRunways, int numTaxiways, int airspaceCapacity)
    : numRunways_(numRunways > 0 ? numRunways : 1),
      numTaxiways_(numTaxiways > 0 ? numTaxiways : 1),
      runwayBusy_(numRunways_, false),
      runwayOwner_(numRunways_, ""),
      taxiwayBusy_(numTaxiways_, false),
      taxiwayOwner_(numTaxiways_, ""),
      airspaceSem_(airspaceCapacity > 0 ? airspaceCapacity : 1) {}

void RunwayManager::enterAirspace(const std::string& flightId) {
    airspaceSem_.acquire();
    Logger::log(LogCategory::SYNC, "SEMAFORO", flightId + " ingreso al espacio aereo controlado.", false);
}

void RunwayManager::leaveAirspace(const std::string& flightId) {
    airspaceSem_.release();
    Logger::log(LogCategory::SYNC, "SEMAFORO", flightId + " libero cupo del espacio aereo.", false);
}

ResourceAllocation RunwayManager::acquireRunwayAndTaxiway(const std::string& flightId, bool emergency) {
    int r = -1;
    int t = -1;
    {
        std::unique_lock<std::mutex> lk(m_);
        if (emergency) waitingEmergencies_++;

        auto findFree = [](const std::vector<bool>& v) -> int {
            for (int i = 0; i < (int)v.size(); ++i)
                if (!v[i]) return i;
            return -1;
        };

        // Espera condicional: si no es emergencia y hay emergencias esperando, cede el paso
        cv_.wait(lk, [&] {
            if (!emergency && waitingEmergencies_ > 0) return false;
            return findFree(runwayBusy_) >= 0 && findFree(taxiwayBusy_) >= 0;
        });

        if (emergency) waitingEmergencies_--;

        r = findFree(runwayBusy_);
        t = findFree(taxiwayBusy_);
        runwayBusy_[r] = true;
        runwayOwner_[r] = flightId;
        taxiwayBusy_[t] = true;
        taxiwayOwner_[t] = flightId;
        totalGrants_++;
    }

    // Log fuera del mutex: la E/S del disco virtual no bloquea las concesiones.
    Logger::log(LogCategory::SYNC, "PISTA",
                flightId + " adquirio Pista #" + std::to_string(r + 1) + " y Rodaje #" + std::to_string(t + 1) +
                    (emergency ? " [EMERGENCIA]" : ""),
                true);

    return {r, t};
}

void RunwayManager::releaseRunwayAndTaxiway(const std::string& flightId, const ResourceAllocation& alloc) {
    {
        std::lock_guard<std::mutex> lk(m_);
        if (alloc.runwayId >= 0 && alloc.runwayId < numRunways_) {
            runwayBusy_[alloc.runwayId] = false;
            runwayOwner_[alloc.runwayId].clear();
        }
        if (alloc.taxiwayId >= 0 && alloc.taxiwayId < numTaxiways_) {
            taxiwayBusy_[alloc.taxiwayId] = false;
            taxiwayOwner_[alloc.taxiwayId].clear();
        }
    }
    Logger::log(LogCategory::SYNC, "PISTA",
                flightId + " libero Pista #" + std::to_string(alloc.runwayId + 1) + " y Rodaje #" +
                    std::to_string(alloc.taxiwayId + 1),
                true);
    cv_.notify_all();
}

void RunwayManager::printStatus() const {
    std::lock_guard<std::mutex> lk(m_);
    std::lock_guard<std::mutex> clk(Console::mutex());
    std::cout << Color::CYAN << "Estado de Pistas y Calles de Rodaje:\n" << Color::RESET;
    for (int i = 0; i < numRunways_; ++i) {
        std::cout << "  Pista #" << (i + 1) << ": "
                  << (runwayBusy_[i] ? (std::string(Color::RED) + "OCUPADA por " + runwayOwner_[i])
                                     : (std::string(Color::GREEN) + "LIBRE"))
                  << Color::RESET << "\n";
    }
    for (int i = 0; i < numTaxiways_; ++i) {
        std::cout << "  Rodaje #" << (i + 1) << ": "
                  << (taxiwayBusy_[i] ? (std::string(Color::YELLOW) + "OCUPADA por " + taxiwayOwner_[i])
                                      : (std::string(Color::GREEN) + "LIBRE"))
                  << Color::RESET << "\n";
    }
    std::cout << std::flush;
}

int RunwayManager::totalGrants() const {
    std::lock_guard<std::mutex> lk(m_);
    return totalGrants_;
}
