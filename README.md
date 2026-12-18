# TONGA SP-16

Sampler virtual de 32 pads (2 bancos de 16) en formato **VST3** para Windows, pensado para boom bap, hip-hop,
drumless, jazz rap, soul, lofi y electrónica. Combina el flujo de trabajo de samplers clásicos
(SP-1200 / MPC) con una implementación moderna, y tiene identidad visual propia.

> **Estado: versión 0.5a (Etapa 5, primera parte: interfaz nueva con imágenes de metal gastado).** Carga samples, los reproduce con polifonía, se toca por clic o
> MIDI y ahora se edita de forma no destructiva (waveform, Start/End, Attack, Sustain, Pan, Reverse).
> Ahora también tiene bancos A/B, mute, solo, choke groups, nombres editables y kits.
> Ahora suma efectos por pad (filtro, saturación, bitcrusher, transient shaper) y carácter SP en el master.
> La etapa siguiente (interfaz definitiva) y algunos módulos DSP (time stretching) están pendientes.

## Tecnologías

- C++17
- [JUCE 8](https://juce.com) (versión fija 8.0.12, se descarga sola con CMake `FetchContent`)
- CMake 3.22+
- GitHub Actions (compilación en Windows x64)

## Estructura

```text
TONGA-SP16/
├── CMakeLists.txt
├── README.md
├── .gitignore
├── .github/workflows/build.yml      Compila el VST3 en Windows y lo publica como artefacto
├── Source/
│   ├── Common.h                     Includes comunes de JUCE
│   ├── PluginProcessor.h/.cpp       Procesador: parámetros, MIDI, estado, carga de samples
│   ├── PluginEditor.h/.cpp          Interfaz: pads, LCD, perillas
│   ├── Engine/
│   │   ├── SampleData.h/.cpp        Sample en memoria (WAV/AIFF), inmutable
│   │   ├── SampleVoice.h/.cpp       Una voz: interpolación lineal, fundidos anti-click
│   │   └── SamplerEngine.h/.cpp     16 pads, polifonía, MIDI sample-accurate, cola sin bloqueo
│   ├── DSP/
│   │   ├── FilterProcessor.h/.cpp   Filtro LPF/HPF (variable de estado) con resonancia
│   │   ├── TransientShaper.h/.cpp   Realza / suaviza ataque y cola
│   │   ├── Crusher.h/.cpp           Bitcrusher + reducción de sample rate
│   │   ├── PadFx.h/.cpp             Cadena por pad: transient -> filtro -> saturación -> crusher
│   │   └── SpCharacter.h/.cpp       Carácter SP (12 bit / 26 kHz) en el master
│   ├── Pads/PadComponent.h/.cpp     Pad: clic, drag & drop, LED de actividad
│   └── UI/
│       ├── KnobComponent.h/.cpp     Perilla enlazada a un parámetro
│       ├── WaveformComponent.h/.cpp Waveform con marcadores Start/End, zoom y preescucha
│       ├── MeterComponent.h/.cpp    Medidor de nivel del master
│       ├── Assets.h/.cpp            Carga y caché de las imágenes incrustadas (9-slice, escalado)
│       └── TongaLookAndFeel.h/.cpp  Estilo visual (colores, perillas, botones)
├── Assets/                          Imágenes de la interfaz (PNG/JPG), se incrustan en el plugin
├── Tools/process_assets.py          Convierte las imágenes con fondo magenta en PNG con transparencia
└── Tests/
    ├── EngineTest.cpp               Test de consola del motor (opcional)
    └── EditorSnapshot.cpp           Genera una captura PNG del editor (opcional)
```

## Imágenes de la interfaz

La interfaz usa imágenes (textura de metal, pads, perilla, botones, fader, bisel del LCD, placas, tornillo).
Están en `Assets/` y CMake las incrusta en el `.vst3` (`juce_add_binary_data`), así que el plugin sigue siendo
un solo archivo. **Si subís el proyecto a mano a GitHub, subí también la carpeta `Assets/`.**

Para cambiarlas: generá las piezas con fondo magenta plano (#FF00FF) y ejecutá
`python3 Tools/process_assets.py <carpeta_de_las_imagenes>` (requiere `pillow` y `numpy`).

## Cómo descargar el proyecto

Desde GitHub: botón verde **Code → Download ZIP**, o `git clone <url-del-repo>`.

## Compilar en Windows

Requisitos: **Visual Studio 2022** (carga de trabajo *Desarrollo para el escritorio con C++*),
**CMake 3.22+** y **Git** (CMake lo usa para bajar JUCE). La primera vez hace falta internet.

### Con CMake (línea de comandos)

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
```

El plugin queda en:
`build\TongaSP16_artefacts\Release\VST3\TONGA SP-16.vst3`

(La primera compilación tarda varios minutos porque compila JUCE.)

### Con Visual Studio 2022

1. *Archivo → Abrir → Carpeta…* y elegí la carpeta del proyecto (VS detecta `CMakeLists.txt`).
2. Elegí la configuración **x64-Release** y *Compilar → Compilar todo*.

   O bien generá la solución: `cmake -S . -B build -G "Visual Studio 17 2022" -A x64` y abrí
   `build\TongaSP16.sln`.

### Con GitHub Actions (sin compilar en tu PC)

Al subir el proyecto a GitHub (ver abajo), la pestaña **Actions** compila automáticamente.
Cuando termine, entrá a la ejecución y descargá el artefacto **TONGA-SP-16-VST3-Windows**
(un ZIP con la carpeta `TONGA SP-16.vst3`). También se puede lanzar a mano con *Run workflow*.

## Subir a GitHub manualmente

1. Creá un repositorio vacío en GitHub.
2. Descomprimí el ZIP y subí **todo el contenido** (incluida la carpeta oculta `.github`) con
   *Add file → Upload files*, o con Git:

```bash
git init
git add .
git commit -m "TONGA SP-16 - Etapa 1"
git branch -M main
git remote add origin https://github.com/TU_USUARIO/TU_REPO.git
git push -u origin main
```

> Si subís arrastrando archivos en la web, asegurate de que `.github/workflows/build.yml`
> quede en esa ruta exacta; si no, no se ejecuta la compilación.

## Instalar el VST3 en Windows

Copiá la carpeta completa **`TONGA SP-16.vst3`** (es una carpeta, no un solo archivo) a:

```text
C:\Program Files\Common Files\VST3\
```

## Cargarlo en FL Studio

1. *Options → Manage plugins* → **Find plugins** (o *Start scan*).
2. Agregá **TONGA SP-16** desde *Add → More plugins* (o desde el Plugin Database, categoría
   *Instruments*).
3. Se abre como instrumento en un canal del Channel Rack.

## Cómo probar la entrada MIDI

- Cargá un sample en un pad y abrí el **Piano Roll** del canal de TONGA SP-16.
- **Banco A**: notas **C1 (36) a D#2 (51)** = pads A1 … A16.
- **Banco B**: notas **E2 (52) a G3 (67)** = pads B1 … B16.
- Los pads se iluminan al recibir una nota. La velocidad MIDI controla el volumen.
- También funciona con un teclado/controlador MIDI conectado a FL Studio.

## Uso

La ventana mide 960 x 640 px.

- **Pads** (grilla 4 x 4, el pad 1 abajo a la izquierda): clic para tocar (más abajo en el pad = más fuerte),
  arrastrá un `.wav` / `.aif` / `.aiff` encima para cargarlo, clic derecho para *Load sample…* / *Clear pad*.
  El pad seleccionado tiene borde naranja y es el que editan todos los controles.
- **BANK SELECT A / B**: cada banco tiene sus propios 16 pads (32 en total). La grilla muestra el banco
  activo; los dos suenan siempre por MIDI. Elegir un banco selecciona su primer pad.
- **DATA** (perilla grande): gira para elegir el pad seleccionado (recorre los 32 pads y cambia de banco solo).
- **LCD** (pantalla verde) con tres páginas, elegidas con los botones debajo (el LED verde marca la activa):
  - **SAMPLE**: nombre del pad, waveform y tiempos de Start / End.
    Arrastrá los marcadores para fijar **Start** y **End** (no destructivo), **rueda del mouse** = zoom,
    arrastrar con zoom = desplazar, **doble clic** = zoom completo, **clic simple** = preescucha.
  - **EDIT**: lectura de nivel, pan, pitch, fine, attack, sustain, reverse, mute, solo y choke.
  - **FX**: lectura de transient shaper, filtro, saturación, bit crush y SP character.
  - *MIX, PRESETS y SETUP* están deshabilitados: llegan en la Etapa 5b.
- **Bloques de perillas** (doble clic en una perilla = valor por defecto):
  - **TRANSIENT SHAPER**: ATTACK / SUSTAIN (±12 dB al golpe y a la cola).
  - **PITCH**: PITCH (±24 semitonos) y FINE (±50 centésimas).
  - **OUTPUT**: LEVEL y PAN (ley de potencia constante).
  - **ENVELOPE**: ATTACK (fundido de entrada, 0–2000 ms) y SUSTAIN (`FULL` = suena completo; 5 ms – 5 s = se corta con fundido).
  - **FILTER**: `OFF / LPF / HPF` + CUTOFF + RESO.
  - **BIT CRUSH**: BITS (16 → 4) y RATE (reducción de sample rate, x1–x32).
  - **SATURATE**: DRIVE.
  - **MASTER BUS → SP CHARACTER**: 12 bits, 26 kHz, agudas suaves y saturación leve en el master.
- **MASTER** (fader a la derecha, con medidor de nivel de dos canales).
- **Panel inferior izquierdo**:
  - **NAME**: nombre editable del pad (Enter confirma; vacío = nombre del archivo).
  - **CHOKE 1–8**: los pads con el mismo número se cortan entre sí (clic otra vez = sin grupo).
  - **REVERSE / MUTE / SOLO** del pad seleccionado.
  - **SAVE KIT / LOAD KIT**: archivos `.tongakit` con los parámetros y nombres de los 32 pads. Al guardar,
    los samples se copian a una carpeta `<nombre>_samples` junto al kit, así se puede mover de PC. Al cargar,
    se busca primero esa copia y después la ruta original; si falta un archivo, ese pad queda `MISSING` y el
    resto carga igual.
- Todos los parámetros son automatizables desde el DAW y se guardan con el proyecto.
- Los samples se guardan en el proyecto **por ruta de archivo**. Si el archivo falta al abrir el proyecto,
  el pad muestra `MISSING` y el resto del estado se recupera igual.

## Funciones implementadas (Etapas 1 y 2)

- 32 pads independientes (2 bancos de 16), polifonía (hasta 32 voces con robo de voz suave).
- Carga de WAV y AIFF (mono/estéreo, cualquier frecuencia de muestreo, hasta 120 s por sample).
- Drag & drop, clic derecho (cargar / vaciar pad).
- Disparo por clic y por MIDI (sample-accurate, con velocidad).
- Volumen por pad, pitch por pad (±24 semitonos) y volumen general, con suavizado.
- Parámetros con `AudioProcessorValueTreeState` (automatización y persistencia).
- Guardado/recuperación del estado del plugin con las rutas de los samples.
- Indicador de actividad por pad (LED) y pantalla LCD con información del pad seleccionado.
- Sin operaciones de disco ni asignaciones de memoria en el hilo de audio.
- **Bancos A/B con 16 pads cada uno** (32 pads). Los kits y proyectos anteriores siguen abriendo: sus 16 pads pasan al banco A.
- **Etapa 5a**: interfaz nueva (panel metálico, LCD con páginas SAMPLE / EDIT / FX, bloques de perillas,
  fader master con medidor, perilla DATA).
- **Etapa 4**: filtro LPF/HPF con resonancia, saturación, bitcrusher y reducción de sample rate,
  transient shaper, afinación fina y carácter SP (todo automatizable y guardado en proyectos y kits).
- **Etapa 3**: bancos A/B, mute, solo, choke groups (8), nombres editables, guardar/cargar kits.
- **Etapa 2**: waveform con zoom, marcadores Start/End arrastrables, preescucha, Attack, Sustain,
  Pan, Reverse y controles individuales por pad (todos automatizables y guardados con el proyecto).

## Pendiente (próximas etapas)

- **Etapa 5b**: páginas MIX (tiras de mezcla), PRESETS (lista de kits) y SETUP (nota MIDI base, velocity, escala).
- **Etapa 5c**: tooltips, atajos de teclado, escala de ventana y pulido.
- **Pendiente de DSP**: time stretching (cambiar el pitch sin cambiar la duración), humanize aleatorio
  (pitch / velocity / pan) y efectos globales de tiempo (reverb, delay).

## Estado de verificación (importante)

| Qué | Estado |
|---|---|
| Compilación del plugin VST3 en **Linux** (g++ 13, JUCE 8.0.12, Release) | ✅ Compila sin errores ni warnings propios |
| Test de consola del motor de audio (`Tests/EngineTest.cpp`, 39 comprobaciones) | ✅ Pasan |
| pluginval nivel 5 en Linux | ✅ SUCCESS hasta la Etapa 2; **no se corrió en las Etapas 3 y 4** |
| Compilación en Windows con GitHub Actions y carga en FL Studio 2024 (Etapa 1) | ✅ Confirmado por el usuario |
| Etapas 2, 3 y 4 en Windows / FL Studio | ⚠️ Pendiente de confirmar |
| Interfaz de la Etapa 5a | ✅ Captura generada en Linux (`Tests/EditorSnapshot.cpp`); falta verla en Windows |

Ejecutar el test del motor: `cmake -S . -B build -DTONGA_BUILD_TESTS=ON`, compilar el target
`TongaEngineTest` y ejecutarlo.

**Nota para equipos con gráficos integrados:** el editor fuerza el render por software en Windows
(JUCE 8 usa Direct2D por defecto y puede colgarse en GPUs/drivers viejos).

## Errores / limitaciones conocidas

- Cargar un kit carga los samples en el hilo de la interfaz: con 16 samples grandes puede tardar unos segundos.
- Mute y solo se guardan con el proyecto y con los kits.
- La carga de un sample se hace en el hilo de la interfaz: un archivo muy largo puede congelar
  la ventana un instante.
- Los samples son *one-shot*: el note-off MIDI no corta el sonido (llega con Attack/Sustain y
  choke groups en las etapas siguientes).
- Mover la perilla de pitch afecta también a las voces que ya están sonando. Start, End, Reverse,
  Attack y Sustain se aplican al **disparar** cada nota (no cambian una nota que ya suena).
- El zoom de la waveform es solo visual y vuelve a completo al cambiar de pad o de sample.
- No hay salida por pad separada: todo sale por una salida estéreo.
- Las rutas de los samples son absolutas: si movés el proyecto a otra PC, hay que volver a cargarlos.
- Con resonancia alta el filtro puede subir mucho el volumen (hasta ~20 dB en el pico).
- Mover el cutoff, DRIVE, etc. se suaviza; cambiar el modo del filtro (OFF/LPF/HPF) es instantáneo.
- No hay limitador: con muchos pads a la vez se puede saturar (bajá MASTER).

## Licencia de JUCE

JUCE se distribuye bajo licencia AGPLv3 o comercial. Para uso personal con el código abierto
está bien; si vas a distribuir o vender el plugin, revisá las condiciones en <https://juce.com/juce-8-licence/>.
