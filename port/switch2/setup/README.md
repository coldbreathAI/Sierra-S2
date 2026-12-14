# Preparar una tarjeta SD / Prepare an SD card

## Español

Necesitas Python 3.9 o posterior, la versión para Switch 2 de Sierra y tu propia instalación limpia de **San Andreas clásico para PC 1.0**, con los textos en inglés y español. Descomprime el ZIP de la versión antes de empezar. El programa funciona sin conexión.

1. En Windows abre **Preparar.cmd**. Elige la carpeta de PC que contiene `data` y `models`. No hace falta copiar el ejecutable de Windows.
2. Para jugar con los recursos de PC, responde **No** a la pregunta sobre PS2 HD. Para añadir PS2 HD, responde **Sí** y selecciona tu imagen de disco PAL europeo `SLES_525.41` v2.01. Este paso es opcional. En ambos casos se necesitan los datos de PC.
3. Elige una carpeta del ordenador donde se pueda crear `Listo-SD`. Reserva 6 GB libres para PC o 16 GB durante la conversión de PS2. Espera al mensaje **Listo**.
4. Copia la carpeta `Listo-SD/switch` a la raíz de la tarjeta. Reserva 6 GB en la tarjeta para PC u 8 GB con PS2 HD. La ISO se queda en el ordenador.
5. Con el perfil opcional instalado, elige **Sierra → Estilo visual → PS2 HD**. Cierra el juego por completo y vuelve a abrirlo.

Si ya usabas Sierra, guarda antes una copia de `switch/SierraSA/user`. Para actualizar solo el programa basta con sustituir `switch/SierraSA/SierraSA.nro` y conservar las otras carpetas. El preparador siempre crea una carpeta nueva. Si una comprobación falla, revisa el nombre del archivo indicado y restaura el original de tu instalación limpia. Los mods se añaden después desde `switch/SierraSA/mods`.

## English

Use Python 3.9 or later, the Sierra Switch 2 release and your own clean installation of **classic San Andreas PC 1.0**, including the English and Spanish text files. Extract the release ZIP first. Preparation works offline.

1. On Windows, open **Preparar.cmd** and choose the installed game folder containing `data` and `models`. You can leave the Windows executable on your PC.
2. Choose **No** for the PC visuals alone. To add PS2 HD, choose **Yes** and select your European PAL disc image (`SLES_525.41` v2.01). Both choices require PC data.
3. Pick a location on your computer for the new `Listo-SD` folder. Allow 6 GB for PC or 16 GB during PS2 conversion. Wait for **Ready**.
4. Copy the `switch` folder inside `Listo-SD` to the root of your card. Allow 6 GB on the card for PC or 8 GB with PS2 HD. Keep the ISO on your computer.
5. If installed, select **Sierra → Visual style → PS2 HD**, close the game completely and launch it again.

If you already use Sierra, back up `switch/SierraSA/user`. For a program-only update, replace `switch/SierraSA/SierraSA.nro` and keep your other folders. The preparer always creates a fresh folder. If a check fails, restore the named file from your clean installation. Install mods separately in `switch/SierraSA/mods`.

## Terminal

Desde la raíz del proyecto / From the project root

```sh
python3 -B port/switch2/setup/prepare.py --pc "/path/to/GTA San Andreas" --out "Listo-SD"
```

Con PS2 HD / With PS2 HD

```sh
python3 -B port/switch2/setup/prepare.py --pc "/path/to/GTA San Andreas" --ps2 "/path/to/disc.iso" --out "Listo-SD-HD"
```

En Windows puedes usar `py -3` en lugar de `python3`. Sin argumentos el asistente pide las rutas. Desde el código fuente indica tu compilación con `--nro build-sierra/switch/SierraSA/SierraSA.nro`. Para PS2 HD se necesita Sierra RW en `port/switch2/convert` o su ruta con `--converter`. En Linux da permiso de ejecución con `chmod +x port/switch2/convert/sierra-rw` si se perdió al descomprimir.

Windows users can substitute `py -3` for `python3`. Without arguments the script prompts for paths. Source builds can use `--nro build-sierra/switch/SierraSA/SierraSA.nro`. PS2 HD requires Sierra RW in `port/switch2/convert` or a path passed with `--converter`. On Linux, run `chmod +x port/switch2/convert/sierra-rw` if extraction dropped its executable flag.

## Comprobaciones / Checks

`pc.sha256` y `ps2-input.sha256` contienen nombres y huellas SHA-256. Se verifican 407 archivos de referencia de PC, de los que cinco son opcionales, y ocho recursos del disco si se solicita PS2 HD. Los archivos adicionales de la instalación se omiten. Mantén en privado las carpetas que genera el programa.

`pc.sha256` and `ps2-input.sha256` contain filenames and SHA-256 hashes. The preparer checks 407 reference PC files, five of them optional, and eight disc resources if PS2 HD is requested. It skips unrelated files. Keep generated folders private.

```sh
python3 -B port/switch2/setup/test_prepare.py
```

