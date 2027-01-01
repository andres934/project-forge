# Plan de trabajo del MVP1 (resumen para cualquier sesión)

El plan completo y el diseño viven fuera del repositorio (GDD maestro y documento «Plan de desarrollo del MVP1»).
Este resumen basta para saber qué toca.

## Reparto del trabajo

- **Sesión en la nube**: diseña y escribe el código C++, los scripts de Python del editor y las pruebas del núcleo, y sube a `main`.
- **Sesión en el PC de Paola** (Remote Control): solo hace lo que necesita Unreal o Windows: `git pull`, `.\Tools\Build.ps1`,
  ejecutar scripts del editor, importar assets del motor y corregir errores de compilación de MSVC.
  No empieza hitos por su cuenta: espera un encargo concreto.
  Con el editor abierto puede usar el servidor MCP de Unreal (`unreal-mcp`, ver `.mcp.json`) para inspeccionar el mapa,
  leer el registro, hacer capturas y lanzar tests de automatización dentro del editor.
- **Paola**: prueba, decide el diseño y da el visto bueno a cada hito.

## Hitos

**Alcance del primer MVP (Paola, 21 dic):** solo la zona de pruebas, con sus enemigos alrededor y acceso a mazmorras;
la región completa (hito 12) queda fuera. Paola no prueba cada hito al momento: se sigue desarrollando y ella
testea progresivamente.

Los hitos 2 a 14 se construyen en la **zona de pruebas del núcleo** (unos 400 × 400 m en gris: pueblo mínimo, campo de
entrenamiento, bosquecillo, montaña baja, montaña alta, pradera de enemigos y grieta de la mazmorra) con un panel de pruebas.

