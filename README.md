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

## Ver y simular al jefe de la mazmorra

```powershell
.\Build\Core\Release\forge_boss.exe --combate    # cuánto dura el combate según el daño por golpe
.\Build\Core\Release\forge_boss.exe > posturas.txt
python Tools\Editor\preview_boss.py posturas.txt lamina.png   # lámina con sus posturas (numpy y Pillow)
```

## Simular el ritmo de progresión

```powershell
.\Build\Core\Release\forge_sim.exe              # horas hasta los niveles 20/40/60/80/99 por perfil de juego
.\Build\Core\Release\forge_sim.exe --perfil x5  # con el perfil de desarrollo
.\Build\Core\Release\forge_sim.exe --calibrar   # recalcula las escalas de XP para las horas objetivo
.\Build\Core\Release\forge_sim.exe --csv        # salida para analizar
```
