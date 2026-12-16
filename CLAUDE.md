# Project Forge — instrucciones para Claude

- Todo en español: comentarios, mensajes, commits y documentación. Identificadores de código en inglés.
- Unreal Engine 5.8 fijo durante MVP1. Solo PC (Windows). Visual Studio 2022 17.14.
- Reglas del juego en `Source/ForgeCore`: C++20 puro, sin incluir cabeceras de Unreal (salvo `ForgeCoreModule.cpp`),
  sin excepciones y deterministas (usar `forge::Random`, nunca `<random>`). Todo lo que se pueda probar fuera del
  motor va aquí y lleva tests en `Core/tests`. Toda función o clase pública del núcleo se marca con
  `FORGECORE_API` (de `forge/Export.h`), o el editor no enlaza.
- Cifras de balance: configurables (structs de configuración ahora, tablas de datos después). Nada fijo en el código.
- Mapas y Blueprints son binarios: se crean o modifican con scripts de Python en `Tools/Editor`, no a mano.
- Antes de subir cambios: `.\Tools\Build.ps1` (Windows) o `cmake -S Core -B /tmp/b && cmake --build /tmp/b && /tmp/b/ForgeCoreTests` (Linux).