| Hito | Contenido | Estado |
|---|---|---|
| 0 | Proyecto, repositorio, compilación en Windows, mapa gris | Hecho |
| 1 | Núcleo de reglas (XP, curvas, atributos) y simulador de ritmo | Hecho |
| 2 | Zona de pruebas en gris; personaje: cámara 3.ª persona, correr, sprint, salto, esquiva, escalada, estamina, fijado de objetivo | Hecho (aprobado por Paola el 16 dic) |
| 3 | Golpear: guanteletes, combo, cargado, impacto, ruptura, remate, números de daño, métricas; panel de pruebas | Hecho (aprobado por Paola el 16 dic; combo ×1,4, ruptura 200, ventana 2 s) |
| 4 | Defenderse: bloqueo, bloqueo perfecto, parry, imparables; muñecos que atacan con aviso (patrón N/R/I) | Hecho (aprobado por Paola el 16 dic; bloqueo perfecto 0,15 s, esquiva perfecta 0,10 s; contraataque de guanteletes = dash + uppercut) |
| 5 | Primer combate real: duelista y 4 saqueadores rasos con IA (fichas de ataque, persecución), muerte con bolsa recuperable, mazmorra de prueba (3 intentos, botón de salida) | Hecho (aprobado por Paola el 16 dic; daño: raso 29 = 4 golpes, duelista 56/38 = 2 golpes; 2 fichas de ataque) |
| 6 | Espada modular y habilidades | Hecho (aprobado por Paola el 17 dic; espada hoja + empuñadura, catálogo de 1.6.1, 4 ranuras, puntos, pasivas, ímpetu y definitiva; alcance de espada ~1,7× los puños y el golpe se planta a la distancia del arma) |
| 6b | Zona de pruebas vestida y animaciones conectadas: casas medievales por tipo, bosques densos transitables, montañas de roca, tierra en el pueblo y césped, zona de 8 × 8 casillas (356 m), hitboxes por arma, dash a 0,28 s, decorado instanciado | Hecho (aprobado por Paola el 18 dic; FPS estables con mallas fijas instanciadas; animaciones de Kwang descartadas) |
| 6c | Estilo del golpeador «Flujo Roto» (Akaza + Suiryu): 14 habilidades de guanteletes con animaciones propias, Ráfaga de mantener (estamina progresiva, soltar la corta, −30 % daño, inamovible, remate a los 4 s), combo básico Aguja de brújula (jab, directo al cuerpo, gancho, directo diagonal; sin patadas) con juego de pies y movimiento raíz | Hecho (aprobado por Paola el 20 dic; hitbox de puño 23 cm; los pasos se paran a la distancia del arma) |
| 6d | Reglas del Flujo Roto: Flujo (0–3 por golpes seguidos), aviso de Lectura (ataque enemigo → contraataque leído) y Onda (golpes fuertes con onda corta en flujo 2–3; Plantar gasta el flujo). Perfil: https://claude.ai/artifact/9EszHJesxQRDMyhpoScRvK | Pendiente (Paola, 20 dic: en un hito posterior) |
| 6e | Ajustes del mundo de la zona de pruebas: 7 × 7 casillas (312 m), fresnos europeos nuevos, bosques en arboledas con senderos entre medias, cerco de acantilados con montañas de roca detrás (con muro invisible), nubes sencillas y niebla suave | Hecho (aprobado por Paola el 20 dic; cerco de acantilados con montañas de roca, árboles con pose calculada al empezar) |
| 6f | Puerta genérica con E en la entrada de la grieta de anomalía: forge::Door (abrir, cerrar, darse la vuelta a mitad, cierre automático opcional), base AForgeInteractable para todo lo que se use con E, aviso en el HUD, muro en tres piezas con hueco | Hecho (aprobado por Paola el 21 dic; queda como acceso provisional: lo que quiere a futuro es una forma de entrar a las mazmorras, no una puerta en sí; 250 cm, 0,8 s, 100°) |
| 6h | Combate con sensación de anime (golpeador): combo Relámpago de 5 golpes encadenados, remate propio, cámara, cámara lenta, fotograma de impacto, siluetas, esquive a ras de suelo y contraataques propios | Hecho (aprobado por Paola el 25 dic; remate mínimo ×1,25, siempre el golpe más fuerte; combo desde 2,4 m; esquive perfecto al 30 % de velocidad durante 0,5 s) |
| 6g | Efectos y sonidos del golpeador: impactos por niveles (ligero, medio, pesado, remate) con crítico, ruptura y contraataque, estelas, carga, habilidades, defensa, golpes recibidos, enemigos y jefe, pasos según el suelo, empujón de cámara; 38 efectos y 110 sonidos propios, sin nada de terceros | Hecho (aprobado por Paola el 22 dic; elecciones y cifras provisionales): compilado y comprobado en el editor; 114,6 FPS en el pueblo, 103,4 en combate (108,4 sin efectos) y 104,5 con el jefe. Las losas de piedra ya suenan a piedra y el remate de la Ráfaga acierta de 1,1 a 2,5 m (22 dic). Pendiente: la opinión de Paola sobre los sonidos |
| 7 | Progresión por uso en juego, guardado, builds para balance: autoguardado continuo (Saved/Partidas, 3 copias rotativas, formato con versión y migración, se guarda la XP), avisos de subida de nivel, ranuras (ForgeRanura) y builds simuladas (ForgeBuild) en la ranura Pruebas. Interfaz básica en Slate: menú lateral con Tab (Inventario, Progreso, Habilidades) sin pausa, K con armas, afinidad y descripciones, barra 1–4 con arrastre | Hecho (aprobado por Paola el 20 dic; curva con 1,5 % lineal «suave»: nivel 2 ≈ 7–9 min, 5 ≈ 35 min, 10 ≈ 1,7 h, 99 sin cambios; ranuras 86 × 40) |
| 8 | Plantel de enemigos (GDD 5.4): los 8 enemigos (rompemuros, lanzador de jabalinas, jabalí acorazado, lobo de la estepa, ciervo y larva de anomalía nuevos), cada tipo en su zona lejos del pueblo donde reaparece (AForgeEnemyCamp + forge::SpawnCamp; larvas en oleadas junto a la grieta), élites con rasgos (5.3), iconos de dificultad (5.2), un enemigo fuera de rango, botín según el equipo que llevan (3.8), animaciones de ataque propias (enemy_anims.py) y criaturas grises con animación procedural | Hecho (compilado y comprobado en el editor; Paola pidió subirlo a main el 21 dic sin probarlo aún; cifras y posiciones provisionales) |
| 9 | Recolección (GDD 1.2.3 y 4.3): tala y minería con E, golpes automáticos con golpe preciso opcional (clic), pico y hacha de bronce con desgaste y rotura (el acero, por consola hasta el hito 10), requisitos de nivel y herramienta, hallazgos raros, hitos por cantidad, árboles que caen (dañan a los enemigos) y se procesan, reaparición fuera de vista; 13 vetas al pie de las montañas y todos los pinos y robles; animaciones propias (gather_anims.py) | Hecho (compilado y comprobado en el editor: 80 pinos, 33 robles, 110–119 FPS, aprobado por Paola el 21 dic sin probarlo aún; cifras provisionales). Comprobado en juego el 22 dic: reaparición (unos 5 min), rotura, daño del árbol a enemigos y que un ataque corte la recolección |
| 10 | Fabricación (GDD 1.2.4 y 4.1): horno, yunque y banco de carpintero en el pueblo con E; 27 recetas de bronce y acero (lingotes, tablones, herramientas, guanteletes, armadura, hojas y empuñaduras), rareza según la maestría, propiedades ocultas que se revelan con el uso, suplementos, golpe preciso opcional al forjar, equipo en el menú lateral (pestañas Equipo y Estación), encargo guiado del herrero hasta la primera espada, guardado en formato 2 con migración y animaciones propias (craft_anims.py) | Hecho (aprobado por Paola el 21 dic; compilado y comprobado en el editor: encargo completo por consola, 111–116 FPS en el pueblo; cifras provisionales). Comprobado en juego el 22 dic: suplementos (hueso y resina; falta la esquirla de cuarzo). Un recorrido automático hasta la primera espada tarda 2 min 21 s, sin menús ni enemigos, frente a los 10–15 min buscados: por decidir. Con el teclado solo se abre y se cierra la estación; elegir y fabricar es con el ratón |
| 10b | Primera arma a elegir en el encargo del herrero (guanteletes de una pieza o espada) y guantelete «Articulado» visible en las manos, en bronce y acero: modelo propio hecho por código a la medida del esqueleto (forge/GauntletModel.h, se dibuja con forge_gauntlet) | Hecho (aprobado por Paola el 22 dic; compilado y comprobado en el editor: modelo ajustado a la malla del maniquí, encargo completo con guanteletes y cambio de arma a medias, unos 109 FPS en el pueblo con ellos y 112 sin ellos; el encargo con la espada no se ha recorrido entero dentro del juego: reservado por Paola para cuando se implemente y refine la espada) |
| 11 | Inventario y comercio (GDD 3.2, 3.4, 3.8 y bloque 9): 40 espacios con pilas de 999 y almacén sin límite en el pueblo, monedas, comerciante (compra al 50 % del valor y vende lo básico con existencias que se reponen), equipo de verdad en el botín de los enemigos, 3 conjuntos guardados que se cambian con X, poción de curación con Z (animación propia, item_anims.py), planos comprables y guardado en formato 3 con migración. La prima por escasez queda para MVP1.5 | Hecho (aprobado por Paola el 22 dic; compilado y comprobado en el editor por consola, 115 FPS en el pueblo; cifras provisionales). Comprobado en juego el 22 dic: teclas E, X, Z y Tab, botín de enemigos y reposición por tiempo. Ampliado y aprobado por Paola el 24 dic: equipar, quitar, tirar, ordenar y filtrar desde el inventario, y 8 accesos directos con pociones y alimentos |
| 11b | Vecinos del pueblo (Paola, 23 dic): herrero, comerciante, encargado del almacén, carpintero y vigía con el maniquí del personaje principal, nombre sobre la cabeza, se giran hacia ti y hablan con E según la partida (`forge/Villagers.h`, `AForgeVillager`, `Tools/Editor/place_villagers.py`) | Hecho (aprobado por Paola el 23 dic) |
| 11c | Edificios del pueblo con geometría propia en estilo pictórico (Paola, 23 dic: sin huecos): cuatro casas, forja con hogar y yunque, carpintería, puesto y almacén. Se generan en `Content/Local/Pueblo`, que no se sube: en un PC nuevo, ejecutar `Tools/Editor/rebuild_village.py` (formas en `village_geometry.py`, diseño en `zone_buildings.py`) | Hecho (aprobado por Paola el 23 dic) |
| 11d | Ajustes gráficos y pausa (Paola, 25 dic): Esc para el juego y abre un menú con Continuar, Ajustes gráficos y Salir; once elementos que se activan por separado (Lumen, sombras suaves, niebla volumétrica en la mazmorra, ruido, paso de luz, relieve, oclusión, rugosidad, resplandor, contorno y tono ACES) y calidades baja, media y alta que apagan primero lo que más consume. Reglas en `forge/Graphics.h`; `create_graphics_assets.py` rehace los materiales (una vez en cada PC, después de create_painterly_zone.py y rebuild_village.py); medida con `-ForgeMedir=antes` o `todo` (`ForgeGraphicsBench.h`) | Hecho (aprobado por Paola el 25 dic; FPS medios a 1440p: antes 101, Alta 97, Media 134, Baja 144). Queda: mazmorra en Alta aún violeta; paso de luz y oclusión casi no se notan. PROVISIONAL (elecciones de Claude): Lumen como undécimo elemento, la calidad también cambia el detalle general del motor y todas las intensidades de DefaultGame.ini |
| 11d | Vida del pueblo (Paola, 23 dic: «implementa todo menos gente paseando»): plaza con pozo y árbol, calles de tierra y losas, arco con el nombre (Fraguavieja), valla y murete, torre de guardia, taberna, capilla con campana, un patio distinto por casa, postes con flechas y carteles en lugar de los rótulos flotantes, humo, banderines, gallinas, gato, pájaros y sonidos; el herrero y el carpintero trabajan cuando no hay nadie cerca (`forge/Village.h`). Posiciones en `Tools/Editor/village_plan.py` (se ejecuta suelto y comprueba que nada estorba), formas en `village_props.py`, colocación en `village_life.py`. PROVISIONAL: posiciones, volúmenes, ritmos de trabajo, puestos del herrero y del carpintero (72 y 85 cm) y umbral de sombras diminutas (`Config/DefaultScalability.ini`). Herramientas de oficio en `craft_tools.py` y sus gestos en `craft_anims.py` (los usa también el jugador al fabricar). Pendiente para más adelante: vecinos nuevos paseando; tablón y taberna solo decoran | Hecho (aprobado por Paola el 23 dic) |
| 13 | Mazmorra procedural (GDD 2.6, 2.8 y bloque 7): la grieta de anomalía es el acceso (E) y detrás hay una mazmorra distinta cada vez, hecha con generador y piezas propias: 6–10 salas, sellos que se abren al limpiar cada sala, encuentros por plantilla, élite, tesoro, descanso, trampas de púas, puerta del jefe, cofre final con probabilidades, plano junto al botón de salida, 3 intentos y guardado en formato 4 con la semilla | Hecho (aprobado por Paola el 22 dic; cifras provisionales; compilado y comprobado en el editor: entrada, sellos, trampas, tres muertes, guardado dentro y salida; unos 114 FPS). Comprobado en juego el 22 dic: salir manteniendo G y cofres. Sin valorar: duración real |
| 14 | Jefe de la mazmorra (GDD 2.7 y 5.5): bestia de la anomalía de tres fases (Acecho, Grieta, Desgarro) con cuerpo y animaciones propias hechas por código, embestida que la deja clavada, onda que se salta, larvas con núcleo expuesto, salto con grietas, barra grande con icono y marcas de fase, y núcleo de anomalía garantizado | Hecho (aprobado por Paola el 22 dic por tarjeta; cifras provisionales; compilado y comprobado en el editor: ataques, fases, muerte, victoria, cofre y salida; unos 107 FPS). Sin valorar: duración y dificultad jugando |
| 12 | Región completa (después del 14) | |
| 15–16 | Arte, animación, sonido y balance final | |

