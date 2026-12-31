# Antes de descargar

[← VINCØ](README.es.md) · [English](DOWNLOAD.md) · [Deutsch](DOWNLOAD.de.md) · **Español**

> [!CAUTION]
> **Algunos antivirus marcan VINCØ 1.1.** Windows Defender puede bloquear o borrar archivos suyos. Creemos que son falsas alarmas. Es nuestra valoración, no una prueba.
> **Los archivos ya están enviados a Microsoft y esperamos la respuesta.**
> Todo está escrito a la vista en el **[ticket #17: qué se marca, qué hemos hecho, qué responde Microsoft](https://github.com/BattleOnTheRock/VINCO/issues/17)** (en inglés).
> **Si no estás seguro, espera.** Es una buena decisión.

## Qué se marca

Analizado con VirusTotal el 31 de diciembre de 2026. Un clic en el número abre el análisis.

| Archivo | Marcado por | Nombre de la detección | Estado |
|---|---|---|---|
| `VINCO.asi`, el menú | [1 de 69](https://www.virustotal.com/gui/file/cd8e0ec9954f670508f78544aa672b5b5a58c7b081611fad6947c3e2f7d2f645) | Microsoft: `Wacatac.B!ml` | ⏳ enviado a Microsoft, a la espera de respuesta |
| `VINCOHook.dll`, conecta el menú con el juego | [1 de 70](https://www.virustotal.com/gui/file/2721b04facd04447507ead4c50965208a491405643cf4d241afb8ba927495c3c) | Microsoft: `Wacatac.B!ml` | ⏳ enviado a Microsoft, a la espera de respuesta |
| `VincoStudio.dll`, la vista previa en 3D | [1 de 59](https://www.virustotal.com/gui/file/6de7a5f31e30e2d46486e3df467c826092fc1135fe145aa248a3eb8b030c89f6) | Cynet: `Malicious (score: 100)` | ❗ aún sin comunicar |
| `vinco-recorder.exe`, solo en la descarga de la grabadora | [1 de 70](https://www.virustotal.com/gui/file/833fc1f46d70b63023da374e3e1b145d91e7cdaa4ceb9aef11502a5dec661537) | Microsoft: `Wacatac.B!ml` | ⏳ enviado a Microsoft, a la espera de respuesta |

- **A qué puede deberse:** un menú de mods se carga en el proceso del juego y llama allí a funciones. Algunos programas dañinos trabajan de forma parecida. La terminación `!ml` significa aprendizaje automático: una sospecha, no un programa dañino conocido. Además, los archivos son nuevos y no están firmados.
- **Qué hemos hecho:** los tres archivos que marca Microsoft se enviaron a Microsoft el 31 de diciembre de 2026, en la compilación de esta versión. En cuanto haya respuesta, estará en el ticket. `VincoStudio.dll` aún no está comunicado a Cynet. No empaquetamos, ofuscamos ni disfrazamos nada para esquivar un antivirus. El código está en este repositorio.

## Ten esto en cuenta, por favor

1. **No desactives tu antivirus** por VINCØ.
2. Descarga solo desde los enlaces de abajo, nunca desde una página ajena.
3. Compara la suma de verificación del zip con [`SHA256SUMS.txt`](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/SHA256SUMS.txt): [cómo se hace](INSTALL.es.md#comprobar-la-descarga).
4. Haz una copia de tus partidas guardadas.
5. ¿Tu antivirus marca algo que no está en la tabla? Dínoslo en el [ticket #17](https://github.com/BattleOnTheRock/VINCO/issues/17), por favor.

## Lo he leído: a la descarga

| Descarga | Para quién |
|---|---|
| **[VINCO-1.1.0-win64.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-win64.zip)** | **para todos.** La versión normal |
| [VINCO-1.1.0-mods-only.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-mods-only.zip) | quien ya tiene VINCØ 1.1 y solo quiere renovar los mods |
| [VINCO-1.1.0-test-version.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-test-version.zip), [VINCO-1.1.0-mod-tests.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/VINCO-1.1.0-mod-tests.zip) | quien quiere ayudar con las pruebas |
| [vinco-recorder-pre-alpha.zip](https://github.com/BattleOnTheRock/VINCO/releases/download/v1.1.0/vinco-recorder-pre-alpha.zip) | quien quiere probar la grabadora. Pre-alfa |

Qué hay de nuevo, qué está sin probar y todos los archivos: [la página de la versión](https://github.com/BattleOnTheRock/VINCO/releases/tag/v1.1.0). Cómo se instala: [INSTALL](INSTALL.es.md).
