# cp2077-gyro

**Español** · [English](#english)

Activa en **Cyberpunk 2077 para PC** el apuntado con giroscopio **oficial de la versión de Nintendo Switch 2**, con el
giroscopio del mando leído desde **Steam Input** (probado con el Steam Controller de 2026 en Linux con Proton).

No es un ratón emulado: la versión de PC trae dentro casi todo el código del giroscopio de Switch 2 y el mod solo le
da lo que le falta.

| Pieza | En la versión de PC | Qué hace el mod |
|---|---|---|
| Teclas `IK_GyroX`/`IK_GyroY` → acciones `GyroX`/`GyroY` → `CameraGyroX`/`CameraGyroY` (`inputUserMappings.xml`, `inputContexts.xml`) | Está | Nada: las usa tal cual |
| Reglas de cuándo se permite (`GyroRestrictions`: arma a distancia, apuntando, granadas, armas del coche, torretas…) | Está, en los scripts | Lee las marcas que escriben los scripts |
| Procesador de cámara que suma el giroscopio al stick y al ratón | Está, pero con sus multiplicadores a 0 | Rellena los multiplicadores |
| Menú «Ajustes del giroscopio» con sus textos traducidos (también en español) | Los textos están; las opciones no | Añade las opciones al `options.json` de PC |
| Lectura del giroscopio (Joy-Con 2 en Switch 2) | No está | Lo lee de Steam Input (`ISteamInput::GetMotionData`) y lo mete como `IK_GyroX`/`IK_GyroY` |
| Código nativo que aplicaba los ajustes del menú | No está compilado en PC | Lo implementa el mod |

Sin dependencias: no necesita RED4ext, CET ni redscript. Las funciones del juego se buscan por sus hashes estables de
`cyberpunk2077_addresses.json`, así que sobrevive a los parches mientras no cambie la estructura del código.

### Instalación

1. Compila (`make`, con `mingw-w64`) o descarga `version.dll`.
2. `python3 instalar.py "RUTA/Cyberpunk 2077"`. Copia `version.dll` y `cp2077_gyro.ini` a `bin/x64/` y añade el menú.
   Deja una copia del `options.json` original (`options.json.antes-gyro`).
3. Solo en Linux/Steam Deck (Proton), en las opciones de arranque de Steam:
   `WINEDLLOVERRIDES="version=n,b" %command% --launcher-skip`
4. En Steam Input, deja el giroscopio del mando **sin función** en la configuración del juego: el mod lo lee directamente.
5. En el juego: Ajustes → Controles → **Ajustes del giroscopio**.

Para quitarlo: `python3 instalar.py "RUTA/Cyberpunk 2077" --quitar`.

### Opciones (menú oficial)

- **Modo Giroscopio:** Desactivado, Siempre activado, Armas a distancia (siempre), Armas a distancia (al apuntar)
  y Activar/Desactivar.
- **Sensibilidad del giroscopio:** Apuntado preciso, Equilibrado, Libertad de cámara o Personalizado, con sensibilidad
  horizontal y vertical.
- **Estabilización de cámara:** zona muerta suave por velocidad.
- **Multiplicador de sensibilidad del retroceso:** al disparar, cambia la sensibilidad hacia abajo.
- **Eje de giro:** guiñada, balanceo o los dos («espacio del jugador»).
- **Invertir los ejes** y **sensibilidad con zoom**.

`cp2077_gyro.ini` solo tiene lo que el juego no tiene: los ejes del mando y una escala general. El registro está en
`bin/x64/cp2077_gyro.log`.

### Cómo se encontró

Las notas de ingeniería inversa y las herramientas (Python con `pefile` y `capstone`, sin dependencias de Windows)
están en [`re/`](re/). Agradecimientos a las notas de [kurushimee/cyberpunk-gyro-aim](https://github.com/kurushimee/cyberpunk-gyro-aim),
[Havner/cp2077-mixed-input-fix](https://github.com/Havner/cp2077-mixed-input-fix) y a WolvenKit.

Usa [MinHook](https://github.com/TsudaKageyu/minhook) (licencia BSD de 2 cláusulas, en `third_party/minhook`).

---

## English

Enables **Nintendo Switch 2's official gyro aiming** in **Cyberpunk 2077 on PC**, fed by the controller's gyro read
through **Steam Input** (tested with the 2026 Steam Controller on Linux/Proton).

This is not mouse emulation. The PC build still ships most of the Switch 2 gyro code: input keys and actions, the
script rules that decide when gyro aiming is allowed, the camera processor that adds gyro to stick and mouse, and the
localized settings strings. What's missing is the gyro source, the settings definitions and the native code that
applied them. This mod provides exactly those pieces.

No dependencies (no RED4ext, CET or redscript). Game functions are resolved by their stable hashes from
`cyberpunk2077_addresses.json`.

Install with `python3 instalar.py "PATH/Cyberpunk 2077"`. On Proton, add the launch option
`WINEDLLOVERRIDES="version=n,b" %command% --launcher-skip`. Settings live in the game's own menu:
Settings → Controls → **Gyro Settings**.

License: MIT. MinHook: BSD-2-Clause.