## Assets del motor

Los assets de Epic (maniquí, animaciones de plantilla) **no se suben** al repositorio, que es público.
Se copian desde la instalación de Unreal con `.\Tools\ImportEngineContent.ps1`.

Aspecto provisional de la zona de pruebas (17 dic, antes del arte del hito 15): Megascans y Megaplants de Fab
(gratis), añadidos desde la cuenta de Paola y **sin subir** al repositorio (ver `.gitignore`). Las rutas se apuntan en
`Tools/Editor/zone_assets.py` (`list_zone_assets.py` lista lo importado) y `create_test_zone.py` los usa si existen;
si no, deja las formas grises. Los enemigos usan el maniquí teñido con su color, con los mismos colores de aviso.
El mapa vestido con esos modelos **no se sube** (`Content/Maps/ZonaPruebas.umap` del repo sigue gris): al regenerarlo
en el PC de Paola queda como cambio local.

Estilo visual «estilizado pictórico» (APROBADO por Paola el 23 dic, GDD V2): punto intermedio, ni foto ni anime. Lo pone
`Tools/Editor/create_painterly_zone.py` sobre ZonaPruebas, después de `create_test_zone.py` y en lugar de
`set_zone_light.py`. Cada PC genera sus materiales en `Content/Local`. El mapa con el
estilo está aprobado por Paola para main (23 dic). PROVISIONAL (Claude): paletas, cifras de `ESTILO` y hierba en toda la zona.

## Pendientes de la recolección (hito 9)

- El herrero solo regala la herramienta de bronce si no te queda ninguna y no puedes pagarla (hito 11, PROVISIONAL).
- El estado de vetas y árboles no se guarda: al cargar la partida están todos enteros.
- Los fresnos no se talan (PROVISIONAL): el catálogo solo tiene pino y roble.

## Combate con sensación de anime (hito 6h)

Paola, 24 dic: que el combate se sienta como el de un anime, épico y que haga sentir poder; referencias Demon Slayer, Solo
Leveling y Jujutsu Kaisen. El golpeador sienta las bases de los demás estilos. Es la sensación del combate: el aspecto sigue
siendo el pictórico aprobado, y animaciones, nombres y efectos son propios. Muestra: el combo Relámpago y el remate.

Bases, para repetir con cada estilo (reglas en `forge/Drama.h`, animaciones en `Tools/Editor/combo_chains.py` y `anime_anims.py`):

- **Carga, quietud, latigazo, pose.** El golpe dura lo mismo; cambia el reparto. Se llega a una pose muy marcada en 3–5
  fotogramas, se aguanta, se cruza al impacto en 2–3 y la pose del impacto se sostiene hasta el golpe siguiente.
- **Encadenar.** El combo es un solo movimiento: el final de cada golpe es la carga del siguiente. Volver a la guardia entre
  golpe y golpe era lo que cortaba el combo anterior. Cada golpe dice cuándo puede salir el otro (`AttackAction::chain`).
