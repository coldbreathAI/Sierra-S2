# Mods y texturas

[English](#mods-and-textures) · [Inicio](../README.md)

## Ejemplo para un coche

El nombre de la carpeta es el que aparece en el juego. Puedes poner el modelo y la pintura del mismo vehículo juntos y alternar ambos con un solo botón.

```text
switch/SierraSA/mods/
└── 03 Infernus/
    └── models/
        └── gta3/
            ├── infernus.dff
            └── infernus.txd
```

Un mod es un paquete de la comunidad que cambia datos como una pintura,
un modelo o la iluminación. Las correcciones de SilentPatch se configuran
por separado en Sierra > Correcciones. El juego incluye esas cuatro
correcciones. Los mods de la comunidad los eliges tú.

## INSTALAR UN MOD

1. Cierra el juego. Descomprime en el PC un mod de la versión clásica.
2. En la SD abre switch/SierraSA/mods y crea una carpeta con su nombre.
3. Copia dentro la carpeta models o data. Ejemplos de rutas completas

    switch/SierraSA/mods/01 Cielo/data/timecyc.dat
    switch/SierraSA/mods/02 Pintura/models/generic/vehicle.txd
    switch/SierraSA/mods/03 Infernus/models/gta3/infernus.txd
    switch/SierraSA/mods/03 Infernus/models/gta3/infernus.dff

   Si el mod trae infernus.txd suelto, crea models y dentro gta3.
   Si el ZIP ya trae models, evita repetir la carpeta models dos veces.
   Conserva el nombre del archivo original que debe sustituir.

4. Abre Sierra > Mods y texturas. Los paquetes nuevos están inactivos.
   Pulsa A sobre uno y cierra el juego por completo. Vuelve a abrirlo.
   Activo significa que ya se usa. Si aparece un aviso de reinicio,
   tu elección está guardada y se aplicará al abrir otra vez el juego.
   Con más de cinco mods, cambia de página con izquierda y derecha.
5. Para quitarlo, pulsa A de nuevo y reinicia. Desactivar todos conserva
   los archivos y desactiva los mods en el siguiente inicio.

## COMPATIBILIDAD

- Usa archivos TXD y modelos DFF compatibles con el motor de PC. El límite
  por archivo es 16 MiB. Si sustituyen una entrada del archivo gta3.img,
  ponlos en models/gta3. Para otros IMG usa gta_int, cutscene o player.
  Las prendas DFF de player deben mantener los tres cuerpos y el tamaño
  en sectores del original. Hay comprobaciones de formato y tamaño.
- Para cambios de datos se admiten DAT, CFG, IDE, IPL y ZON de texto
  existentes de hasta 4 MiB por archivo. Se excluyen los manifiestos.
  La tabla timecyc.dat necesita las 184 filas.
- El cargador omite ZIP, IMG enteros, PNG, DDS, scripts CLEO y DLL o ASI
  de Windows. Instala los mods de uno en uno. Un paquete puede aparecer
  si solo se reconoce una parte de sus archivos.
- Hasta 256 paquetes y 32.768 entradas examinadas. Un mod de alta
  resolución puede consumir más memoria de la disponible.
- Los mods tienen prioridad sobre el perfil gráfico. Si dos cambian el
  mismo archivo prevalece el último por orden alfabético. Usa los prefijos
  01, 02 y 03 para fijar el orden. Conserva una copia de user en el PC.

## SI UN PAQUETE FALLA

Con el juego cerrado crea aquí un archivo vacío llamado DISABLE, sin
extensión. Esto suspende también PS2 HD y permite arrancar con datos de PC.
Retira de la SD la carpeta del mod que falla. Cierra el juego, retira
DISABLE y vuelve a abrirlo. Si un paquete no aparece, comprueba el nombre,
la estructura, el formato y el tamaño de sus archivos.

## Mods and textures

A mod is a community pack that changes content such as textures, models
or weather. The four built-in fixes are under Sierra > Game fixes.

1. Close the game and unzip a classic PC mod on your computer.
2. Create one folder per mod inside switch/SierraSA/mods on the SD card.
3. Put the mod's models or data folder inside. Examples

    switch/SierraSA/mods/01 Sky/data/timecyc.dat
    switch/SierraSA/mods/02 Paint/models/generic/vehicle.txd
    switch/SierraSA/mods/03 Infernus/models/gta3/infernus.txd
    switch/SierraSA/mods/03 Infernus/models/gta3/infernus.dff

   If you have just infernus.txd, create models/gta3 inside your mod.
   Keep the replacement's original filename. Avoid models/models.
4. Open Sierra > Mods and textures. New packs start disabled. Press A
   to enable one, quit completely and relaunch. Check that the pack
   is active. Switch pages with left and right when there are over five.
5. Press A again and restart to disable a pack. Disable all keeps the
   files on disk. Back up your user folder before experimenting.

PC-compatible TXD and DFF files can replace existing entries in gta3,
gta_int, cutscene and player, up to 16 MiB each. PLAYER clothing models
need all three body clumps and the original sector count. Text data can
replace existing DAT, CFG, IDE, IPL and ZON files up to 4 MiB each. Game
manifests are excluded. The timecyc.dat table needs all 184 rows.
The loader skips whole IMG files, archives, raw PNG/DDS, CLEO, ASI and DLL.
A pack can appear even if only some files are compatible.

There are limits of 256 packs and 32,768 scanned entries. Memory also
matters. Enabled mods override visual profiles. The last active pack
alphabetically wins on conflicts. Use numbered prefixes to set order.

To recover, close the game and create an empty file named DISABLE with
no extension in this folder. This also pauses PS2 HD. Move the faulty
pack off the card and remove DISABLE with the game closed, then restart.
