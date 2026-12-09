#pragma once
// Inyección de los eventos de giroscopio en la entrada del juego.
//
// El dispositivo XInput del juego (red::input, hash 3617596257) lee el mando en cada fotograma y añade a una lista
// (DynArray<InputEvent>) un evento por botón o eje. Tras la llamada original, el mod añade dos eventos más, de tipo
// eje, con las teclas que la versión de Switch 2 usa para el giroscopio: IK_GyroX (272) e IK_GyroY (273). A partir de
// ahí todo es código oficial del juego: inputUserMappings.xml las convierte en GyroX/GyroY (relativas), el contexto
// CameraMovement en CameraGyroX/CameraGyroY, y la cámara y las reglas de GyroRestrictions las aplican.
#include <cstdint>

namespace gyro {

constexpr uint32_t kIK_GyroX = 272;
constexpr uint32_t kIK_GyroY = 273;
constexpr uint32_t kIK_Pad_LeftTrigger = 150;
constexpr uint32_t kIK_Pad_RightTrigger = 151;

// Valor de los gatillos en el último fotograma (0 a 1), leído de los eventos del propio juego.
extern float g_gatillo_izq, g_gatillo_der;

#pragma pack(push, 1)
struct InputEvent {          // 0x48 bytes, como los crea el juego
    uint32_t tecla;          // +0x00 EInputKey
    uint32_t accion;         // +0x04 1 pulsar, 2 soltar, 3 eje
    float valor;             // +0x08
    uint64_t cero0c;         // +0x0c
    uint32_t cero14;         // +0x14
    uint64_t cero18;         // +0x18
    uint32_t tipo;           // +0x20 1 = evento de tecla o eje
    uint32_t cero24;         // +0x24
    uint64_t origen;         // +0x28 (tercer argumento de la actualización del dispositivo)
    uint64_t indice;         // +0x30 índice del mando (campo +8 del dispositivo)
    uint64_t cero38;         // +0x38
    uint8_t cero40;          // +0x40
    uint8_t relleno[7];
};
#pragma pack(pop)
static_assert(sizeof(InputEvent) == 0x48, "InputEvent");

struct ListaEventos {        // red::DynArray<InputEvent>
    InputEvent* datos;
    uint32_t capacidad;
    uint32_t tam;
};

bool entrada_instalar();
bool camara_instalar();

}  // namespace gyro