- **Combo Relámpago** (elegido por Paola el 24 dic entre tres maquetas): tres puños seguidos a unos 0,12 s, gancho al costado,
  silencio de medio segundo en el que salta 45 cm atrás, y un directo que cruza hasta el enemigo. Dorado, con rayos y dos
  sonidos propios. Por segundo pega como el combo anterior, con más peso en el último golpe.
  Con clics lentos la pose de cada golpe espera al siguiente (`settle`) y cada golpe cruza hasta 130 cm para llegar al enemigo
  (`comboDash`); más lejos solo da su paso, y nunca se sale de un borde (Paola, 25 dic: corregir ambas cosas).
- **Guardados para el futuro** (Paola, 24 dic): los combos Marea y Eco, en `combo_chains.py`. Idea: que el combo básico cambie
  según el tipo de guantelete. Sin construir.
- **Contraste.** Los primeros golpes apenas paran el tiempo. Lo grande se guarda para el último, romper la guardia y rematar.
- **Romper la guardia** es un «ahora»: cámara lenta corta y la cámara se acerca.
- **Remate propio** con el golpe ligero a un enemigo roto: se planta, un instante de calma y sale. Siempre es el golpe más fuerte
  (Paola, 25 dic): pega como el que tocaba, pero nunca menos que `finisherDamage` (1,25; antes un remate con el primer puño hacía
  menos que un contraataque). Preparación de 0,24 s. Pausa de 0,24 s, fotograma de impacto de
  0,085 s (dos dibujos), cámara lenta y el enemigo sale despedido (los jefes no).
  Recién roto, el enemigo recula casi un metro: el remate da el paso al principio, se queda clavado cargando y cruza lo que falte en el latigazo. Los
  efectos se libran en parte de la cámara lenta (`SlowMotionEscape`) para que se vea al enemigo salir despedido.
- **Siluetas** del cuerpo en el latigazo.
- **Esquive a ras de suelo** (elegido por Paola el 25 dic entre cuatro maquetas, por ser genérico: vale para cualquier arma y no
  va ligado a un elemento). El cuerpo se desliza por debajo del golpe y abre un surco de aire y briznas (polvo fuera de la
  hierba). Distancia, duración, invulnerabilidad y estamina no cambian con él; un clic durante el esquive sale al llegar.
  Con un enemigo fijado (`forge/Dodge.h`): de lado lo rodea sin dejar de mirarlo y acaba a distancia de golpe (`SlideNearEnd`,
  230 cm; hasta `SlideOrbitDegrees`, 100°); hacia él lo cruza rozándolo y acaba detrás, vuelto hacia él; hacia atrás se aleja
  toda la distancia. En el **esquive perfecto** el mundo pierde el color y va al 30 % durante medio segundo, y solo el jugador
  conserva su color y casi su velocidad (`dodgeStaging`, `DramaGray`). En cuesta, el cuerpo entero se tumba con el suelo
  (`leanOnGround`), para que ni la mano ni el pie se hundan. Animaciones en `slide_anims.py`. Cifras PROVISIONALES.
- **Contraataques** (Paola, 25 dic: alinearlos con el combate nuevo). El parry y el esquive perfecto comparten lenguaje: el mundo
  se queda sin color y frenado, y el color vuelve de golpe cuando llega el puño (`parryStaging`, `counterHold`, `Beat::Counter`).
  El golpe sale de la pose de la defensa, sin volver a la guardia (`counter_anims.py`, `forge::answerAction`):
  tras el **esquive perfecto**, un gancho que cruza rozando el suelo (hasta 7 m) y sube entero, y levanta un poco al enemigo; tras el **parry**, que
  ahora tiene gesto propio, un directo al estómago por debajo del brazo desviado, que lo empuja. Aire blanco verdoso, sin elemento.
  Los dos hacen lo mismo: el daño del contraataque de siempre (antes, tras un parry salía el primer puño del combo, con el
  55 %). A los enemigos bajos (lobo, larva, jabalí) les entra el directo también tras el esquive: el gancho les
  pasa por encima. Si el parry rompe al enemigo, sale el remate. Con espada y con `ForgeAnime 0`, los contraataques de antes. PROVISIONAL.
- Con varios enemigos delante, el golpe elige antes al que está roto, y el Puño plantado sigue al recién roto que recula.
- `ForgeAnime 0|1` compara con el combate de antes (combo Aguja de brújula); `ForgeRomper` rompe la guardia del enemigo de delante. Cifras PROVISIONALES.

## Pulido del combate (1 ene 2027, en pruebas)

Paola: pulir el combate actual, no hacer otro. Las cifras de daño, vida, estamina, enfriamiento y alcance no cambian. Escrito y con
las reglas probadas en el núcleo; **sin compilar en Unreal ni ver en el juego todavía**. Las cifras nuevas son PROVISIONALES.

- **Quién remata** (Paola, 1 ene): solo la continuación del combo básico. Una habilidad sobre un enemigo roto lo saca del
  aturdimiento sin el daño extra (`HitContext::canFinish`). Provisional: el golpe cargado y el contraataque sí rematan, y la
  habilidad que rompe no gasta su propia ruptura con los golpes siguientes (`ownBreak`).
- **1. El cuerpo encaja.** Dieciséis reacciones (cuatro lados, dos fuerzas, dos pesos), aturdido, volar, levantarse y morir en
  `enemy_anims.py`. Empiezan ya golpeadas: la micro-pausa congela justo esa postura, y el cuerpo vibra (`hitShudder`). Preparando
  un golpe no se interrumpen. Lobo, jabalí, ciervo y larva lo hacen con su propio modelo (`hurt`, `dazed`).
- **2. Escala de fuerza.** Entre los golpes fuertes, la pausa y la cámara crecen con el impacto, siempre por debajo del remate. Los
  cierres (remate de la Ráfaga, final de la definitiva, carga completa) tienen su instante de cámara lenta; matar también se nota.
- **3. Peso.** `BodyWeight` por enemigo decide cuánto lo mueven los empujones (`weightResponse`): el rompemuros casi no se mueve y a
  la larva la barres. Un ataque imparable en marcha no se corta. Romper a un enemigo corriente en grupo ya no frena el mundo.
- **4. Controles.** El golpe sale al pulsar; si se mantiene, espera preparado hasta saber si es cargado (`bAttackOnPress`). Lo pulsado
  al esquivar, parar o tambalearse se recuerda 0,35 s (`InputBufferSeconds`). Andar corta el final de la recuperación. El giro
  hacia el enemigo se ve en vez de saltar.
