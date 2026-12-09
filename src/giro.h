#pragma once
// Giro del mando listo para la cámara: lee Steam Input, lo convierte en grados de guiñada y cabeceo (espacio del
// jugador o local, según el menú), aplica la estabilización y la escala del ini.
//
// Desde la versión 0.3 el giroscopio ya no entra como eventos de mando (IK_GyroX/Y): los menús y el resto del juego
// lo recibían también. Ahora solo lo usa el procesador de cámara del jugador (camara.cpp), y solo cuando las reglas
// oficiales lo permiten.

namespace gyro {

// Giro desde la llamada anterior, en grados (x: positivo = girar a la izquierda; y: positivo = mirar arriba).
// Devuelve false si no hay datos (Steam Input no listo, sin mando o primera lectura tras una pausa).
bool giro_tomar(float& x, float& y);

}  // namespace gyro
