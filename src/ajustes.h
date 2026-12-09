#pragma once
#include <windows.h>

namespace gyro {

// Ajustes del mod en cp2077_gyro.ini, junto a la DLL. Los del giroscopio que se ven en el juego (modo de activación,
// sensibilidad...) son los oficiales del menú; aquí solo va lo que el juego no tiene: cómo leer el mando.
struct Ajustes {
    bool activo = true;
    float escala_x = 1.0f, escala_y = 1.0f;  // multiplicador del giro (grados) antes de entregarlo al juego
    int eje_vertical = 1, eje_cabeceo = 0;   // ejes del mando en Steam Input (0 x, 1 y, 2 z)
    float signo_x = 1.0f, signo_y = 1.0f;
    bool espacio_jugador = true;             // "Player Space" (recomendado); 0 = local
    bool fuente_velocidad = true;            // giro = velocidad angular × dt (1) o diferencia de orientaciones (0)
};

void ajustes_cargar(HMODULE dll);
const Ajustes& ajustes();

}  // namespace gyro
