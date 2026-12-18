---
name: forge-decision-gdd
description: Usar cuando haya que cerrar o cambiar una decisión de diseño del GDD maestro de Project Forge con Paola, una decisión a la vez.
---

# Decisión de diseño en el GDD

Fuente única del diseño: `/mnt/project-files/GDD_Videojuego_Maestro.md` (fuera del repositorio). Paola decide; Claude propone.

## 1. Preparar
1. Localizar la sección con `grep -n "^## "` y leer solo ella y las que dependan de ella (incluido el «Registro de cuestiones transversales abiertas» y el «Registro resumido de decisiones»).
2. Leer la memoria del bloque (enemigos, narrativa, cooperativo…) para no volver a preguntar algo ya decidido.
3. Comprobar choques con decisiones cerradas (estilo de combate fluido, alcance de MVP1, cifras configurables, solo PC). Si hay choque, decirlo en la propuesta.

## 2. Preguntar
- UNA decisión por vez, con `request_decision`: 2 a 4 opciones, una recomendada, consecuencias concretas en el juego (qué siente el jugador), no en el código.
- Si la pregunta depende de números, dar un ejemplo con cifras («con 4 golpes te tumba»).
- Mientras espera, seguir solo con lo que no depende de la respuesta.

## 3. Escribir en el GDD
1. Antes de un cambio grande, copia de seguridad en `/mnt/project-files/historial/GDD_Videojuego_Maestro_antes_<tema>_<AAAA-MM-DD>.md`.
2. Editar la sección con la decisión y su estado entre estos tres, siempre explícito:
   - **APROBADO (fecha)**: Paola lo eligió.
   - **PROVISIONAL**: propuesta de Claude, pendiente de visto bueno.
   - **WIP**: Paola lo aparcó a propósito.
3. Si sustituye algo anterior, añadir una línea al «Registro resumido de decisiones que sustituyen propuestas anteriores».
4. Las cifras van como valores iniciales configurables, nunca como constantes del diseño.
5. Volver a leer el archivo unos segundos después de escribirlo (carpeta de red compartida).

## 4. Propagar
- Memoria: actualizar el documento del bloque (no el índice, que solo lleva punteros).
- Si afecta a un hito ya hecho o futuro: añadir la nota a `Docs/PLAN.md` («Decisiones de diseño de Paola para más adelante») en la rama del hito activo.
- Responder a Paola en una o dos frases: qué quedó decidido y cuál es la siguiente pregunta, si la hay.
