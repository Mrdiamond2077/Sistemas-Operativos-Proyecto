#pragma once
// =============================================================================
//  MÓDULO 4 (Montoya) - Modulo4IO.h
//  Menú interactivo para la planificación de cintas de equipaje (E/S de disco).
// =============================================================================
#include "../modulo5_fs/AccessControl.h"

namespace Modulo4IO {
void menu(const Session& session);
void compareDiskAlgorithms();
}  // namespace Modulo4IO
