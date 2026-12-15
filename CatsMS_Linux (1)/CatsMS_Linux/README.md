# Cats M.S Linux 3.0 — actualización Qt/QML

Esta es la versión de desarrollo de Cats M.S para Linux. Está hecha con C++20, Qt 6/QML y GStreamer. El archivo `resources/logo.png` se usa para la identidad de la aplicación; las canciones deben mostrar sus propias carátulas cuando existan.

## Qué incluye esta versión

- Diseño de una sola ventana con panel «Reproduciendo ahora», biblioteca, cola, playlists, información/letras y barra inferior de reproducción.
- Biblioteca persistente: guarda las rutas locales añadidas y vuelve a cargarlas al iniciar.
- Importación de varios archivos y exploración recursiva de carpetas.
- Búsqueda por título, artista y álbum; orden por título, artista, álbum o fecha del archivo.
- Reproducción GStreamer con reproducir/pausar, anterior/siguiente, avance/retroceso de 15 segundos, volumen, aleatorio y repetición de la canción actual.
- Cola editable y persistente: permite agregar al final, poner una canción después de la actual, reproducir una entrada o quitarla.
- Playlists persistentes: crear, renombrar, eliminar, cambiar de lista y añadir o quitar canciones.
- Lectura de letras locales `.lrc` sincronizadas y `.txt` sin sincronización. Busca junto al audio y en subcarpetas `Lyrics` o `Letras`.
- Lectura de metadatos y carátula integrada cuando está disponible `gstreamer-pbutils`; también busca portadas locales `cover.jpg`, `cover.png`, `folder.jpg`, `folder.png`, `front.jpg` y `albumart.jpg`.
- Configuración centralizada: temas Cats Velvet, Midnight y Graphite; atajos editables y acciones de doble clic/clic central.
- Modo mini.

## Requisitos en Arch Linux / CachyOS

```bash
sudo pacman -S --needed \
  base-devel cmake ninja pkgconf \
  qt6-base qt6-declarative \
  gstreamer gst-plugins-base gst-plugins-good \
  gst-plugins-bad gst-plugins-ugly gst-libav
```

Los códecs disponibles dependen de los complementos GStreamer instalados en el sistema. Si `gstreamer-pbutils-1.0` está disponible durante la configuración, se activa la lectura de metadatos; si no, la aplicación usa el nombre del archivo como título y muestra artista/álbum desconocidos.

## Compilar y ejecutar

Desde la carpeta `CatsMS_Linux`:

```bash
rm -rf build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/cats-ms
```

También se puede usar `packaging/build-arch.sh` para configurar y compilar.

## Controles iniciales

| Acción | Atajo inicial |
|---|---|
| Reproducir / pausar | Ctrl + Espacio |
| Canción anterior | F7 |
| Siguiente canción | F8 |
| Retroceder / avanzar 15 s | Alt + ← / Alt + → |
| Añadir archivos / carpeta | Ctrl + O / Ctrl + Shift + O |
| Buscar | Ctrl + F |
| Aleatorio / repetición | Ctrl + Shift + S / Ctrl + Shift + R |
| Agregar a cola / poner después | Ctrl + Enter / Ctrl + Shift + Q |
| Reproducir selección | Ctrl + Shift + Enter |
| Agregar selección a playlist actual | Ctrl + L |

En la biblioteca, doble clic reproduce o agrega a la cola según la configuración; clic central ejecuta la acción alternativa. Ambas acciones se pueden cambiar en Configuración → Ratón.

## Persistencia

La biblioteca, las playlists, la cola, el tema y los atajos se guardan mediante `QSettings` en la configuración de usuario de Cats M.S. Los archivos originales no se mueven ni se copian.

Las letras son locales: esta versión no descarga letras desde Internet. Para sincronización usa un `.lrc` con el mismo nombre base que la canción; para texto plano usa `.txt`.

## Estado de validación

La fuente se revisó estáticamente y se preparó el paquete, pero este entorno de preparación no tiene instalados los SDK de Qt 6 ni GStreamer, así que aquí no es posible compilar ni ejecutar una prueba real. Debes compilarlo en tu CachyOS con los comandos de arriba. No se presenta como una compilación verificada todavía.


## Cambios incluidos en esta entrega

- Organización de la cola y menú contextual para las canciones.
- Personalización de apariencia, playlists y orden de reproducción.
- Mejoras para reducir el trabajo de la interfaz al cargar metadatos.
- Ajuste para que la carátula de cada canción no se sustituya por el logo de Cats M.S.
- La cola tiene un límite de 35 pistas.

## Antes de publicar una versión estable

Esta entrega reúne los cambios de desarrollo preparados hasta la corrección de carátulas 3.0.10. El código se revisó y se empaquetó, pero no se compiló en este entorno porque aquí no están instalados Qt 6 ni GStreamer. La compilación y la prueba de reproducción deben confirmarse en CachyOS antes de marcarla como estable.

Si encuentras un fallo, comparte el mensaje completo de la terminal y qué estabas haciendo cuando apareció. Así podemos corregir el problema sin tocar partes que ya funcionan.

## Instalador de dependencias (primera versión)

`packaging/catsms-setup.sh` es el primer instalador auxiliar de Cats M.S. Detecta distribuciones basadas en Arch, Debian/Ubuntu, Fedora y openSUSE, y solicita la instalación de los componentes de ejecución de Qt 6 y GStreamer.

- En escritorios con Zenity o KDialog muestra una confirmación gráfica.
- La autorización administrativa se delega a `pkexec`/Polkit; el instalador nunca lee, almacena ni transmite la contraseña.
- Si se ejecuta desde una terminal y `pkexec` no está disponible, puede recurrir a `sudo`.
- Tras instalar, busca `cats-ms` en `build/cats-ms`, junto al instalador o en ubicaciones habituales y lo abre si está disponible.

Para probarlo desde el proyecto compilado:

```bash
chmod +x packaging/catsms-setup.sh
./packaging/catsms-setup.sh
```

Esta es una primera etapa del instalador, no el paquete final de distribución: el ejecutable `cats-ms` debe estar compilado o incluido junto al instalador. La compatibilidad de nombres y versiones de paquetes debe validarse en cada distribución antes de publicar una versión estable. La compilación desde código fuente también necesita las herramientas de desarrollo (CMake, Ninja y compilador), que no se instalan con este asistente de dependencias de ejecución.
