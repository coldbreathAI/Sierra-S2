# Sierra · Comprobar la edición visual

Ejecuta los comandos desde la raíz de la fuente. El primer test genera sus propios datos en un directorio temporal, usa los lectores de archivos y el hilo de CD reales y limpia su trabajo al terminar. En Linux necesita Bash y Clang o GCC. Con devkitA64 y libounce disponibles, exporta DEVKITPRO y añade la opción de compilación cruzada.

```bash
bash port/switch2/tests/mods/run.sh
bash port/switch2/tests/mods/run.sh --switch2
```

Para comprobar un conjunto de archivos ya convertidos, indica la carpeta que contiene los datos de PC y la subcarpeta `editions/ps2`. La prueba usa un directorio de usuario temporal. El juego y las partidas del usuario permanecen intactos.

```bash
bash port/switch2/tests/mods/inspect.sh /ruta/al/juego
bash port/switch2/tests/mods/inspect.sh --all /ruta/al/juego
```

La primera variante comprueba las tablas y enumera rechazos. `--all` también pide cada recurso empaquetado a `ReadAsset` y compara los bytes entregados con el archivo de la edición, incluidos los sectores de relleno. Comprueba los enlaces del directorio virtual y mantiene la cantidad original de entradas de PLAYER. Esta prueba verifica la lectura de recursos. La apariencia de los modelos y la estabilidad del juego necesitan pruebas de ejecución.

## Índice integrado en la aplicación

Con los cuatro IMG terminados, genera la cabecera y comprueba el resultado antes de compilar el juego.

```bash
python3 port/switch2/tests/mods/index.py /ruta/al/juego
python3 port/switch2/tests/mods/index.py --check /ruta/al/juego
```

El primer comando compila un lector temporal sin el índice integrado y ejecuta una comprobación completa. Exige que todos los registros hayan sido leídos correctamente, sin archivos ocultos por otras sustituciones. Si el conjunto cambia durante la lectura, se cancela la generación. Solo se actualiza `port/linux/platform/SierraEditionIndex.h`. El segundo comando prueba la cabecera generada y verifica que se activa el índice integrado en los cuatro archivos.

La cabecera identifica cada directorio mediante su cantidad de registros, tamaño de imagen en sectores y SHA-256 de los registros VER2. Los datos de imagen y los nombres de sus recursos quedan fuera de la cabecera. La coincidencia evita recorrer los datos completos al arrancar. La huella cubre el directorio, por lo que un cambio en el contenido que conserve la tabla puede mantener el mismo recuento inicial. Sierra valida de nuevo el formato de cada recurso del IMG cuando se solicita y utiliza los sectores de PC si falla.

Para otros directorios se aplica el examen habitual. En imágenes de al menos 8 MiB con fecha disponible se guarda un índice local regenerable en `user/Sierra-<imagen>.idx`. El índice solo contiene metadatos de identificación y resultados de comprobación. Las rutas y posiciones siempre proceden de las tablas actuales. Un perfil con recursos modificados puede requerir más tiempo en su primer inicio.

## Rutas y compatibilidad

La edición se monta al arrancar el perfil 2. La selección de otro perfil o los cambios en los paquetes se aplican al reiniciar. El marcador vacío `mods/DISABLE` anula edición y mods sin borrar las preferencias.

| Ubicación bajo `editions/ps2` | Contenido |
| --- | --- |
| `models/gta3.img`, `models/gta_int.img`, `models/cutscene.img` | Sustituciones TXD y DFF compatibles con PC, por nombre existente |
| `models/player.img` | TXD dentro del límite de memoria y DFF de ropa con tres clumps y la misma cantidad de sectores que el original de PC |
| `models/gta3/`, `models/gta_int/`, `models/cutscene/`, `models/player/` | Archivos sueltos con la misma política que su imagen correspondiente |
| `models/` y subdirectorios | Diccionarios TXD externos existentes, con su ruta original |
| `data/timecyc.dat` | Tabla de 23 climas y ocho muestras por clima, según el lector del juego |

La prioridad, de mayor a menor, es la selección de mods de usuario, los archivos sueltos de la edición, sus imágenes y los originales de PC. Los nombres se comparan sin distinguir mayúsculas ASCII. Un destino compartido por archivos sueltos y empaquetados cuenta una sola vez. Las cifras indican recursos compatibles instalados, también cuando el perfil activo es otro. Se señala una edición parcial si hubo rechazos o falta alguna de las clases de texturas, modelos o iluminación.

Cada imagen es VER2 parcial, con sectores de 2048 bytes, nombres terminados en cero de hasta 23 bytes, tamaño en sectores y `realSize` cero. Los registros deben ser únicos, no solaparse y tener un destino existente en la imagen de PC correspondiente. Se permiten hasta 65.536 registros por imagen y 16 MiB por recurso. Los archivos sueltos de edición tienen un presupuesto de 32.768 entradas recorridas, contando las carpetas. `anim/cuts.img` no forma parte del montaje.

El lector admite TXD para PC con raster D3D9 BGRA, BGRX o DXT1/3/5 y un subconjunto D3D8 sin comprimir. Comprueba cada nivel de textura. En GTA3, GTA_INT y CUTSCENE, cada DFF debe contener un único clump de PC con geometrías genéricas y puede incluir un diccionario UV previo. Se comprueba cada luz, incluidas su referencia de frame, sus propiedades y sus extensiones. Las cámaras quedan excluidas.

En PLAYER se requieren tres clumps genéricos consecutivos y solo se permiten ceros como relleno final. La sustitución de ropa conserva la dirección y el tamaño en sectores del DFF original. El lector descarta las direcciones compartidas por más de una entrada. Los formatos nativos de PS2 se descartan. La herramienta de conversión se utiliza fuera de la consola.
