<p align="center"><img src="port/switch/icon.jpg" width="116" alt="Sierra S2"></p>
<h1 align="center">Sierra S2</h1>
<p align="center">San Andreas clásico en Nintendo Switch 2 · Adaptación de starina988</p>
<p align="center"><a href="https://github.com/coldbreathAI/Sierra-S2/releases/latest">Descargar la última versión</a> · <a href="docs/EN.md">English guide</a> · <a href="docs/BUILD.md">Build from source</a></p>

Sierra S2 es un port nativo ARM64 de la versión clásica de PC para Nintendo Switch 2. Usa el motor de PC con tres estilos visuales, los botones de PS2 por posición y una cámara de respuesta progresiva. Los textos y las opciones de Sierra están en español e inglés.

**Necesitas tu propia instalación de San Andreas para PC, edición clásica 1.0.** El juego y sus recursos no se distribuyen aquí. La edición Definitive Edition, una ISO de PS2 por sí sola o un ejecutable de Windows suelto no sirven para preparar el port.

## Empezar en Windows

1. Necesitas una Switch 2 que ya pueda ejecutar aplicaciones homebrew NRO para Switch 2, una SD y [Python 3.9 o posterior](https://www.python.org/downloads/windows/) en el PC. Usa el instalador normal de Python con Tcl/Tk.
2. En [Releases](https://github.com/coldbreathAI/Sierra-S2/releases/latest) descarga **Sierra-S2-0.4.0.zip** y descomprímelo. Los enlaces *Source code* son para compilar.
3. Abre **Preparar.cmd** en la carpeta principal. Selecciona la carpeta de tu juego de PC que contiene `data`, `models`, `audio` y `text`. Se necesitan los textos originales en inglés y español.
4. Si quieres los recursos gráficos de PS2 HD, elige tu ISO europea PAL **SLES_525.41 v2.01**. Puedes omitirla. Elige dónde crear la carpeta nueva `Listo-SD` y espera a que el asistente confirme que ha terminado.
5. Copia **la carpeta `switch` de `Listo-SD`** a la raíz de la tarjeta y abre **GTA San Andreas - Sierra S2** desde tu lanzador. La ruta final del programa debe ser `switch/SierraSA/SierraSA.nro`.

| Instalación | Espacio libre en el ordenador | Espacio libre en la SD |
|---|---:|---:|
| PC | 6 GB | 6 GB |
| PC y PS2 HD | 16 GB durante la conversión | 8 GB |

El asistente trabaja localmente. Comprueba los datos por SHA-256, omite programas de Windows y evita sobrescribir una carpeta existente. No copies el archivo ISO a la SD. Consulta la [guía del asistente para Linux o terminal](port/switch2/setup/README.md).

### Ya tengo Sierra

Cierra el juego, haz una copia de `switch/SierraSA/user/` y sustituye **solo** `switch/SierraSA/SierraSA.nro` por el de la nueva versión. Conserva `user`, `mods`, `editions` y los datos de PC. Los guardados y los ajustes siguen en la misma ubicación. Si vas a añadir PS2 HD por primera vez, prepara otra carpeta en el PC y copia también `editions/ps2` a `switch/SierraSA/editions/ps2`.

## Jugar

En el menú principal y en pausa, abre **Sierra**.

| Opción | Uso |
|---|---|
| Estilo visual | **PC** conserva el color de ordenador. **Sierra** añade calidez. **PS2 HD** incorpora recursos de tu disco al motor de PC. Cierra y vuelve a abrir el juego cuando aparezca el aviso. |
| Correcciones | Cuatro ajustes integrados de SilentPatch. Se aplican al instante y son independientes de los mods. |
| Mods y texturas | Sigue la guía de instalación o activa tus paquetes con A. Reinicia para aplicarlos. |
| Vídeos de inicio | Permite saltar los vídeos de presentación. |
| Filtro de PS2 | **Clásico** suaviza la imagen. **Nítido** conserva los tonos y alinea las capas de color. |
| Controles PS2 | Consulta las acciones a pie o en coche con izquierda y derecha. |

Sin disco instalado, **PS2** usa el filtro sobre la edición de PC. Con **PS2 HD** se adaptan 15.005 modelos, 31.928 texturas y 184 muestras de iluminación. La salida es de 1920 × 1080. Hay diferencias en reflejos, filtrado y materiales respecto al hardware original.

### Botones de Switch 2

Los botones siguen las posiciones físicas del [mando original de PS2](https://media-rockstargames-com.akamaized.net/rockstargames-newsite/img/manuals/en_us/GTATrilogy_GTASA_PS2_Manual_M01.pdf#page=3). En menús, **A acepta** y **B vuelve**.

| Botón | A pie | En coche |
|---|---|---|
| B | Correr | Acelerar |
| Y | Saltar | Frenar y marcha atrás |
| X | Entrar | Salir |
| A | Atacar | Acción del vehículo |
| L | Centrar cámara o consultar estadísticas | Acción secundaria |
| R | Fijar objetivo | Freno de mano |
| ZL / ZR | Cambiar de arma | Mirar a los lados, ambos para mirar atrás |
| Pulsar stick izquierdo | Agacharse | Claxon |
| Pulsar stick derecho | Mirar atrás | Misión especial |
| − / + | Cambiar vista / pausa | Cambiar vista / pausa |

El stick derecho responde con más precisión al empezar a girar. Se conserva la sensibilidad configurada. El mapa anterior de fábrica se actualiza al conectar el mando. Si personalizaste botones, se respetan. Para activar el esquema nuevo en ese caso, ve a **Opciones → Config. controles → Restablecer predeterminados**. Esto reemplaza la configuración personalizada.

### Qué corrige SilentPatch

- **Título de misión** mantiene la duración del nombre al cambiar de resolución.
- **Resultado de misión** ajusta cuánto tiempo se muestra el resultado.
- **Avisos de ayuda** permite leerlos al terminar una misión.
- **Cursor del mapa** adapta el grosor y los límites a la pantalla.

Son cuatro correcciones adaptadas al código nativo. Puedes activar cada una por separado. El límite de mods es independiente. Lee [cómo instalar un mod](docs/MODS.md) para ver ejemplos, prioridades y recuperación.

## Si algo falla

- **Falta un archivo o no coincide su huella.** Comprueba la edición y restaura el archivo indicado desde tu instalación limpia. Aplica los mods después de preparar la SD.
- **No aparece PS2 HD.** Comprueba que `editions/ps2` contiene `models` y `data`. Revisa si hay un archivo `mods/DISABLE`. Guarda la partida y vuelve a abrir el juego.
- **El juego se cierra al añadir un paquete.** Crea un archivo vacío `switch/SierraSA/mods/DISABLE` y reinicia. Desactiva los mods problemáticos y retira el archivo cuando hayas cerrado el juego.
- **Informar de un problema.** Indica la versión de Sierra, el perfil visual, el tipo de mando y los pasos para reproducirlo en [Issues](https://github.com/coldbreathAI/Sierra-S2/issues). Revisa `user/sierra.log` y comparte solo el fragmento necesario tras retirar datos personales. No adjuntes recursos del juego.

## Proyecto

[Compilación y pruebas](docs/BUILD.md) · [Créditos](CREDITS.md) · [Avisos](NOTICE.md) · [GPL v3](LICENSE)

Basado en CarlNX y [sa_modern](https://github.com/Almamu/sa_modern). Proyecto independiente y sin afiliación con Rockstar Games, Take-Two Interactive, Sony o Nintendo. Las licencias del código no cubren los datos comerciales del juego.