- **5. Cámara.** La sacudida sigue la dirección del golpe y se apaga como un balanceo (`CameraShake`), en vez de saltar al azar.
- **6. Habilidades** con la base anime (carga, quietud, latigazo, pose): remate de la Ráfaga, Doble palma, Embestida, Hacha
  invertida, Mil direcciones, Remate marcial y Rueda de torsión. Duración e instante del contacto, iguales.
- **7. Material.** Tela, pelo, placa, quitina y madera: una capa de sonido y unos trozos encima del golpe de siempre.

Cada PC vuelve a ejecutar `create_fist_anims.py` y `create_combat_fx.py`.

## Elecciones provisionales de los efectos y sonidos (hito 6g)

Referencia de Paola (22 dic): la sensación de Lost Ark. Solo la sensación: efectos, sonidos y nombres son nuestros.

- **Colores por contexto:** lo tuyo es turquesa y blanco (el combo Relámpago, dorado con rayos); crítico, remate y bloqueo perfecto, dorado; lo que te daña, carmesí;
  la ruptura, cristal azul; la esquiva perfecta, verde; la anomalía, morado.
- **Cuatro niveles de golpe** según el impacto de la acción: ligero, medio (desde 18), pesado (desde 38) y remate. El remate
  dorado se reserva a los enemigos rotos para que siga siendo especial.
- **Los golpes seguidos suben de tono** (3,5 % por golpe, hasta 28 %) si no pasan más de 1,3 s sin acertar.
- **Cámara:** empujón hacia donde va el golpe (2,5–18 cm) y cierre breve del campo de visión (hasta 5°), además de la
  sacudida y la micro-pausa que ya estaban aprobadas. Al encajar un golpe fuerte hay 0,05 s de micro-pausa.
- **Los imparables avisan** con un destello rojo y un sonido que siempre es el mismo.
- **Golpes a enemigos bajos** (Paola, 23 dic; `forge/LowReach.h`): contra larvas, lobos y jabalíes el cuerpo se agacha, se
  inclina y el puño baja hasta ellos; el hitbox va con el puño y no cambia de tamaño. Vale para el combo, el golpe cargado, el
  contraataque y la Ráfaga con su remate. La cadera avanza y nunca baja de 56 cm, y el puño llega tan lejos como en el golpe
  normal. Alturas, grados y tiempos: PROVISIONAL.
  Cada uno pide su postura (Paola, 23 dic, tras ver capturas): el brazo baja primero y el cuerpo solo pone lo que falte, así
  que contra un lobo te inclinas poco y contra una larva, del todo. A los animales largos se les golpea en la cabeza desde
  fuera de su cuerpo (`LongBody`): te plantas más lejos por el morro que por el costado, das un paso atrás si te lo han
  metido encima y su zona de golpe va de la grupa al morro.
  El jabalí que te alcanza al embestir se frena en el morro (`ChargeStopGap`) en vez de acabar con la cabeza dentro de ti; si
  te apartas, pasa de largo. Comprobado en el juego el 23 dic.
- **Pies en el suelo** (Paola, 23 dic): la inclinación del pie iba con el signo al revés en `forge_pose.py` y en todas las
  animaciones propias se levantaba la punta en vez del talón. Corregido ahí: hay que volver a generar las animaciones con
  `create_fist_anims.py`. El cuerpo baja además los 2 cm que Unreal deja entre la cápsula y el suelo.
  Un pie a menos de 2,5 cm del suelo ya lo pisa (`SOLE_SNAP`). Mientras
  el jugador pisa (golpes, andar, bloqueo, esquivas y habilidades), la suela sigue el suelo medido bajo cada pie, la pierna se
  adapta y la cadera baja solo lo justo para que lleguen los dos; los dedos se doblan para que la puntera no se hunda. Un solo
  ajuste para todo: el de Epic queda apagado en el jugador y en los enemigos con cuerpo de persona (`forge/GroundFeet.h`; cifras `Foot…` en `DefaultGame.ini`).
- **Pelear cuesta abajo** (Paola, 23 dic): la distancia de golpe se mide por el suelo y no en horizontal, cada golpe baja lo que
  baja el enemigo y contra los bajos el cuerpo se dobla más que en llano. Lo que aún le falte al puño lo pone el hitbox, que solo
  ahí llega hasta 25 cm por debajo de él (`LowReachSlack`). Contra los bajos además te plantas más cerca (hasta 20 cm; los pasos se
  alargan y la Ráfaga se desliza antes del primer puño). Cifras `LowReachDown…`, `LowReachStepStretch` y `ChannelStepMax`: PROVISIONAL.
- **Pelear cuesta arriba** (23 dic): a un enemigo bajo que está más alto que tú se le apunta a su altura, subiendo el brazo hasta
  60 cm (`LowReachUpMax`); a los lanzados al aire se les da como siempre.
- **Animales y larvas inclinados con el suelo** (23 dic): cuerpo, zona de golpe y altura del morro giran con la cuesta
  (`forge::tiltedBody`, `SlopeTiltRate`); antes iban horizontales, con patas en el aire. Las patas no se adaptan una a una.
- **Cada enemigo suena a lo que es** (Paola, 23 dic; `forge/EnemySounds.h`): voces propias de lobo, jabalí, ciervo y larva según
  lo que hacen (reposo, alerta, amenaza, ataque, furia y carga, dolor, muerte), pasos por pata sacados de la misma animación que
  se ve, y un golpe recibido distinto por arma o boca. La bestia gruñe antes de embestir y pisa con sus cuatro zarpas. Los
  saqueadores no tienen voz. Cada cuánto hablan, qué volumen y hasta dónde llegan: PROVISIONAL.
- **La espada no se toca:** sus golpes siguen sin efectos ni sonidos; la defensa y los pasos sí valen para las dos armas.
- Todo se ajusta en `Config/DefaultGame.ini`, sección `ForgeFeel`. Se generan con `Tools/Arte/make_fx_textures.py` y
  `Tools/Audio/make_sounds.py`, y cada PC los importa con `Tools/Editor/create_combat_fx.py`.
- Arreglo de paso: en los golpes a varios enemigos a la vez, solo el último salía de la micro-pausa; los demás se quedaban
  congelados.

## Elecciones provisionales de la fabricación (hito 10)

