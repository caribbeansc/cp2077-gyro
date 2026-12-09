#pragma once
// Conversión del movimiento del mando en giro de cámara (grados de guiñada y cabeceo por lectura).
//
// De serie se integra la velocidad angular del giroscopio (InputMotionData_t.rotVel) con el tiempo real entre
// lecturas; como alternativa, la diferencia entre dos orientaciones fusionadas por Steam (cuaternión). La gravedad
// sale del acelerómetro, filtrada.
//
// Espacios (como los define Jibb Smart, "Player Space" es el recomendado para apuntar):
//  - Local: guiñada = giro sobre el eje vertical del propio mando.
//  - Jugador: guiñada = giro sobre el eje vertical del mundo (gravedad), mezclado con el de balanceo para que inclinar
//    el mando hacia los lados también gire, como hace la mayoría de jugadores sin darse cuenta.
#include <cmath>

namespace gyro {

struct Vec3 {
    float x = 0, y = 0, z = 0;
};
struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
};

enum class Espacio { Local, Jugador };

struct GiroCamara {
    bool valido = false;        // false en la primera lectura tras reiniciar
    Vec3 rot_q;                 // giro por eje del mando según el cuaternión (diagnóstico), grados
    float guinada = 0;          // grados según el espacio elegido (local o del jugador)
    float cabeceo = 0;          // grados, positivo = mirar arriba
    float guinada_local = 0;    // giro sobre el eje vertical del mando
    float balanceo = 0;         // giro sobre el eje que apunta hacia delante (inclinar a los lados)
    float guinada_jugador = 0;  // "Player Space": guiñada respecto a la gravedad, con el balanceo mezclado
};

class ConversorGiro {
public:
    // Ejes del mando en el sistema de Steam (se ajustan en las pruebas): qué eje del mando apunta "arriba" cuando el
    // mando está en reposo sobre las manos, y cuál es el eje de cabeceo (atraviesa el mando de lado a lado).
    int eje_vertical = 1;   // 0 x, 1 y, 2 z
    int eje_cabeceo = 0;    // el tercero es el de balanceo
    float signo_guinada = 1, signo_cabeceo = 1;
    Espacio espacio = Espacio::Jugador;
    // Fuente del giro: velocidad angular del giroscopio × dt (true, la de serie) o diferencia entre dos orientaciones
    // fusionadas por Steam (false).
    bool velocidad = true;

    // Reinicia (tras una pausa, un menú o un cambio de mando) para no aplicar de golpe el giro acumulado.
    void reiniciar() { hay_previo_ = false; }

    // q: orientación de Steam (normalizada). vel: velocidad angular en grados/s. dt: segundos desde la lectura
    // anterior. acel: aceleración en g. Devuelve el giro desde la lectura anterior, en grados.
    GiroCamara actualizar(const Quat& q, const Vec3& vel, float dt, const Vec3& acel);

private:
    bool hay_previo_ = false;
    Quat previo_;
    Vec3 gravedad_{0, 1, 0};
};

}  // namespace gyro
