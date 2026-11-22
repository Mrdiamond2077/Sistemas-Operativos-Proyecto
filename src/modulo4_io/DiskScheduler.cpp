#include "DiskScheduler.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <random>

#include "../common/Console.h"

DiskPlanResult DiskScheduler::schedule(DiskAlgorithm alg, int initialHead, int maxCylinders,
                                       const std::vector<BaggageRequest>& requests, bool directionUp) {
    DiskPlanResult res;
    res.alg = alg;
    if (maxCylinders < 1) maxCylinders = 1;  // defensa contra API pública con parámetros inválidos
    res.initialHead = std::clamp(initialHead, 0, maxCylinders - 1);

    if (requests.empty()) return res;

    std::vector<int> pending;
    pending.reserve(requests.size());
    for (const auto& r : requests) {
        pending.push_back(std::clamp(r.cylinder, 0, maxCylinders - 1));
    }

    int head = res.initialHead;
    auto moveTo = [&](int target) {
        res.totalMovement += std::abs(target - head);
        head = target;
        res.sequence.push_back(target);
    };

    switch (alg) {
        case DiskAlgorithm::FCFS:
            for (int c : pending) moveTo(c);
            break;

        case DiskAlgorithm::SSTF: {
            std::vector<bool> used(pending.size(), false);
            for (size_t step = 0; step < pending.size(); ++step) {
                int bestIdx = -1;
                int bestDist = maxCylinders + 1;
                for (size_t i = 0; i < pending.size(); ++i) {
                    if (!used[i]) {
                        int d = std::abs(pending[i] - head);
                        if (d < bestDist) {
                            bestDist = d;
                            bestIdx = static_cast<int>(i);
                        }
                    }
                }
                used[bestIdx] = true;
                moveTo(pending[bestIdx]);
            }
            break;
        }

        case DiskAlgorithm::SCAN: {
            std::vector<int> left, right;
            for (int c : pending) {
                if (c < head) left.push_back(c);
                else right.push_back(c);
            }
            std::sort(left.begin(), left.end(), std::greater<int>());
            std::sort(right.begin(), right.end());

            if (directionUp) {
                for (int c : right) moveTo(c);
                // SCAN real llega siempre al extremo antes de invertir, aunque
                // no haya solicitudes del lado opuesto.
                if (head != maxCylinders - 1) moveTo(maxCylinders - 1);
                for (int c : left) moveTo(c);
            } else {
                for (int c : left) moveTo(c);
                if (head != 0) moveTo(0);
                for (int c : right) moveTo(c);
            }
            break;
        }

        case DiskAlgorithm::CLOOK: {
            std::vector<int> left, right;
            for (int c : pending) {
                if (c < head) left.push_back(c);
                else right.push_back(c);
            }
            std::sort(left.begin(), left.end());
            std::sort(right.begin(), right.end());

            if (directionUp) {
                for (int c : right) moveTo(c);
                for (int c : left) moveTo(c);
            } else {
                std::sort(left.begin(), left.end(), std::greater<int>());
                std::sort(right.begin(), right.end(), std::greater<int>());
                for (int c : left) moveTo(c);
                for (int c : right) moveTo(c);
            }
            break;
        }
    }

    res.averageSeek = static_cast<double>(res.totalMovement) / requests.size();
    return res;
}

std::vector<BaggageRequest> DiskScheduler::generateRandomRequests(int count, int maxCylinders, unsigned seed) {
    std::mt19937 rng(seed);
    if (maxCylinders < 1) maxCylinders = 1;
    std::uniform_int_distribution<int> cylD(0, maxCylinders - 1);
    std::uniform_int_distribution<int> flD(100, 999);
    std::vector<BaggageRequest> out;
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.push_back({"MAL-" + std::to_string(flD(rng)), cylD(rng)});
    }
    return out;
}

void DiskScheduler::printResult(const DiskPlanResult& res) {
    std::lock_guard<std::mutex> lk(Console::mutex());
    std::cout << Color::CYAN << "[" << toString(res.alg) << "] " << Color::RESET
              << "Inicio=" << res.initialHead << " | Recorrido total=" << Color::BOLD << res.totalMovement
              << Color::RESET << " cilindros | Promedio=" << std::fixed << std::setprecision(2) << res.averageSeek
              << "\n  Orden: " << res.initialHead;
    for (int c : res.sequence) std::cout << " -> " << c;
    std::cout << "\n" << std::flush;
}