- La hoja de bronce y la empuñadura de pino de una mano se hacen a nivel 1 (el GDD decía 5 y 3): si no, harían falta
  unos 100 lingotes antes de la primera espada del encargo.
- Receta añadida «Refundir bronce»: 3 Restos de bronce → 1 lingote, para dar uso al botín de los saqueadores.
- Un personaje nuevo empieza sin espada; las partidas anteriores conservan la suya como piezas comunes.
- Lo fabricado va directo al almacén del pueblo; el equipo solo se cambia fuera de combate; las herramientas no tienen rareza.
- Las propiedades ocultas se revelan tras 30 s de combate con la pieza, o gratis hablando con el herrero.
- La habilidad propia de los Únicos está pendiente. Los planos especiales solo se obtienen por consola (`ForgePlano`)
  hasta la mazmorra y el jefe; los tres planos básicos los vende el comerciante. No hay propiedad de penetración.
- Lobos y jabalíes sueltan Hueso.

- **Primera arma (10b):** se puede cambiar hasta tener hecha la elegida, sin repetir los lingotes de regalo; los guanteletes
  de inicio no cuentan; los de bronce bajan de Herrería 3 a 1. Las partidas con el encargo a medias siguen con la espada.
- **Guantelete «Articulado» (10b):** solo se ve con los guanteletes en uso; los de inicio y los fabricados de bronce se ven igual.
  El metal lo crea `Tools/Editor/create_gear_assets.py` (cada PC). El «Conductor» queda para niveles más altos (Paola, 22 dic).

## Equipo base de bronce (aprobado por Paola el 24 dic, con los tres pesos y la guardia ajustada al casco)

- Cinco piezas de armadura (Paola, 23 dic): cabeza, hombros, torso, brazos y piernas. El arma va aparte. Las disciplinas no
  cambian: el equipo suma a las mismas estadísticas que ellas, y el menú enseña qué viene de cada lado.
- PROVISIONAL (Claude): brazos cubre del codo hacia arriba y el principio del antebrazo; manos y muñecas son del guantelete.
  Las grebas incluyen el calzado, así que no hay ranura de pies.
- PROVISIONAL (Claude), cifras en `forge/Gear.h`: yelmo 6 de defensa y 5 de aguante; hombreras 5 y 5 % de impacto; coraza 12 y
  20 de vida; brazales 4 y 4 % de bloqueo; grebas 8 y 10 de estamina. El conjunto conserva los 35 de defensa y 12 de peso
  que tenía con tres piezas. La calidad mueve estas cifras un ±8 % y el tope por propiedad no las cuenta.
- Recetas: brazales 2 lingotes (Herrería 5), yelmo 3 (8), grebas 4 (10), hombreras 3 (12), coraza 6 (14): 18 en total.
- El acero tiene las mismas cinco piezas (56 de defensa, 15 de peso) y comparte forma con el bronce.
- Aspecto en `forge/ArmourModel.h`, vista previa con `forge_armour`, colgado por `FForgeArmourVisual`. Usa M_Metal y M_Ropa.
- Tres pesos (Paola, 24 dic): lo de arriba es la mediana. Eligió la ligera «1. Más cuero» (mezcla de luchador y explorador, para
  que la ropa no apunte a un estilo) y la pesada «D. Baluarte» (placas completas). La esquiva sale del peso sumado, así que las
  piezas se mezclan. `ArmourStyle` solo decide el aspecto.
- PROVISIONAL (Claude), ligera: 18 de defensa, 5 de peso, 18 de estamina y 3 de recuperación. Pide cuero curtido (lo vende el
  comerciante a 14, 15 por reposición) y algo de bronce, Herrería 2 a 6 en el yunque, hasta que llegue la artesanía (MVP1.1).
- PROVISIONAL (Claude), pesada: 50 de defensa, 18 de peso, 50 de vida, 14 de aguante y 6 % de bloqueo. 28 lingotes, Herrería 10 a 18.
- Solo hay ligera y pesada de bronce. Por decidir: la mediana de acero pesa 15 y con guanteletes ya es clase pesada (propuesta: 12).
  El botín «Armadura pesada de bronce» sigue dando piezas medianas.
- Guardia (Paola, 24 dic): al bloquear, los brazos se apartan de lo que ocupe el casco; sin casco, de la cabeza. El volumen se
  mide de la malla de cada pieza (`forge/GuardFit.h`), así que un casco nuevo no necesita nada más. No es colisión física.
  La X de Cuerpo endurecido va en espejo (Paola, 24 dic): codos a la misma altura y un brazo por delante del otro sin tocarse, con los pulgares recogidos para que no lleguen al casco.
- Pruebas: `ForgeArmadura cuero | bronce | placas | acero | nada` (pasa a la ranura «Pruebas»).

## Aspecto de los enemigos (23 dic, en curso)

- Estilo «Expoliadores» elegido por Paola (GDD 5.4). La banda entera en código: raso, lanzador, duelista, rompemuros y Caudillo
  (`forge/EnemyOutfit.h`, vista previa con `forge_outfit`), colgados de los huesos del maniquí por `FForgeOutfitVisual`. No
  cambia el combate ni la colisión. La jabalina en vuelo lleva el mismo modelo.
- Cada PC crea los materiales con `Tools/Editor/create_enemy_assets.py`. Si faltan, el enemigo se ve como antes.
- PROVISIONAL (Claude): el detalle y los colores de cada uno, cuánto se tiñe la ropa al avisar, y que el estandarte sustituya al
  cono dorado solo en el Caudillo (los demás élites lo conservan).
- Criaturas (`forge/CreatureModel.h`, vista previa con `forge_creature`): lobo de crin negra y antifaz, jabalí con corteza y
  musgo, ciervo de astas con brotes y larva como cría de la bestia. Las mueve `forge::creaturePose` y las coloca
  `FForgeCreatureVisual`; sin M_Ropa quedan las formas grises. Combate, colisión y medidas de siempre. PROVISIONAL.
- Los enemigos con arma usan `ABP_Forge` para cerrar la mano derecha (`UForgeAnimInstance::SetGrip`).
- Rótulos de las zonas girados hacia el pueblo: `Tools/Editor/face_zone_signs.py`, una vez por mapa.
- Luz: el sol de la zona baja de 10 a 3 lux (`Tools/Editor/set_zone_light.py`) y el aviso normal pasa a un naranja de verdad.
- Al morir y caer, cualquier enemigo (también criaturas y jefe) se deshace en ceniza con el viento, como pidió Paola el 23 dic
  (`FForgeAsh`, material `M_Ceniza`, del mismo script). PROVISIONAL: espera de 1,3 s, 2,8 s en deshacerse, dirección del viento.

