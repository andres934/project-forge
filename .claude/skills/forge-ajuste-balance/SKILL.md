---
name: forge-ajuste-balance
description: Usar cuando Paola pida cambiar una cifra o sensación de juego tras probar (daño, tiempos, ventanas, estamina, XP) en Project Forge.
---

# Ajuste de balance tras una prueba

## 1. Traducir la sensación a cifras
- Si Paola describe una sensación («el duelista debe dar miedo», «el combo va rápido»), convertirla en una cifra medible: golpes para tumbarte, segundos de ventana, horas hasta un nivel.
- Proponer el valor nuevo con su efecto en palabras: «raso 29 → te tumba en 4 golpes».

## 2. Encontrar dónde vive la cifra
Por orden de preferencia:
1. `Config/DefaultGame.ini` (`UPROPERTY(Config)`): se cambia sin recompilar; dejar un comentario `; <motivo> (prueba del <fecha>)`.
2. Valor por defecto del struct `<Algo>Config` en `Source/ForgeCore/Public/forge/`.
3. Si la cifra está fija en la lógica, primero sacarla a un struct de configuración o a `DefaultGame.ini` (regla del proyecto: nada fijo en el código) y luego cambiarla.

## 3. Comprobar
- Si toca XP, curvas o atributos: ejecutar `forge_sim` (y `--perfil x5` si procede) y comparar horas a los niveles 20/40/60/80/99 antes y después.
- Si un test del núcleo fija la cifra antigua, actualizar el test para que compruebe el comportamiento («4 golpes tumban»), no el número suelto.
- Núcleo: `cmake -S Core -B /tmp/b && cmake --build /tmp/b && /tmp/b/ForgeCoreTests`.
- Si cambió código de Unreal, encargo al PC (skill `forge-hito`, paso 4). Si solo cambió `DefaultGame.ini`, basta con `git pull` y reabrir el editor.
- En la sesión del PC, con unreal-mcp, se puede leer la propiedad en el editor para confirmar que el valor nuevo llegó.

## 4. Registrar
- Commit: «Hito N: <qué cambió> (<cifra vieja> → <cifra nueva>, <efecto>)».
- `Docs/PLAN.md`: cifras finales en la fila del hito cuando Paola lo apruebe.
- Memoria del plan del MVP1: solo las cifras finales y las dudas que Paola dejó para más adelante (por ejemplo, ritmo de subida de nivel para el hito 7).
- A Paola: tabla corta antes/después y qué notar en la próxima prueba.
