#pragma once
// =============================================================================
//  MÓDULO 2 (José) - Modulo2Sync.h
//  Menú interactivo para probar concurrencia, Productor-Consumidor, Aging
//  y la demostración de prevención de Deadlocks (condiciones de Coffman).
// =============================================================================
#include "../modulo5_fs/AccessControl.h"

namespace Modulo2Sync {
void menu(const Session& session);
void demoProducerConsumer();
void demoAging();
void printCoffmanProof();
void demoCoffman();
}  // namespace Modulo2Sync
