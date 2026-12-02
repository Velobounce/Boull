# Compilação

Requisitos: Windows x64, Visual Studio com C++, CMake 3.25+ e JDK x64.

```powershell
$env:JAVA_HOME = 'C:\caminho\para\o\jdk'
cmake -S . -B build -A x64 -DAUTOCLICKV_BUILD_TESTS=ON
cmake --build build --config Release
```

Distribua apenas `build\Release\Boull.exe`; a DLL já está incorporada. Abra o Minecraft antes de iniciar o Boull.
