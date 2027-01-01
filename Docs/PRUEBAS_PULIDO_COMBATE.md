# Pulido del combate: guion para el PC

Orden para comprobar en el juego lo que hay en `claude/project-thread-6v0zxr` y grabar el antes y el después. Nada de esto está
compilado ni probado en Unreal todavía. No se fusiona con `main` sin que Paola lo apruebe.

## Antes de empezar

1. Guardar todo en el editor y cerrarlo. Conservar los cambios locales de Paola. Trabajar en la carpeta principal, no en un worktree.
2. Las grabaciones del antes y el después usan el mismo sitio, la misma cámara, el mismo nivel y el mismo equipo.

## 1. Grabar el antes (main, 578b16a)

Compilar con `.\Tools\Build.ps1` y generar las animaciones y efectos de ese punto. Grabar cada escena unos 5–10 s, a 60 FPS y con sonido:

| Escena | Qué se hace |
| --- | --- |
| A | Combo Relámpago completo contra un saqueador raso |
| B | El mismo combo contra rompemuros, lobo, jabalí y larva |
| C | `ForgeRomper` y remate con el combo básico |
| D | `ForgeRomper` y una habilidad sobre el enemigo roto |
| E | Golpe cargado, al mínimo y al máximo |
| F | Ráfaga entera (4 s), Doble palma, Hacha invertida, Embestida y Mil direcciones |
| G | Matar a un raso con un golpe normal, y a otro en el aire |
| H | Romper a un raso estando solo y estando rodeado |

## 2. Compilar la rama

1. Pasar a la rama y ejecutar `.\Tools\Build.ps1`.
2. Ejecutar `Tools/Editor/create_fist_anims.py` y `Tools/Editor/create_combat_fx.py`.
3. Comprobar que existen las animaciones `EA_*` nuevas, los sonidos `toca_*` y los efectos `trozos_*`, sin avisos en el registro.

## 3. Comprobar

- **Remate**: solo rematan el combo, su golpe cargado y el contraataque. Una habilidad sobre un roto lo saca del aturdimiento sin el
  daño extra (en las métricas, `suelta` 1 y `remate` 0). La habilidad que rompe no gasta su propia ruptura con los golpes que le quedan.
- **Reacciones**: la dirección coincide con la del golpe. El rompemuros cede poco. El aturdimiento se repite mientras siga roto y se
  corta al recuperarse. Nadie se queda tumbado, flotando o congelado, tampoco al reaparecer.
- **Aire**: el lanzado vuela, cae y se levanta. Quien muere en el aire cae al suelo. La ceniza empieza por la cabeza.
- **Ataques imparables**: un enemigo que ya ha empezado uno no se corta ni se mueve con un empujón.
- **Clic**: el golpe sale al pulsar. Mantener el clic pasa al golpe cargado sin que el ligero llegue a dar, también pegado al enemigo.
  Con clics rápidos salen los cinco golpes. Con clics lentos no hay tirones en la animación.
- **Memoria de la entrada**: una habilidad o un clic pulsados durante el esquive o el tambaleo salen al acabar, una sola vez.
- **Salir andando**: moverse corta el final del golpe y no antes del impacto.
- **Giro**: el cuerpo gira deprisa hacia el enemigo sin patinar, y el golpe conecta igual que antes.
- **Cámara**: la sacudida va en la dirección del golpe y no marea. La cámara lenta al romper no sale con más enemigos peleando,
  salvo élites y jefe.
- **Sonido**: tela, pelo, metal, caparazón y madera se distinguen y no tapan el golpe.
- **Sin regresiones**: jefe, mazmorra, muñecos, parry, esquive perfecto, y FPS contra seis enemigos (referencia: 79).

## 4. Grabar el después

Las mismas escenas A–H. Dejar los vídeos en `videos_combate/pulido_antes` y `videos_combate/pulido_despues` con el mismo nombre, y
comparar por escena: qué ha mejorado, qué sigue igual y qué ha empeorado.
