---
name: forge-hito
description: Usar al empezar, ajustar o cerrar un hito del MVP1 de Project Forge (código del núcleo, Unreal, encargo al PC de Paola, prueba y aprobación).
---

# Ciclo de un hito de Project Forge

Todo en español (mensajes, commits, comentarios, documentación); identificadores en inglés.
Un hito por hilo. Paola decide y prueba; Claude escribe todo el código.

## 1. Arranque
1. Leer `CLAUDE.md`, `Docs/PLAN.md` (fila del hito, «Decisiones de Paola para más adelante», «Pendientes para el hito 15») y la memoria del proyecto sobre el plan del MVP1.
2. Leer en el GDD maestro (`/mnt/project-files/GDD_Videojuego_Maestro.md`) solo las secciones que gobiernan el hito. Si falta una decisión de diseño que el código necesita, NO inventarla en silencio: usar la skill `forge-decision-gdd` o marcarla como elección PROVISIONAL de Claude y avisar.
3. Publicar la lista de pasos: núcleo → tests → Unreal → scripts del editor → encargo al PC → comprobación en el editor → prueba de Paola → ajustes → aprobación.

## 2. Núcleo (`Source/ForgeCore`)
- C++20 puro, sin cabeceras de Unreal (salvo `ForgeCoreModule.cpp`), sin excepciones, determinista: `forge::Random`, nunca `<random>`.
- Cabecera en `Public/forge/<Sistema>.h`, implementación en `Private/<Sistema>.cpp`. Toda función o clase pública con `FORGECORE_API`.
- Cada cifra de balance en un struct `<Algo>Config` con valores por defecto; nada fijo en la lógica.
- Tests en `Core/tests/<Sistema>Tests.cpp` con `TEST_CASE("frase en español")` y `CHECK(...)`; añadir el archivo nuevo a la lista de `Core/CMakeLists.txt`.
- Verificar: `cmake -S Core -B /tmp/b && cmake --build /tmp/b && /tmp/b/ForgeCoreTests`. Si falla, volver a ejecutar solo lo que falló mientras se arregla.

## 3. Unreal (`Source/ProjectForge`)
- La capa de Unreal solo traduce: entrada, animación, HUD y física llaman al núcleo; las reglas no viven aquí.
- Valores ajustables como `UPROPERTY(Config)` con su línea comentada en `Config/DefaultGame.ini` (se cambian sin recompilar).
- Comandos de consola `Forge<Algo>` para probar sin teclado (como `ForgeUsar`, `ForgeMunecos`, `ForgeMazmorra`).
- Mapas y Blueprints nunca a mano: scripts en `Tools/Editor/*.py`, idempotentes (borran y recrean lo que lleva su prefijo).
- Assets de Epic o de terceros NUNCA al repo (es público): rutas en `.gitignore`, importación por script.

## 4. Encargo al PC de Paola (Remote Control)
La nube no tiene Unreal ni llega al editor. Subir la rama y abrir `start_remote_control` con la carpeta `E:\andre\Documents\Proyectos\ProjectForge` y unas instrucciones con esta forma:

```
Trabaja en la carpeta principal E:\andre\Documents\Proyectos\ProjectForge, NO en un worktree (si no, Paola no ve los cambios).
1. Si el editor de Unreal está abierto, guarda y ciérralo antes de compilar.
2. git fetch && git checkout <rama> && git pull
3. .\Tools\Build.ps1
4. (si aplica) ejecutar Tools\Editor\<script>.py con UnrealEditor-Cmd -run=pythonscript
5. Si MSVC da errores, corrígelos lo mínimo, haz commit en la misma rama y súbelo.
6. Abre el editor y haz la comprobación del paso 5 de la skill forge-hito con unreal-mcp.
7. No empieces nada más. Informa: compilación, tests, avisos, commits que hiciste y lo que viste en el editor.
```

## 5. Comprobación en el editor con unreal-mcp (sesión del PC)
Solo funciona en la sesión del PC, con el editor abierto (el servidor MCP arranca solo, en `127.0.0.1:8000/mcp`; lo configuran `.mcp.json` y `Config/DefaultEditorPerProjectUserSettings.ini`).
- Descubrir herramientas con `list_toolsets` / `describe_toolset` y llamarlas con `call_tool`.
- Antes de nada, una llamada de solo lectura (listar actores del mapa `ZonaPruebas`) para confirmar que el editor responde.
- Comprobar lo que el hito cambió: actores colocados por los scripts, propiedades de configuración, registro de salida sin errores, capturas de pantalla de la zona.
- Cambios en el mapa o en Blueprints: siguen yendo por scripts de `Tools/Editor`; el MCP sirve para ejecutarlos, revisar y probar, no para dejar cambios binarios hechos a mano sin script.
- Guardar antes y después de cualquier cambio masivo. No usar `--dangerously-skip-permissions` con el MCP cargado.
- Esta comprobación NO sustituye la prueba de Paola: la sensación de juego la decide ella.

## 6. Prueba de Paola
Enviarle una guía corta de qué probar: teclas, comandos de consola y qué debería sentir o ver. Una lista de 3 a 6 puntos, no más.

## 7. Ajustes tras la prueba
Usar la skill `forge-ajuste-balance` para cada cifra que pida cambiar. Cada ronda de ajustes: commit «Hito N, ajustes tras la prueba de Paola: …».

## 8. Cierre (solo cuando Paola lo apruebe en sus palabras)
1. Actualizar la fila del hito en `Docs/PLAN.md` con «Hecho (aprobado por Paola el <fecha>; cifras finales)».
2. Apuntar en «Pendientes para el hito 15» lo que quedó como provisional en arte o animación.
3. Commit «Plan: hito N aprobado por Paola» y subir a `main` (Paola autoriza la subida al aprobar).
4. Actualizar la memoria del plan del MVP1: estado, cifras finales y elecciones PROVISIONALES de Claude que siguen pendientes de visto bueno.
5. El siguiente hito va en un hilo nuevo.
