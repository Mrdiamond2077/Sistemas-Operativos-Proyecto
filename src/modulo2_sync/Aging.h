#pragma once
// =============================================================================
//  MÓDULO 2 (José) - Aging.h
//  Prevención de inanición (starvation) mediante envejecimiento (aging).
//  Cada 'interval' ticks en la cola de listos, la prioridad efectiva mejora
//  en 1 nivel (acercándose a 0, que es la máxima), sin llegar a 0 para no
//  desplazar a una emergencia real.
// =============================================================================
#include <algorithm>

namespace Aging {
inline int agedPriority(int basePriority, int waitingTicks, int interval) {
    if (interval <= 0) return basePriority;
    int boost = waitingTicks / interval;
    return std::max(1, basePriority - boost);
}
}  // namespace Aging
