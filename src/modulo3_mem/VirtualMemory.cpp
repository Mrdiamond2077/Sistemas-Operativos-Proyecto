#include "VirtualMemory.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

#include "../common/Console.h"
#include "../common/Logger.h"

VirtualMemory::VirtualMemory(int numFrames, int pageSize, int pagesPerFlight, PageAlgorithm alg)
    : numFrames_(numFrames > 0 ? numFrames : 1),
      pageSize_(pageSize > 0 ? pageSize : 64),
      pagesPerFlight_(pagesPerFlight > 0 ? pagesPerFlight : 4),
      alg_(alg),
      frames_(numFrames_) {}

int VirtualMemory::selectVictimFrame() {
    if (alg_ == PageAlgorithm::FIFO) {
        int victim = fifoQueue_.front();
        fifoQueue_.pop_front();
        return victim;
    }
    if (alg_ == PageAlgorithm::LRU) {
        int victim = 0;
        uint64_t oldest = std::numeric_limits<uint64_t>::max();
        for (int f = 0; f < numFrames_; ++f) {
            const auto& fi = frames_[f];
            uint64_t lu = pageTables_[fi.pid][fi.page].lastUsedTick;
            if (lu < oldest) {
                oldest = lu;
                victim = f;
            }
        }
        return victim;
    }
    // Algoritmo del Reloj (Segunda Oportunidad)
    while (true) {
        const auto& fi = frames_[clockHand_];
        auto& pte = pageTables_[fi.pid][fi.page];
        if (!pte.referenced) {
            int victim = clockHand_;
            clockHand_ = (clockHand_ + 1) % numFrames_;
            return victim;
        }
        pte.referenced = false;  // segunda oportunidad
        clockHand_ = (clockHand_ + 1) % numFrames_;
    }
}

TranslationResult VirtualMemory::accessTrace(int pid, const std::string& flightId, int virtualAddr,
                                             const RadarTrace& trace, bool writeOp) {
    std::lock_guard<std::mutex> lk(m_);
    tickCounter_++;
    accesses_++;

    int vPage = (virtualAddr / pageSize_) % pagesPerFlight_;
    int offset = virtualAddr % pageSize_;

    auto& pt = pageTables_[pid];
    if (pt.empty()) pt.resize(pagesPerFlight_);

    TranslationResult res;
    res.pid = pid;
    res.virtualPage = vPage;
    res.offset = offset;
    res.virtualAddress = virtualAddr;

    PageTableEntry& pte = pt[vPage];
    if (pte.present) {
        // Page HIT
        pte.referenced = true;
        if (writeOp) {
            pte.dirty = true;
            frames_[pte.frame].data = trace;
        }
        pte.lastUsedTick = tickCounter_;
        res.frame = pte.frame;
        res.physicalAddress = pte.frame * pageSize_ + offset;
        return res;
    }

    // Page FAULT
    res.pageFault = true;
    faults_++;

    int targetFrame = -1;
    for (int f = 0; f < numFrames_; ++f) {
        if (!frames_[f].occupied) {
            targetFrame = f;
            break;
        }
    }

    if (targetFrame < 0) {
        targetFrame = selectVictimFrame();
        FrameInfo& old = frames_[targetFrame];
        PageTableEntry& oldPte = pageTables_[old.pid][old.page];
        if (oldPte.dirty) {
            uint64_t key = (static_cast<uint64_t>(old.pid) << 16) | static_cast<uint64_t>(old.page);
            swapArea_[key] = old.data;
            oldPte.inSwap = true;
            swapWrites_++;
            res.swapOut = true;
        }
        res.evictedInfo = old.flightId + " (pag " + std::to_string(old.page) + ") de Marco " +
                          std::to_string(targetFrame) + (res.swapOut ? " -> SWAP" : "");
        oldPte.present = false;
        oldPte.frame = -1;
        oldPte.referenced = false;
        oldPte.dirty = false;
    }

    // Cargar nueva página en targetFrame (si estaba en Swap, se recupera)
    uint64_t key = (static_cast<uint64_t>(pid) << 16) | static_cast<uint64_t>(vPage);
    if (pte.inSwap && swapArea_.count(key) && !writeOp) {
        frames_[targetFrame].data = swapArea_[key];
    } else {
        frames_[targetFrame].data = trace;
    }

    frames_[targetFrame].occupied = true;
    frames_[targetFrame].pid = pid;
    frames_[targetFrame].page = vPage;
    frames_[targetFrame].flightId = flightId;

    pte.present = true;
    pte.frame = targetFrame;
    pte.referenced = true;
    pte.dirty = writeOp;
    pte.inSwap = false;
    pte.lastUsedTick = tickCounter_;

    if (alg_ == PageAlgorithm::FIFO) fifoQueue_.push_back(targetFrame);

    res.frame = targetFrame;
    res.physicalAddress = targetFrame * pageSize_ + offset;

    std::ostringstream msg;
    msg << "FALLO DE PAGINA [" << toString(alg_) << "] " << flightId << " DV=" << virtualAddr << " (Pag " << vPage
        << "+Off " << offset << ") -> Marco " << targetFrame << " DF=" << res.physicalAddress;
    if (!res.evictedInfo.empty()) msg << " | Reemplazo: " << res.evictedInfo;
    Logger::log(LogCategory::MEMORIA, "MEMORIA", msg.str(), config().echoMemory);

    return res;
}

