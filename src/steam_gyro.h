#pragma once
#include <cstdint>

namespace gyro {

// Lectura del giroscopio por la API de Steam Input del propio juego (su steam_api64.dll). Cyberpunk no inicia Steam
// Input por su cuenta, así que el mod llama a Init. Steam sigue usando la configuración de mando del juego para los
// botones; de aquí solo se leen los datos de movimiento.
struct Movimiento {
    bool valido = false;
    uint64_t mando = 0;
    int tipo = 0;                      // ESteamInputType
    float qx = 0, qy = 0, qz = 0, qw = 1;  // orientación fusionada por Steam
    float ax = 0, ay = 0, az = 0;      // aceleración, +-32768 = +-2 g
    float vx = 0, vy = 0, vz = 0;      // velocidad angular, +-32768 = +-2000 grados/s
};

// Prepara la API (devuelve false mientras el juego no haya iniciado Steam). Barato si ya está lista.
bool steam_preparar();
// Lee el primer mando conectado. Llamar desde el hilo del juego, una vez por fotograma.
Movimiento steam_leer();

}  // namespace gyro
