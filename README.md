# Eazy Tune

**Eazy Tune** es un plugin de **afinación automática** (auto-tune) para voz, en VST3 / AU (Windows y macOS). Corrige la nota de la voz hacia la escala elegida, desde un efecto natural hasta el típico sonido "robot". Además se **conecta con Eazy Keys**: recibe automáticamente la tonalidad, la escala y la afinación (A4) que Eazy Keys detecta en tu beat.

![Eazy Tune](docs/screenshot.png)

Funciona en **FL Studio**, **Cubase**, **Ableton Live**, **Studio One**, **Reaper**, **Bitwig** (VST3) y en **Logic Pro** (Audio Unit, macOS).

## Uso rápido con Eazy Keys (LINK)

1. Pon **Eazy Keys** en el beat / instrumental (o en el master) con el botón **LINK A** encendido.
2. Pon **Eazy Tune** en la pista de voz, también en **LINK A**.
3. Dale a *Play*. Cuando Eazy Keys detecta la tonalidad, Eazy Tune muestra **LINKED** y usa esa tonalidad, escala y afinación automáticamente.

![Eazy Tune conectado a Eazy Keys](docs/linked-aurora.png)

- Hay 4 canales (**A, B, C, D**): por ejemplo, dos proyectos o dos beats a la vez con canales distintos.
- Si cierras Eazy Keys, Eazy Tune mantiene la última tonalidad y muestra *waiting for Eazy Keys*.
- **LINK OFF** = eliges la tonalidad a mano con **< >** y **MAJOR / MINOR / CHROM**.
- La conexión funciona entre plugins del mismo ordenador (también entre DAWs distintos). En hosts con *sandbox* (p. ej. GarageBand) puede no funcionar: usa el modo manual.

## Controles

| Control | Función |
|---|---|
| **NOTE** | Nota a la que se está afinando la voz y medidor de cents: punto rosa = voz original, punto blanco = voz corregida. |
| **PITCH** | Gráfica en tiempo real: línea fina = voz original, línea gruesa = voz corregida, con las notas de la escala marcadas. |
| **LINK** | Canal de Eazy Keys que se sigue (A–D) u **OFF** para modo manual. |
| **KEY** | Tónica y escala (Mayor, Menor o **CHROM** = cromática, todas las notas). Teclado con las notas permitidas. Se bloquea mientras está LINKED. |
| **RETUNE** | Velocidad de corrección: **0 ms** = efecto robot / hard-tune, **10–30 ms** = moderno, **40–100 ms** = natural, **>100 ms** = sutil. |
| **MIX** | Mezcla entre voz original (0 %) y corregida (100 %). |
| **OUTPUT** | Corrección aplicada en cents, referencia A4 y latencia. |
| **TUNE** | Enciende / apaga la corrección (automatizable). |
| **Temas** | **Blush**, **Midnight**, **Aurora** o **Copper** (compartido con Eazy Keys). |

## Consejos

- Úsalo en una pista de **voz solista** (mono o estéreo); no en acordes ni coros a la vez.
- Coloca Eazy Tune **antes** de la reverb / delay.
- Latencia ≈ 32–35 ms: el DAW la compensa automáticamente. Para grabar escuchándote sin retraso, actívalo después de grabar o usa el modo de baja latencia del DAW.

## Cómo funciona

- **Detección de nota**: algoritmo YIN (diferencia calculada con FFT) con filtro de mediana, 70–1000 Hz.
- **Corrección**: TD-PSOLA (granos sincronizados con el periodo de la voz) que cambia la nota sin cambiar los formantes ni la duración.
- **Escala**: cuantización a la nota permitida más cercana con histéresis (evita saltos entre dos notas) y suavizado según RETUNE.
- **LINK**: Eazy Keys escribe la tonalidad en un pequeño archivo compartido en memoria (`Eazy Audio/EazyLink.bin` en la carpeta de datos del usuario) y Eazy Tune lo lee 10 veces por segundo.

## Descargar e instalar

Cada `push` compila el plugin en GitHub Actions para Windows y macOS (universal: Apple Silicon + Intel). En **Actions → último build → Artifacts**:

| Archivo | Contenido |
|---|---|
| `EazyTune-Windows-Installer` | **Instalador `.exe`** (recomendado) |
| `EazyTune-macOS-Installer` | **Instalador `.pkg`** (recomendado) |
| `EazyTune-Windows-Plugins` / `EazyTune-macOS-Plugins` | Archivos del plugin para instalación manual |

Si creas un tag `v1.0.0`, se publica una *Release* con todos los archivos.

- **Windows**: abre `EazyTune-x.y.z-Windows-Setup.exe` (si sale *"Windows protegió su PC"*: **Más información → Ejecutar de todas formas**). Se instala en `C:\Program Files\Common Files\VST3\`.
- **macOS**: abre `EazyTune-x.y.z-macOS-Installer.pkg` (si macOS lo bloquea: **Ajustes del Sistema → Privacidad y seguridad → Abrir igualmente**). Se instala en `/Library/Audio/Plug-Ins/VST3/` y `/Library/Audio/Plug-Ins/Components/`.

Después vuelve a buscar plugins en tu DAW (FL Studio: *Options → Manage plugins → Find plugins*; Cubase: *Insert → Pitch Shift → Eazy Tune*; Logic: *Audio FX → Audio Units → Eazy Audio → Eazy Tune*).

## Pro Tools (AAX)

Igual que Eazy Keys: añade el secreto `AAX_SDK_URL` (ZIP del AAX SDK de Avid) en **Settings → Secrets and variables → Actions** y el build generará `Eazy Tune.aaxplugin`. Para Pro Tools normal hace falta además la firma PACE / iLok.

## Compilar localmente

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DEAZYTUNE_BUILD_TESTS=ON
cmake --build build --config Release
./build/CorrectorTest_artefacts/Release/CorrectorTest
```

La prueba comprueba con una voz sintética (44.1 / 48 / 96 kHz) que la nota corregida queda a ±12 cents de la escala, que el volumen se mantiene y que el LINK funciona.

## Licencia

Código del plugin © 2026. Usa [JUCE](https://juce.com) (licencia AGPLv3 / comercial): para distribuir el plugin de forma cerrada necesitas una licencia de JUCE adecuada.
