#pragma once
#include <windows.h>

namespace gyro {

// Ajustes del mod en cp2077_gyro.ini, junto a la DLL. Las preferencias del giroscopio (modo, sensibilidad,
// estabilización...) van en el menú del juego, como en Switch 2; aquí solo va lo que el juego no tiene: la calibración
// del mando y las pruebas. El fichero se relee en caliente.
struct Ajustes {
    bool activo = true;
    bool invertir_x = false, invertir_y = false;  // calibración del mando, no preferencia (para eso está el menú)
    float escala = 1.0f;       // multiplicador del giro del mando; 1 = grados reales, como en Switch 2
    // La estabilización oficial es un umbral por fotograma. Switch 2 va a 30 fps en modo calidad; para que se sienta
    // igual a otra tasa, el umbral se escala a esta referencia. 0 = umbral literal por fotograma.
    float fps_referencia = 30.0f;
    int registro = 1;          // 0 solo arranque y errores, 1 resumen cada 5 s, 2 también cada segundo
    // Pruebas sin mando: giro sintético en grados por segundo (izquierda, arriba) y saltarse las reglas de activación.
    float prueba_x = 0, prueba_y = 0;
    bool prueba_forzar = false;
};

void ajustes_cargar(HMODULE dll);
void ajustes_recargar();  // como mucho una vez por segundo y solo si el fichero ha cambiado
const Ajustes& ajustes();

}  // namespace gyro
