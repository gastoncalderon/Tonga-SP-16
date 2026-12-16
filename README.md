# TONGA SP-16

Sampler virtual de 16 pads en formato **VST3** para Windows, pensado para boom bap, hip-hop,
drumless, jazz rap, soul, lofi y electrónica. Combina el flujo de trabajo de samplers clásicos
(SP-1200 / MPC) con una implementación moderna, y tiene identidad visual propia.

> **Estado: versión 0.1 (Etapa 1).** Ya carga samples, los reproduce con polifonía y se toca por
> clic o por MIDI. Las etapas siguientes (edición de waveform, bancos, kits, DSP) están pendientes.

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
│   ├── Pads/PadComponent.h/.cpp     Pad: clic, drag & drop, LED de actividad
│   └── UI/
│       ├── KnobComponent.h/.cpp     Perilla enlazada a un parámetro
│       └── TongaLookAndFeel.h/.cpp  Estilo visual (colores, perillas)
└── Tests/EngineTest.cpp             Test de consola del motor (opcional)
```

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
- Los pads responden a las notas **C1 (36) a D#2 (51)**: C1 = pad 1 … D#2 = pad 16.
- Los pads se iluminan al recibir una nota. La velocidad MIDI controla el volumen.
- También funciona con un teclado/controlador MIDI conectado a FL Studio.

## Uso

- **Cargar un sample**: arrastrá un `.wav` / `.aif` / `.aiff` sobre un pad, o clic derecho →
  *Load sample…*.
- **Tocar**: clic en el pad (más abajo en el pad = más fuerte) o MIDI.
- **LEVEL / PITCH**: perillas del pad seleccionado (borde naranja). Doble clic = valor por defecto.
- **MASTER**: volumen general.
- Los parámetros son automatizables desde el DAW (`Pad N Level`, `Pad N Pitch`, `Master Volume`).
- Los samples se guardan en el proyecto **por ruta de archivo**. Si el archivo falta al abrir el
  proyecto, el pad muestra `MISSING` y el resto del estado se recupera igual.

## Funciones implementadas (Etapa 1)

- 16 pads independientes, polifonía (hasta 32 voces con robo de voz suave).
- Carga de WAV y AIFF (mono/estéreo, cualquier frecuencia de muestreo, hasta 120 s por sample).
- Drag & drop, clic derecho (cargar / vaciar pad).
- Disparo por clic y por MIDI (sample-accurate, con velocidad).
- Volumen por pad, pitch por pad (±24 semitonos) y volumen general, con suavizado.
- Parámetros con `AudioProcessorValueTreeState` (automatización y persistencia).
- Guardado/recuperación del estado del plugin con las rutas de los samples.
- Indicador de actividad por pad (LED) y pantalla LCD con información del pad seleccionado.
- Sin operaciones de disco ni asignaciones de memoria en el hilo de audio.

## Pendiente (próximas etapas)

- **Etapa 2**: waveform, Start/End, Attack, Sustain, Pan, Reverse, zoom y preescucha.
- **Etapa 3**: bancos A/B, Mute, Solo, choke groups, nombres editables, guardar/cargar kits.
- **Etapa 4**: módulos DSP (filtros, saturación, bitcrusher, reducción de sample rate,
  transient shaper, time stretching, carácter SP, efectos globales y por pad).
- **Etapa 5**: interfaz definitiva.

## Estado de verificación (importante)

| Qué | Estado |
|---|---|
| Compilación del plugin VST3 en **Linux** (g++ 13, JUCE 8.0.12, Release) | ✅ Compila sin errores ni warnings propios |
| Test de consola del motor de audio (`Tests/EngineTest.cpp`, 18 comprobaciones) | ✅ Pasan |
| Compilación en **Windows / Visual Studio 2022 / GitHub Actions** | ⚠️ **No verificada** (no hay Windows en el entorno de desarrollo) |
| Carga en **FL Studio** y prueba con audio real | ⚠️ **No verificada** |
| Aspecto de la interfaz | ⚠️ **No visto en pantalla** (no se pudo abrir la GUI) |

Ejecutar el test del motor: `cmake -S . -B build -DTONGA_BUILD_TESTS=ON`, compilar el target
`TongaEngineTest` y ejecutarlo.

## Errores / limitaciones conocidas

- La carga de un sample se hace en el hilo de la interfaz: un archivo muy largo puede congelar
  la ventana un instante.
- Los samples son *one-shot*: el note-off MIDI no corta el sonido (llega con Attack/Sustain y
  choke groups en las etapas siguientes).
- Mover la perilla de pitch afecta también a las voces que ya están sonando.
- No hay salida por pad separada: todo sale por una salida estéreo.
- Las rutas de los samples son absolutas: si movés el proyecto a otra PC, hay que volver a cargarlos.
- No hay limitador: con muchos pads a la vez se puede saturar (bajá MASTER).

## Licencia de JUCE

JUCE se distribuye bajo licencia AGPLv3 o comercial. Para uso personal con el código abierto
está bien; si vas a distribuir o vender el plugin, revisá las condiciones en <https://juce.com/juce-8-licence/>.
