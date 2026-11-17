#pragma once
// =============================================================================
//  SIMULACIÓN INTEGRADA EN TIEMPO REAL - AirportSimulation.h
//  Conecta los 5 módulos del Sistema Automatizado del Aeropuerto Manuel Carlos Piar:
//   - Módulo 1 (Aracelis): Hilo independiente por aeronave + FlightPCB + CpuScheduler
//   - Módulo 2 (José)    : Buffer circular Productor-Consumidor, Semáforos, Mutex/CV,
//                          Aging y prevención de Deadlocks en Pistas/Rodajes
//   - Módulo 3 (Diego)   : Memoria Virtual del Radar (trazas, traducción, Swap)
//   - Módulo 4 (Montoya) : Planificación de cintas de equipaje (Disco) al aterrizar/despegar
//   - Módulo 5           : Persistencia en disco virtual FAT + control de acceso
// =============================================================================
#include "../modulo5_fs/AccessControl.h"

namespace AirportSimulation {
void run(const Session& session);
}  // namespace AirportSimulation
