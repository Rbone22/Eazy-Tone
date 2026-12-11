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
- **LINK OFF** = eliges la tonalidad a mano con **< >** y **MAJ / MIN / CHR**.
- La conexión funciona entre plugins del mismo ordenador (también entre DAWs distintos). En hosts con *sandbox* (p. ej. GarageBand) puede no funcionar: usa el modo manual.

## Controles

| Control | Función |
|---|---|
| **Orbe** | La nota a la que se afina tu voz. Se mueve con tu voz y se ilumina cuando la nota queda afinada. El anillo va de -50 a +50 cents: punto rosa = tu voz, punto de color = voz corregida; el arco entre los dos es cuánto se corrige. Las partículas giran más rápido cuanto más rápido es el RETUNE. |
| **PITCH** | Gráfica en tiempo real: línea fina = voz original, línea gruesa = voz corregida; el carril de la nota actual se ilumina. |
| **LINK** | Canal de Eazy Keys que se sigue (A–D) u **OFF** para modo manual. |
| **KEY** | Tónica y escala (Mayor, Menor o **CHR** = cromática, todas las notas). Teclado con las notas permitidas. Se bloquea mientras está LINKED. |
| **PRESET** | Estilos de voz listos para usar (ver abajo). `*` = has cambiado algún control del preset. |
| **RETUNE** | Velocidad de corrección: **0 ms** = efecto robot / hard-tune, **10–30 ms** = moderno, **40–100 ms** = natural, **>100 ms** = sutil. |
| **HUMANIZE** | En notas largas conserva tu vibrato y expresión pero deja el **centro de la nota exactamente afinado**; las notas cortas se afinan con RETUNE. **0 %** = todo corregido al 100 % (robot puro). |
| **VOICE** | Tipo de voz, como en Auto-Tune: **Soprano** (150–1200 Hz, voces agudas, latencia 22 ms), **Alto/Tenor** (85–900 Hz, la mayoría, 35 ms), **Low Male** (60–500 Hz, voces graves, 47 ms), **Instrument** (58–1200 Hz). Elegir bien el rango evita saltos de octava y mejora la precisión. |
| **MIX** | Cuánto se afina tu voz: **100 % = AFINADA** (corrección completa), **50 %** = corrige la mitad del camino, **0 % = ORIGINAL** (tu voz sin tocar). Siempre suena **una sola voz** (sin efecto de voz doblada). Doble clic = 100 %. |
| **Piano** (abajo) | Teclado animado de 3 octavas: notas **en la escala** (color), **fuera** de la escala (gris con raya), **tónica** (acento), la **nota afinada** se ilumina y la flecha ▼ sigue **tu voz**. **Mapa de calor**: las notas que más cantas se llenan de color desde abajo y se enfrían poco a poco. |
| **LOW LATENCY** | Modo de baja latencia para grabar escuchándote en vivo (≈ 8 ms en voces medias). Usa granos más cortos y la última nota detectada; apágalo para mezclar. |
| **TUNE** | Enciende / apaga la corrección (automatizable). |
| **Temas** | **Blush**, **Midnight**, **Aurora** o **Copper** (compartido con Eazy Keys). |

## Presets de estilo de voz

| Preset | RETUNE | HUMANIZE | MIX | Sonido |
|---|---|---|---|---|
| **Natural** | 35 ms | 45 % | 100 % | Corrección transparente (baladas, directo) |
| **Pop Vocal** | 5 ms | 15 % | 100 % | Pop moderno, afinado y pulido (por defecto) |
| **Hard Tune** | 0 ms | 0 % | 100 % | Efecto robot clásico del R&B / hip-hop de los 2000 |
| **Melodic Trap** | 3 ms | 10 % | 100 % | Rápido y "cristalino" para rap melódico / trap |
| **R&B Smooth** | 15 ms | 40 % | 100 % | Melismas limpios: rápido en notas cortas, natural en las largas |
| **Robot Lite** | 0 ms | 0 % | 60 % | Efecto robot al 60 %: más suave que Hard Tune |
| **Subtle Fix** | 80 ms | 60 % | 100 % | Casi imperceptible, solo corrige notas desafinadas |

Elige el preset con **< >** o haciendo clic en el nombre. También aparecen como *programas* en el menú de presets de tu DAW. Para el efecto robot más marcado usa **Hard Tune** y la escala correcta (con LINK es automático).

## Estabilizador de nota

Si la voz queda entre dos notas de la escala o tiene mucho vibrato, Eazy Tune no salta de una nota a otra: elige la nota según el **centro** de la voz y solo cambia cuando ese centro se mueve de verdad. No añade latencia y los cambios rápidos de nota siguen siendo inmediatos.

## Consejos

- Úsalo en una pista de **voz solista** (mono o estéreo); no en acordes ni coros a la vez.
- Coloca Eazy Tune **antes** de la reverb / delay.
- Latencia ≈ 32–35 ms: el DAW la compensa automáticamente. Para **grabar escuchándote** enciende **LOW LATENCY** (≈ 8 ms con Alto/Tenor, ≈ 7 ms con Soprano, ≈ 13 ms con Low Male) y apágalo al mezclar: la calidad es un poco mejor, sobre todo en voces graves.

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

**Guías de instalación con imágenes (PDF)**: [Español](installer/guide/pdf/EazyTune-Guia-de-instalacion-ES.pdf) · [English](installer/guide/pdf/EazyTune-Installation-Guide-EN.pdf). También vienen junto al instalador, dentro del instalador (Windows: se abre al terminar y queda en el menú Inicio → *Eazy Audio*; Mac: `/Library/Application Support/Eazy Audio/Eazy Tune/`) y en el zip de archivos manuales. Para regenerarlas: `node installer/guide/build_guides.js tune <versión> docs/screenshot.png installer/guide/pdf`.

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

## Versión de prueba (14 días) / 14-day trial

Cada compilación genera también una edición de prueba (`*-Trial-*.zip`): es el plugin completo durante 14 días desde
el primer uso; después deja pasar el audio sin procesar y muestra un aviso con el botón **BUY NOW / COMPRAR**, que
abre la página de compra (`EAZY_BUY_URL` en `CMakeLists.txt`). Al instalar la versión completa encima, se sustituye.

Every build also produces a trial edition (`*-Trial-*.zip`): the full plugin for 14 days from first use, then it
passes audio through untouched and shows a notice with a **BUY NOW** button that opens the store page (`EAZY_BUY_URL`).