## Elecciones provisionales del inventario y el comercio (hito 11)

- Los materiales pasan solos al almacén al llegar al pueblo y se fabrica y se vende desde allí. El equipo y los
  suministros se mueven a mano. Lo que llevas puesto, las herramientas y las monedas no ocupan espacio.
- Si no cabe, el material se queda en el suelo; el equipo y los suministros van al almacén.
- Al morir no se pierden monedas, equipo ni suministros; solo los materiales de la salida, como hasta ahora.
- El comerciante repone cada hora jugada (el «día de juego» hasta que haya día y noche). No compra herramientas, ni lo
  puesto, ni lo que usa un conjunto. Vender una pieza pide un segundo clic.
- Precios: pico y hacha 40, poción 25 (5), carbón 12 (10), lingote de bronce 30 (10), planos 60, 60 y 120 (1 de cada).
  Un test vigila que comprar materiales para fabricar y vender nunca dé beneficio.
- Planos nuevos: Corte fino de pino (1 tronco, 3 tablones), Carbón vegetal (3 troncos, 1 carbón) y Aleación cuidada de
  bronce (3 lingotes con 1 carbón). Nivel 5.
- Botín de equipo: común 95 %, poco común 4 %, raro 0,8 %, épico 0,19 %, legendario 0,01 %; élites 80/15/4/0,9/0,1.
  Calidad del 5 al 60 %, para que lo fabricado siga siendo mejor. Las espadas dan hoja y empuñadura.
- Con dos o más conjuntos guardados X pasa al siguiente; si no, alterna guanteletes y espada. Tarda 1,2 s y un golpe
  recibido lo corta. Los conjuntos se guardan fuera de combate.
- Accesos directos (Paola, 23 dic): 8, con las teclas 1–8, para habilidades y objetos de recuperación. Los objetos ocupan
  el mismo acceso con las dos armas, y ni cambiar de arma ni de conjunto los mueve. Las habilidades nuevas entran solas
  solo en los cuatro primeros. Se cambian fuera de combate.
- Alimentos (sin fabricar todavía; los vende el comerciante, 10 de cada): Pan de viaje, 30 % de la vida en 15 s, 8 monedas;
  Cecina de ciervo, 60 % de la estamina en 10 s, 10 monedas. 1,5 s en comerlos y 20 s de espera entre alimentos, aparte de
  la espera de la poción. Un alimento nuevo sustituye al anterior: no se acumulan.
- Inventario (23 dic): clic elige, doble clic equipa o toma. Se filtra por tipo y se ordena por tipo, nombre, rareza o
  cantidad. Quitarse una pieza pide sitio libre. Tirar es definitivo, pide un segundo clic y no vale para lo puesto, lo de un
  conjunto ni lo del almacén.
- Poción de curación menor (Z): 35 % de la vida, 0,8 s, 12 s de espera; un golpe la corta sin gastarla. También la
  sueltan a veces saqueadores, lanzadores (5 %) y duelistas (10 %).

## Elecciones provisionales de los vecinos (23 dic)

- Son cinco, el máximo del GDD para el MVP1. Imprescindibles, herrero y comerciante; el encargado del almacén y el carpintero
  dan cara a lo que ya se usaba con E, y el vigía cuenta cómo está la grieta y qué hay en cada zona, girándose hacia ella.
- Comerciante, encargado y carpintero se usan tanto desde el mostrador o el banco como desde donde está cada uno.
- Todos llevan el mismo maniquí y se distinguen por el nombre. Frases, posiciones y distancias: PROVISIONAL.
- No se les puede pegar ni fijar. Sin horario hasta que haya día y noche (GDD 8.2).

## Elecciones provisionales de la mazmorra (hito 13)

- La decoración (columnas, escombros, cristales) la coloca nuestro generador en vez de un grafo PCG: así se prueba con
  miles de semillas y no hay un binario que mantener. PCG puede entrar en el hito 15 para el detalle.
- El guardián provisional de la arena lo sustituye la bestia del hito 14.
- Los pasos de una sala siguen sellados hasta vencer a todos. Al morir, los que quedan vuelven enteros a su puesto y
  los vencidos no regresan; la arena sí se repite entera.
- Una sola mazmorra de nivel 4, siempre en la misma grieta. Vuelve a abrirse a los 10 minutos jugados tras
  completarla y a los 2 si se sale antes o se agotan los intentos, siempre con otro plano.
- Cofre final: materiales siempre; equipo 45 %, arma 20 %, plano 6 % (el núcleo lo suelta el jefe desde el hito 14). Los cofres de tesoro, materiales.
- Trampas de púas en el 35 % de los pasillos: 2,2 s en calma, 0,9 s de aviso y 0,6 s fuera; quitan el 18 % de la vida.
  No se bloquean, se esquivan o se saltan, y no dan experiencia.
- Dentro no se escala: desde lo alto de un muro los enemigos no podrían alcanzarte.
- La duración buscada es de 20 a 30 minutos; las métricas `mazmorra_*` guardan los segundos reales para ajustarla.

## Elecciones provisionales de los arreglos del 22 de diciembre

- El remate de la Ráfaga golpea en un arco de 80° por delante, así que puede dar a varios enemigos juntos; se acerca
  hasta 3 m al que tienes delante y no se gira hacia otro.
- Al morir el jugador, la onda y las grietas del jefe se hunden en 0,25 s.
- El pico tiene tres golpes según la altura de la roca donde cae la punta (`PickTipHeights`): normal, medio y bajo.
- El tocón mide una fracción de la altura del árbol, medida en los modelos del mapa (`PineStumpShare`, `OakStumpShare`).

## Elecciones provisionales del jefe (hito 14)

- Nivel el de la mazmorra más su suplemento, 5200 de vida (3–5 minutos buscados), 420 de ruptura con resistencia 1,5.
  Cambia de fase al 66 % y al 33 % con un rugido durante el que ni daña ni recibe daño.
- Ocupa las dos fichas de ataque; si no las consigue en 2,5 s, ataca igualmente. Clavada o expuesta las suelta, y
  mientras se la castiga pueden atacar las larvas.
