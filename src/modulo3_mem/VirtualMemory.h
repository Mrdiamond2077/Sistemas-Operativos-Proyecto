#pragma once
// =============================================================================
//  MÓDULO 3 (Diego) - VirtualMemory.h
//  Subsistema de Memoria Virtual del Radar de Tráfico:
//   - Tabla de páginas por vuelo (PID -> páginas virtuales)
//   - Marcos de memoria física simulada
//   - Traducción de direcciones: DirVirtual(pid, página, offset) -> DirFísica
//   - Manejo de Fallos de Página y espacio Swap simulado
//   - Algoritmos de reemplazo: FIFO, LRU y Reloj (Segunda Oportunidad)
// =============================================================================
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../common/Config.h"

struct RadarTrace {
    std::string flightId;
    double lat = 8.2885;   // Puerto Ordaz (SVPR)
    double lon = -62.7604;
    int altitudeFt = 0;
    int speedKts = 0;
};

struct PageTableEntry {
    bool present = false;
    int frame = -1;
    bool referenced = false;  // bit R (Reloj)
    bool dirty = false;       // bit M (Modificada -> requiere escribir a Swap)
    bool inSwap = false;
    uint64_t lastUsedTick = 0;
};

struct FrameInfo {
    bool occupied = false;
    int pid = -1;
    int page = -1;
    std::string flightId;
    RadarTrace data;
};

struct TranslationResult {
    bool pageFault = false;
    bool swapOut = false;
    bool invalidAddress = false;
    int pid = 0;
    int virtualPage = 0;
    int offset = 0;
    int virtualAddress = 0;
    int frame = 0;
    int physicalAddress = 0;
    std::string evictedInfo;
};

class VirtualMemory {
public:
    VirtualMemory(int numFrames, int pageSize, int pagesPerFlight, PageAlgorithm alg);

    // Registra una traza de radar en la dirección virtual (pid, virtualAddr)
    TranslationResult accessTrace(int pid, const std::string& flightId, int virtualAddr, const RadarTrace& trace,
                                  bool writeOp = true);

    void printFrames() const;
    void printPageTable(int pid) const;
    void printSwap() const;
    void printStats() const;

    int accesses() const {
        std::lock_guard<std::mutex> lk(m_);
        return accesses_;
    }
    int pageFaults() const {
        std::lock_guard<std::mutex> lk(m_);
        return faults_;
    }
    int swapWrites() const {
        std::lock_guard<std::mutex> lk(m_);
        return swapWrites_;
    }
    int swapIns() const {
        std::lock_guard<std::mutex> lk(m_);
        return swapIns_;
    }
    double hitRate() const {
        std::lock_guard<std::mutex> lk(m_);
        return accesses_ > 0 ? 100.0 * (accesses_ - faults_) / accesses_ : 0.0;
    }

private:
    int selectVictimFrame();

    int numFrames_;
    int pageSize_;
    int pagesPerFlight_;
    PageAlgorithm alg_;

    std::vector<FrameInfo> frames_;
    std::unordered_map<int, std::vector<PageTableEntry>> pageTables_;
    std::unordered_map<uint64_t, RadarTrace> swapArea_;  // clave = (pid << 16) | page

    std::deque<int> fifoQueue_;
    int clockHand_ = 0;
    uint64_t tickCounter_ = 0;

    int accesses_ = 0;
    int faults_ = 0;
    int swapWrites_ = 0;
    int swapIns_ = 0;
    mutable std::mutex m_;
};
