# cp2077-gyro

**Español** · [English](#english)

Trae a **Cyberpunk 2077 para PC** el apuntado con giroscopio de la **versión de Nintendo Switch 2**, tal como funciona
allí con el mando Pro: el mismo menú, las mismas reglas de cuándo se activa y la misma fórmula de cámara. El giroscopio
del mando se lee desde **Steam Input**. Está probado con el Steam Controller de 2026, en Linux con Proton.

No emula un ratón. El giro se suma a la palanca derecha dentro de la propia función de cámara del juego, como en
Switch 2: la palanca conserva su aceleración y su ayuda al apuntado, y el juego sigue tratando el mando como mando.

## Qué trae la versión de PC y qué añade el mod

| Pieza | En la versión de PC 2.51 | Qué hace el mod |
|---|---|---|
| Reglas de cuándo se permite (blackboard `GyroRestrictions`): arma a distancia en la mano, apuntando, granadas, brazo cargado, enemigo cogido para lanzar, armas del vehículo, torretas | Están, en los scripts, y funcionan | Lee las marcas que escriben los scripts |
| Textos del menú «Ajustes del giroscopio», traducidos (también al español) | Están | Añade las opciones del mando Pro de Switch 2 al `options.json` de PC, con sus rangos y valores de serie |
| Rama de giroscopio de la función de mirada a pie | Falta | La implementa con la fórmula de Switch 2 |
| Giroscopio de la cámara de vehículo | Está, con sus multiplicadores a 0 | Los rellena y le pasa el giro |
| Lectura del sensor y conversión a la entrada de cámara | Falta | La lee de Steam Input (`ISteamInput::GetMotionData`) y la convierte como Switch 2 |

## Cómo funciona, igual que en Switch 2

- **Activación:** «Armas a distancia (al apuntar)» (de serie), «Armas a distancia (siempre)», «Siempre activado» o
  «Desactivado». Lo que se mueve el mando con el giroscopio inactivo se descarta, así no hay saltos al volver a apuntar.
  En los menús no hace nada.
- **Eje de giro:** guiñada. El balanceo, o los dos juntos, existen en el juego como opción oculta.
- **Conversión:** 90 grados de mando recorren la pantalla: 1920/90 por grado en horizontal y 1080/90 en vertical.
- **Estabilización de cámara:** zona muerta por fotograma. Suave 0,75 (de serie); Equilibrado 1,5; Fuerte 3;
  Personalizado de 0 a 5.
- **Sensibilidad:** Apuntado preciso 3 (de serie); Equilibrado 8; Libertad de cámara 13; Personalizado de 1 a 20,
  horizontal y vertical por separado.
- **Zoom:** con zoom, el giro se divide entre el aumento. En el modo «al apuntar» se ignora «Sensibilidad con zoom»; en
  los demás modos la multiplica además.
- **Retroceso:** disparando, el giro hacia abajo usa una sensibilidad propia (17).
- **Nidos de francotirador:** el giro va ×1,5, o ×0,5 con zoom.

Los números salen del ejecutable de Switch 2: preajustes, conversión, zona muerta y reglas. Las herramientas en Python
con que se analizó el ejecutable de PC están en [`re/`](re/).

## Requisitos

- Cyberpunk 2077 2.51 para PC. Con otra versión, el mod comprueba el código antes de tocarlo y, si no coincide, no
  hace nada.
- Un mando con giroscopio que Steam Input reconozca.
- Nada más: no hace falta RED4ext, CET ni redscript.

## Instalación

1. Compila con `make` (necesita `mingw-w64`) o descarga `version.dll` de las versiones publicadas.
2. Ejecuta `python3 instalar.py "RUTA/Cyberpunk 2077"`. Copia `version.dll` y `cp2077_gyro.ini` a `bin/x64/` y añade el
   menú al `options.json` de PC, dejando una copia del original (`options.json.antes-gyro`).
3. Solo en Linux o Steam Deck (Proton), en las opciones de arranque del juego en Steam:
   `WINEDLLOVERRIDES="version=n,b" %command% --launcher-skip`
4. En la configuración de Steam Input del juego, deja el giroscopio **sin función** (ni ratón ni joystick): el mod lo
   lee directamente.
5. En el juego: Ajustes → Controles → **Ajustes del giroscopio**.

Para quitarlo: `python3 instalar.py "RUTA/Cyberpunk 2077" --quitar`.

`cp2077_gyro.ini` solo tiene la calibración del mando: invertir un eje si tu mando gira al revés y una escala general.
Se relee sin reiniciar el juego. El registro del mod está en `bin/x64/cp2077_gyro.log`.

## Estado

- **Probado:** a pie, apuntando con armas a distancia.
- **Hecho, pero sin probar:** combate en vehículo, torretas y cámaras controladas, nidos de francotirador y la
  sensibilidad de retroceso.

## Créditos

Referencias de [kurushimee/cyberpunk-gyro-aim](https://github.com/kurushimee/cyberpunk-gyro-aim) (las funciones de la
cámara a pie y de vehículo en PC), de [Havner/cp2077-mixed-input-fix](https://github.com/Havner/cp2077-mixed-input-fix)
y del SDK de [RED4ext](https://github.com/wopss/RED4ext.SDK).

Usa [MinHook](https://github.com/TsudaKageyu/minhook), con licencia BSD de 2 cláusulas, en `third_party/minhook`. El
mod tiene licencia MIT.

No incluye ficheros del juego: `data/opciones_giroscopio.json` solo define las opciones del menú con sus nombres
internos y rangos; los textos los pone el propio juego.

---

## English

Brings **Nintendo Switch 2's gyro aiming** to **Cyberpunk 2077 on PC**, exactly as it works there with the Pro
Controller: the same settings menu, the same rules for when it is active and the same camera formula. The controller's
gyro is read through **Steam Input**. Tested with the 2026 Steam Controller on Linux/Proton.

This is not mouse emulation. As on Switch 2, the gyro turn is added to the right stick inside the game's own look
function: the stick keeps its acceleration and aim assist, and the game keeps treating the controller as a controller.

**What the PC build has, and what the mod adds:**
- **Already in the PC build:** the script rules that decide when gyro aiming is allowed (`GyroRestrictions` blackboard)
  and the localized menu strings. Both work as they are.
- **Missing on PC, added by the mod:**
  - the gyro branch of the on-foot look function;
  - the gyro sensor reading and its conversion to camera input;
  - the settings definitions for the menu.
- **Half there:** the vehicle camera's gyro multipliers, which the PC build leaves at zero. The mod fills them in.

**Behaviour, taken from the Switch 2 executable:**
- **Activation:** "Ranged weapons (when aiming)" by default. Motion made while inactive is dropped, so there are no
  jumps when you start aiming again. Nothing happens in menus.
- **Conversion:** 90° of controller turn sweeps the screen, i.e. 1920/90 per degree horizontally and 1080/90
  vertically.
- **Stabilization:** a per-frame dead zone: Minimal 0.75 (default), Medium 1.5, Strong 3, Custom 0–5.
- **Sensitivity:** Precise 3 (default), Balanced 8, Freedom 13, Custom 1–20.
- **Zoom:** gyro divided by the zoom factor; the zoom sensitivity setting applies in every mode except "when aiming".
- **Recoil:** while shooting, turning down uses its own sensitivity (17).

**Requirements:** Cyberpunk 2077 2.51 on PC. On other versions the mod checks the code first and does nothing if it
does not match. No RED4ext, CET or redscript needed.

**Install:**
1. Run `python3 instalar.py "PATH/Cyberpunk 2077"`.
2. On Proton, add the launch option `WINEDLLOVERRIDES="version=n,b" %command% --launcher-skip`.
3. In the game's Steam Input layout, leave the gyro unbound.
4. Settings live in the game's own menu: Settings → Controls → **Gyro Settings**.

**Status:** tested on foot with ranged weapons. Vehicle combat, controlled turrets and cameras, sniper nests and the
recoil sensitivity are implemented but untested.

No game files are included: `data/opciones_giroscopio.json` only defines the menu options by their internal names and
ranges; the game supplies the text.

License: MIT. MinHook: BSD-2-Clause.
