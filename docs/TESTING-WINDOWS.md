# Building and testing on Windows

Everything about building is in one place: [BUILDING.md](BUILDING.md). What the build script does, in short:

1. Double-click `build-windows.bat`, or run `tools\build-windows.ps1` in PowerShell. Neither takes a path: the script works out the folder of the project itself, so
   spaces and umlauts in it are no problem.
2. It configures, builds `VINCOHook.dll`, `VINCO.asi` and the tests (Release), runs CTest and puts the result into `package\bin`.
3. It stops at the first step that fails and keeps the exit code. The window stays open. The log is `logs\build-<date>-<time>-<pid>.log`;
   `OPEN-LATEST-LOG.bat` opens the newest one.

None of these tests needs the game. What only the game can show is tried there by the *Release test* of the test version, a build of its own: [Tests in the game](../tests-in-game/README.md).