void VirtualMemory::printFrames() const {
    std::lock_guard<std::mutex> lk(m_);
    std::lock_guard<std::mutex> clk(Console::mutex());
    std::cout << Color::BOLD << std::left << std::setw(8) << "Marco" << std::setw(10) << "Estado" << std::setw(12)
              << "Vuelo" << std::setw(8) << "Pag" << std::setw(8) << "Ref(R)" << std::setw(8) << "Mod(M)"
              << "UltUso" << Color::RESET << "\n";
    std::cout << std::string(64, '-') << "\n";
    for (int f = 0; f < numFrames_; ++f) {
        const auto& fi = frames_[f];
        if (!fi.occupied) {
            std::cout << std::left << std::setw(8) << f << Color::GRAY << std::setw(10) << "LIBRE" << Color::RESET
                      << "\n";
        } else {
            const auto& pte = pageTables_.at(fi.pid)[fi.page];
            std::cout << std::left << std::setw(8) << f << Color::GREEN << std::setw(10) << "OCUPADO" << Color::RESET
                      << std::setw(12) << fi.flightId << std::setw(8) << fi.page << std::setw(8)
                      << (pte.referenced ? "1" : "0") << std::setw(8) << (pte.dirty ? "1" : "0")
                      << pte.lastUsedTick << "\n";
        }
    }
    std::cout << std::flush;
}

void VirtualMemory::printPageTable(int pid) const {
    std::lock_guard<std::mutex> lk(m_);
    std::lock_guard<std::mutex> clk(Console::mutex());
    auto it = pageTables_.find(pid);
    if (it == pageTables_.end()) {
        std::cout << Color::GRAY << "No hay tabla de paginas para PID " << pid << Color::RESET << std::endl;
        return;
    }
    std::cout << Color::CYAN << "Tabla de Paginas PID=" << pid << ":\n" << Color::RESET;
    std::cout << std::left << std::setw(8) << "Pag" << std::setw(10) << "Presente" << std::setw(8) << "Marco"
              << std::setw(8) << "Swap" << "Ref/Mod\n";
    for (int i = 0; i < (int)it->second.size(); ++i) {
        const auto& p = it->second[i];
        std::cout << std::left << std::setw(8) << i << std::setw(10) << (p.present ? "SI" : "NO") << std::setw(8)
                  << p.frame << std::setw(8) << (p.inSwap ? "SI" : "NO") << (p.referenced ? "R" : "-")
                  << (p.dirty ? "M" : "-") << "\n";
    }
    std::cout << std::flush;
}

void VirtualMemory::printSwap() const {
    std::lock_guard<std::mutex> lk(m_);
    std::lock_guard<std::mutex> clk(Console::mutex());
    std::cout << Color::MAGENTA << "Area de Intercambio (Swap): " << swapArea_.size() << " paginas almacenadas\n"
              << Color::RESET;
    for (const auto& [k, tr] : swapArea_) {
        int pid = static_cast<int>(k >> 16);
        int pg = static_cast<int>(k & 0xFFFF);
        std::cout << "  PID=" << pid << " Pag=" << pg << " Vuelo=" << tr.flightId << " Alt=" << tr.altitudeFt
                  << "ft\n";
    }
    std::cout << std::flush;
}

void VirtualMemory::printStats() const {
    std::lock_guard<std::mutex> lk(m_);
    std::lock_guard<std::mutex> clk(Console::mutex());
    double hr = accesses_ > 0 ? 100.0 * (accesses_ - faults_) / accesses_ : 0.0;
    std::cout << "Algoritmo: " << toString(alg_) << " | Accesos: " << accesses_ << " | Fallos: " << faults_
              << " | Aciertos: " << std::fixed << std::setprecision(1) << hr << "% | Escritas a Swap: " << swapWrites_
              << std::endl;
}
