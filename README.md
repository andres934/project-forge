# Project Forge

Código del MVP1 del videojuego (nombre interno, no definitivo). Unreal Engine 5.8, C++ y solo PC.
El diseño vive en el GDD maestro del proyecto; este repositorio solo contiene el código y los datos.

## Estructura

| Carpeta | Qué hay |
|---|---|
| `Source/ForgeCore` | Núcleo de reglas en C++ puro, sin dependencias del motor: fórmulas, XP, generador de mazmorras… |
| `Source/ProjectForge` | Módulo del juego en Unreal: personaje, combate, interfaz |
| `Core` | Compilación del núcleo fuera de Unreal (CMake), tests y herramientas de línea de órdenes |
| `Tools` | Scripts de compilación y scripts de Python del editor |
| `Config`, `Content` | Configuración y assets de Unreal |

## Compilar en Windows

Requisitos: Unreal Engine 5.8 y Visual Studio 2022 (17.14) con C++ para juegos.

```powershell
.\Tools\Build.ps1              # núcleo + tests + editor
.\Tools\Build.ps1 -Solo Nucleo # solo núcleo y tests
```

## Probar el generador de mazmorras

```powershell
.\Build\Core\Release\forge_dungeon.exe 42         # dibuja la mazmorra de la semilla 42
.\Build\Core\Release\forge_dungeon.exe --lote 10000
```
