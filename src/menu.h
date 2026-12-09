#pragma once
// Opciones oficiales del menú «Ajustes del giroscopio» de Switch 2 para el mando Pro (grupo /controls/gyroaiming,
// variables ...StyleProController), como las guarda el juego en UserSettings.json. En Switch 2 las lee código nativo
// que la versión de PC no trae; aquí las lee el mod.

namespace gyro {

enum class ModoGiro { AlApuntar, ArmasDistancia, Siempre, Desactivado };  // mismo orden que el menú oficial
enum class EjeGiro { Guinada, Balanceo, GuinadaYBalanceo };

struct OpcionesMenu {
    ModoGiro modo = ModoGiro::AlApuntar;
    float sens_h = 3.0f, sens_v = 3.0f;  // escala oficial de 1 a 20; de serie el preajuste «Apuntado preciso» (3)
    float estabilizacion = 0.75f;        // umbral oficial en «píxeles» por fotograma; de serie «Suave» (0,75)
    float zoom = 1.0f;                   // GyroAimingZoomSensitivity, de 0,1 a 1
    float disparo_abajo = 17.0f;         // GyroAimingShootSensitivityDown, de 1 a 50 (oculto en el mando Pro)
    EjeGiro eje = EjeGiro::Guinada;      // oculto en el mando Pro; de serie Yaw
    bool invertir_x = false, invertir_y = false;
};

// Relee UserSettings.json si ha cambiado (barato: comprueba la fecha una vez por segundo).
const OpcionesMenu& menu_opciones();

}  // namespace gyro
