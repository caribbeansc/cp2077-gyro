#pragma once
// Opciones del menú oficial «Ajustes del giroscopio» (/controls/gyroaiming), como las guarda el juego en
// UserSettings.json. El código nativo que las leía en Switch 2 no está en la versión de PC; las lee el mod.

namespace gyro {

enum class ModoGiro { Desactivado, Siempre, ArmasDistancia, AlApuntar, Alternar };
enum class EjeGiro { Guinada, Balanceo, GuinadaYBalanceo };

struct OpcionesMenu {
    ModoGiro modo = ModoGiro::AlApuntar;
    float sens_h = 1.6f, sens_v = 1.4f;   // multiplicadores sobre el giro real del mando
    float zona_muerta = 1.5f;             // grados/s por debajo de los cuales se suaviza (estabilización)
    float disparo_abajo = 1.0f;           // multiplicador del giro hacia abajo al disparar
    float zoom = 1.0f;                    // multiplicador con zoom
    EjeGiro eje = EjeGiro::GuinadaYBalanceo;
    bool invertir_x = false, invertir_y = false;
};

// Relee UserSettings.json si ha cambiado (barato: comprueba la fecha una vez por segundo).
const OpcionesMenu& menu_opciones();

}  // namespace gyro
