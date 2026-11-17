#pragma once
// =============================================================================
//  MÓDULO 3 (Diego) - Modulo3Mem.h
//  Menú interactivo del Subsistema de Memoria Virtual del Radar.
// =============================================================================
#include "../modulo5_fs/AccessControl.h"

namespace Modulo3Mem {
void menu(const Session& session);
void compareReplacementAlgorithms();
void interactiveTraceDemo();
}  // namespace Modulo3Mem
