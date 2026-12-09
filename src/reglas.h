#pragma once
// Cuándo actúa el giroscopio, con las reglas de Switch 2 (función 0xa0538c de su ejecutable):
//
//   Desactivado                    nunca
//   Siempre activado               siempre que la cámara se mueva
//   Armas a distancia (siempre)    marca ActivateGyroAimingForRangedWeapons
//   Armas a distancia (al apuntar) marca ActivateGyroAimingForAiming
//
// Las marcas son del blackboard GyroRestrictions y las ponen los scripts del juego (los mismos en PC y en Switch 2):
// arma a distancia en la mano; apuntando con ella o con un arma arrojadiza; cargando una granada o el brazo; con un
// enemigo cogido para lanzarlo; armas del vehículo; nidos de francotirador y torretas. En Switch 2 las recibe código
// nativo por listeners del blackboard; el mod las ve enganchando la escritura del blackboard (pizarra.cpp).
#include "menu.h"

namespace gyro {

bool reglas_instalar();
bool reglas_activo(const OpcionesMenu& op, bool vehiculo = false);
bool reglas_disparando();   // IsShootingWithRangedWeapon
bool reglas_nido();         // SniperNestDevice.IsInTheSniperNest
void reglas_informe();      // una línea de diagnóstico con el estado y las escrituras vistas

}  // namespace gyro
