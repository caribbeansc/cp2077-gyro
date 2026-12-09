#pragma once
// Capa de dispositivo del giroscopio, copiada de la de Switch 2 (función 0xa04140 de su ejecutable y las que llama):
//
//  - Suma el giro del mando, en grados y en los ejes locales del mando, solo mientras el giroscopio está activo
//    (modo del menú y marcas de GyroRestrictions). Lo que se mueve con el giroscopio inactivo se descarta, así no hay
//    saltos al volver a apuntar.
//  - Horizontal = guiñada (Yaw), -balanceo (Roll) o guiñada - balanceo (YawPlusRoll). Vertical = cabeceo.
//  - Lo convierte a «píxeles de ratón» por fotograma: 1920/90 por grado en horizontal y 1080/90 en vertical.
//  - Estabilización: zona muerta dura. Si el módulo del fotograma no llega al umbral, se descarta entero.
//
// En Switch 2 eso sale como eventos IK_GyroX/IK_GyroY -> acciones CameraGyroX/Y. La versión de PC no tiene la rama
// que las lee en la función de mirada, así que el mod entrega los valores directamente a esa función (mirada.cpp).

namespace gyro {

struct Giro {
    float izquierda = 0, arriba = 0;  // «píxeles de ratón» oficiales: positivo = girar a la izquierda / mirar arriba
};

enum class Camara { PrimeraPersona = 0, Dispositivo = 1, Vehiculo = 2 };

// Una vez por fotograma, desde la lectura del mando del juego.
void giro_fotograma();
// Lo acumulado para esa cámara desde la última vez. Si la cámara lleva varios fotogramas sin pedirlo (menú, carga),
// devuelve 0 y descarta lo acumulado.
Giro giro_tomar(Camara c);

}  // namespace gyro
