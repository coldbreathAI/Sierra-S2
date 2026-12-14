# Sierra RW

Conversor local para archivos RenderWare de una edición PS2 de San Andreas. Se ejecuta en PC, fuera de la consola y del juego. La carpeta incluye fuentes de la herramienta y sus dependencias. Los ejemplos de prueba se generan durante la compilación.

## Uso

Indica un solo archivo de entrada y una ruta de salida nueva con la misma extensión. El directorio de destino debe existir.

```sh
./sierra-rw entrada.txd salida.txd
./sierra-rw entrada.dff salida.dff
```

En PowerShell usa `.\sierra-rw.exe` con los mismos argumentos. El programa devuelve 0 al completar la conversión y un valor distinto de 0 en caso de error. El importador debe verificar el código de salida antes de publicar cada archivo. Un aviso sobre coordenadas UV corregidas es compatible con el código 0.

La herramienta se limita a activos locales de confianza y un único archivo por proceso. El código de terceros tiene aserciones y puede abortar ante datos dañados. Descarta los archivos rechazados. Conserva los originales para poder restaurarlos. Los archivos IMG, las ISO y las carpetas completas requieren un importador externo.

## Qué convierte

- TXD con dispositivo PS2 o sin especificar, firma nativa PS2 por textura y transferencias GIF de versión 2. Admite índices de 4 u 8 bits y RGBA de 32 bits. Lee la paleta, recompone los píxeles desde el diseño PS2 y adapta el alfa. El destino es TXD de dispositivo 2, plataforma 9 y formato A8R8G8B8. Conserva nombres, máscaras y filtros. Regenera los niveles mip necesarios a partir del nivel principal usando colores ponderados por alfa. El resultado puede ocupar más espacio.
- DFF con geometría nativa PS2. Desinstancia los datos nativos y conserva la geometría independiente de plataforma. Admite diccionarios UV iniciales y varios clumps. Traduce los identificadores de renderizado de edificios y vehículos y asigna los equivalentes de skin y MatFX. Los clumps ya genéricos que superan la validación se mantienen. Comprueba los límites de los bloques, las referencias de mallas y materiales, las posiciones y los índices de triángulos. Las coordenadas UV no finitas en geometría desinstanciada se sustituyen por el origen de la textura.
- Se permite relleno de sector al final de las entradas IMG. Los resultados se vuelven a leer en memoria con la plataforma D3D9 antes de abrir el destino. Hay un límite de 256 MiB por recurso y por bloque de memoria de RW. La validación no garantiza la equivalencia del renderizado de todos los efectos de PS2 ni el funcionamiento del juego en consola.

## Compilación y pruebas

Probado en Ubuntu 24.04 x86-64 con Bash, GCC y G++ 13, CMake, Ninja, GNU tar, gzip y Python 3. Para generar el ejecutable de Windows se necesitan también los compiladores MinGW-w64 x86-64 POSIX de GCC y G++ 13. Desde esta carpeta, con las dependencias de sistema instaladas, la compilación funciona sin conexión.

```sh
bash build.sh linux ./out
bash build.sh windows ./out
```

Cada ejecución usa un directorio temporal independiente y reemplaza el ejecutable de su plataforma en el destino de compilación. Se puede ajustar el paralelismo mediante la variable de entorno `JOBS`. El destino Linux ejecuta automáticamente `test.cpp` y `test_cli.py`. Las pruebas crean una malla triangular con color y coordenadas UV, además de patrones de 4, 8 y 32 bits. Verifican los píxeles BGRA, las transparencias, los mipmaps, los datos de vértices, las coordenadas inválidas, el rechazo de plataformas incorrectas o entradas truncadas, la conservación de archivos existentes y las entradas de varios clumps.

## Comprobaciones de esta edición

Se procesaron dos veces los 19.191 recursos de la muestra local de la edición europea. Se aceptaron los 4.016 TXD, incluidos 38 externos, y 15.173 de 15.175 DFF. Los 19.189 resultados fueron idénticos entre ambas pasadas en Linux. Dos entradas genéricas de player.img, `mohican.dff` y `shirt.dff`, tienen límites de clump incoherentes y se rechazan. El importador puede conservar los recursos originales de PC para esas entradas. Se corrigieron siete pares UV entre `cscamera.dff`, `gb_foodwrap01.dff` y `gb_foodwrap04.dff`. Siete muestras representativas produjeron archivos idénticos entre Windows x64 y Linux x86-64.

## Fuentes y licencias

El conversor independiente y sus pruebas se ofrecen bajo GPL-3.0-o-posterior. Consulta `COPYING`. Mantén los avisos y el código fuente junto a la herramienta al redistribuirla.

El archivo `sources.tar.gz` contiene las partes utilizadas de dos repositorios de aap, con sus respectivas declaraciones de licencia y avisos originales.

- [librw](https://github.com/aap/librw/tree/18532c2e13efbc1aa43f0b00b4459831f9414de0), MIT, copyright 2014 aap. Consulta `LICENSE-librw` y las cabeceras de los componentes incluidos, entre ellos LodePNG.
- [librwgta](https://github.com/aap/librwgta/tree/eb06ee545af46298696532b6f394cf83ac1337c3), complementos de aap bajo la opción GPL declarada por el autor en `librwgta/README.md`. El conversor compila gtaplg, rsps2 y rsxbox para resolver los complementos registrados.