- Los zarpazos N y R se bloquean y se desvían; embestida, onda y salto son imparables. Huir corriendo de los zarpazos
  provoca una embestida.
- Invoca 4 larvas (6 vivas como mucho) y enseña el núcleo 3 s: todo golpe en ese rato es crítico. Si no caben más,
  golpea el suelo en su lugar. Sus larvas no sueltan botín y desaparecen con ella.
- Las grietas del salto duran 6 s y quitan el 5 % de la vida cada medio segundo a quien las pisa, sin tambalear.
- No se la puede lanzar al aire ni empujar. Al morir el jugador vuelve entera, dormida en el centro.
- Botín: 1 núcleo de anomalía seguro, 4–6 esquirlas, 30–50 monedas y a veces una poción. El cofre sigue aparte.
- Con espada el personaje se planta más cerca (`SwordAttackSpacing` 0,35): usa las animaciones de puños y desde su
  distancia anterior la hoja no llegaba a la bestia ni a un saqueador. Aun así solo conectan el revés y el tajo
  descendente: los otros dos golpes usan animaciones de la mano izquierda. Revisarlo cuando tenga animaciones propias.
- El cuerpo son formas básicas movidas por nuestra propia animación por código (`forge/BossRig.h`); la malla
  definitiva, los sonidos y la música son del hito 15.

## Decisiones de diseño de Paola para más adelante

- **Árbol de habilidades al estilo de Albion (rediseño del HUD, 17 dic).** Un círculo en el centro con un punto por cada
  tipo de arma alrededor. De cada arma salen sus habilidades según se desbloquean con la afinidad, activas y pasivas
  juntas, y el árbol se ramifica según la empuñadura (una mano o dos manos). Sustituye al menú K provisional del hito 6.
- **Alcance por familia de arma (17 dic).** Los puños son el mínimo; las dagas, algo más (~1,15×); la espada,
  bastante más que puños y dagas (~1,7×). El golpe conecta a la distancia del arma, no del puño.
- **Escalada desactivada (27 dic).** El código se conserva; se reactiva con `bClimbEnabled=True` en `DefaultGame.ini`
  cuando Paola quiera refinarla.
- **Habilidades del hito 6:** se quedan como están por ahora y se refinan sobre ellas.

## Pendientes para el hito 15 (arte y animación)

- Estilo pictórico: roca gris facetada muy de cerca, acantilados en sombra muy oscuros, piezas grises sin pintar (arco de la grieta), vecinos con el maniquí blanco, maniquí blanco del jugador y, sin probar, el sonido de las islas de césped del pueblo.
- Animaciones de espada propias: hoy el combo usa las de puños y solo 2 de sus 4 golpes conectan (el tajo horizontal
  y la estocada mueven la mano izquierda, y la espada va en la derecha).
- Bestia de la anomalía: malla, sonidos, música y partículas definitivos (hoy, formas básicas con animación por código).
- Armaduras de bronce: muslos que atraviesan el faldón trasero al correr, rendijas finas en hombros y codos, pellizco en la nuca
  de la capucha y tela visible en axilas y corvas de las placas.
- Guardia en X: con placas, el puño de delante queda unos 5 cm más bajo que el otro; al entrar y salir, los antebrazos se
  atraviesan unas 3 centésimas de segundo.
- Animación de cansancio (respiración fuerte) al agotar la estamina; ahora hay un jadeo procedural provisional.
- Patada giratoria (4.º golpe del combo de guanteletes): el maniquí de Epic no trae ninguna patada y ahora usa MM_Attack_03. Buscar una animación en Fab o hacerla a medida.
- Animaciones de esquiva por clase de peso (dash, rodada, salto corto) y de escalada; ahora usan la locomoción.
- Animaciones de guardia (bloqueo), parry, tambaleo y guardia rota; ahora el estado solo se ve en el HUD.
- Muñeco atacante: el brazo es un cubo; sustituirlo por el modelo de enemigo con su animación de aviso.
- Uppercut del contraataque de guanteletes tras esquiva perfecta (dash + uppercut): ahora usa MM_Attack_02.
- Enemigos del hito 5 (saqueador raso, duelista): ahora son cilindros grises con un cubo de arma; sustituirlos por modelos con animaciones de ataque, tambaleo y muerte.
- Muerte del jugador: ahora el cuerpo se inclina de espaldas; falta animación de caída y de reaparición.
- Espada (hito 6): es una hoja de cubo gris en la mano y usa las animaciones de puñetazo del maniquí; faltan modelo y animaciones de espada (cortes, estocada, tajo cargado) y la postura de cada empuñadura (a dos manos, la mano izquierda en el mango).
- Habilidades (hito 6): todas reutilizan animaciones del combo; las ondas son una esfera (ki) y una lámina plana (filo); faltan efectos y animaciones propias (Lluvia de puños, Remolino, Tormenta de mil golpes, Juicio del filo, posturas).
- Enemigo lanzado al aire: ahora solo vuela su cilindro; falta animación de caída y de levantarse.
- Animaciones de espada: las de Paragon Kwang se descartaron el 18 dic; se refinan en otro hito (ahora usan las del maniquí).
- Recolección (hito 9): pico y hacha son cubos grises, el mineral son cubos de color sobre la roca y el tocón un cilindro del ancho del tronco; faltan modelos, astillas, chispas y sonidos de golpe, caída y rotura.
- Fabricación (hito 10): el martillo y la sierra son cubos, el horno es un cubo con brasas; faltan modelos, fuelle, chispas, humo, sonidos y que la armadura puesta se vea en el personaje.
- Mazmorra (hito 13): salas de cubos con materiales propios, sellos que son losas lisas, cofres de dos cubos y grieta de una esfera aplastada; faltan piezas modeladas, partículas de la grieta, humedad, sonidos y animación de abrir el cofre.
- Comercio (hito 11): la poción no se ve en la mano al beber y faltan sonidos de monedas, compra y poción.
- Interfaz (hito 7): iconos de disciplinas, armas, habilidades y objetos (ahora son iniciales sobre un color) y estilo final del menú lateral y la barra.
- Árboles de la zona: son mallas estáticas instanciadas (Megaplants pasadas a estáticas con Nanite), sin viento; refinarlo más adelante.
- Combate anime (6h): el pie se hunde un instante si la pendiente cambia de golpe durante el esquive (4–11 cm), la pierna
  entra unos 30 cm al acabarlo contra una roca y falta probar los contraataques con el jabalí.
