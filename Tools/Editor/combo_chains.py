"""Combos del golpeador escritos como UN SOLO movimiento (Paola, 24 dic: más fluidos).

El combo anterior se cortaba porque cada golpe era una animación que salía de la guardia y volvía a ella. Aquí el combo entero
es una línea de claves en la que el final de cada golpe es la carga del siguiente, y split() la parte en una animación por
golpe: cada una empieza en la pose exacta en que se cortó la anterior. Si no hay más clics, vuelve sola a la guardia.

- relampago(): el elegido por Paola el 24 dic. Es el único que se crea en el juego (ALL).
- marea() y eco(): GUARDADOS a petición suya. Idea a futuro: que el combo básico cambie según el tipo de guantelete. No se
  crean todavía: están tal como se vieron en la maqueta. Para usarlos hacen falta sus golpes en Combat.cpp, sus efectos (los
  describe su texto), y «names», «cuts», «recovery» y «settle» para split(). La maqueta adelantaba además la raíz y los pies: en Marea,
  10 cm desde 0,42 s, 34 más desde 0,82 s y 20 menos desde 1,19 s; en Eco, 46 cm desde 0,62 s.

Tiempos en segundos de animación (los del núcleo por 1,4). hits: (tiempo, mano, dirección). cuts: cuándo puede salir el
golpe siguiente. Los pies y la raíz van en el suelo del principio del combo: split() los pasa al de cada golpe.
"""
from fist_anims import GUARD
from forge_pose import V, _lerp_value, sample

F = 1.0 / 60.0
BACK = 16 * F   # Lo que tarda en volver a la guardia; hasta entonces aguanta la pose por si el clic llega tarde
SNAP = {"_snap": True}


def _feet(l=0, r=0, lz=0, rz=0, lr=(10, 0, 0), rr=(40, 0, 0)):
    return {"foot_l": V(14 + l, -12, 8.2 + lz), "foot_r": V(-16 + r, 14, 8.2 + rz), "foot_l_rot": lr, "foot_r_rot": rr}


def _p(feet=None, root=None, **pose):
    """Una clave: feet son los pies de _feet() y root cuánto ha avanzado el cuerpo."""
    pose.update(feet or {})
    if root is not None:
        pose["root_pos"] = V(root, 0, 0)
    return pose


def _left_home(**changes):
    return dict(dict(hand_l=V(26, -13, 152), hand_l_frame=0.0, elbow_l=V(-.2, -.5, -1), palm_l=V(0, 1, 0), extend_l=0.0, clav_l=(-6, 0),
                     fist_l=1.0, knuckle_l=None), **changes)


def _right_home(**changes):
    return dict(dict(hand_r=V(20, 14, 152), hand_r_frame=0.0, elbow_r=V(-.2, .5, -1), palm_r=V(0, -1, 0), extend_r=0.0, clav_r=(-6, 0),
                     fist_r=1.0, knuckle_r=None), **changes)


def relampago():
    """Izquierda, derecha, izquierda, gancho al costado, silencio y un directo que cruza. Dorado."""
    h = [8 * F, 15 * F, 22 * F, 32 * F, 70 * F]
    cuts = [h[0] + 2 * F, h[1] + 2 * F, h[2] + 2 * F, h[3] + 6 * F, h[4] + 20 * F]

    def left(l, r, root, **more):
        return _p(_feet(l, r), root, **SNAP, extend_l=1., pelvis_pos=V(14, 0, -13), pelvis_rot=(36, 5, 0), spine_rot=(14, 9, -3),
                  head_rot=(-50, -10, 0), clav_l=(22, 3), hand_l=V(74, -3, 149), hand_l_frame=1., elbow_l=V(0, -1, -.4), palm_l=V(0, 0, -1),
                  **_right_home(hand_r=V(16, 15, 148)), **more)

    keys = [
        (0.0, GUARD),
        (3 * F, _p(_feet(6, 0, 6), 3, pelvis_pos=V(-3, 0, -13), spine_rot=(-22, 14, 3), head_rot=(18, -14, 0), hand_l=V(13, -17, 143), clav_l=(-10, 2))),
        (h[0], left(14, 0, 14)),
        # Lo que hay entre puño y puño: el pie que toca ya va por el aire.
        (h[0] + 3 * F, {"foot_r": V(-9, 14, 13)}),
        (h[1], _p(_feet(18, 14, rr=(10, -28, 0)), 18, **SNAP, extend_r=1., pelvis_pos=V(13, 0, -13), pelvis_rot=(-18, 5, 0), spine_rot=(-28, 12, 0),
                  head_rot=(42, -12, 0), clav_r=(22, 3), hand_r=V(78, 4, 150), hand_r_frame=1., elbow_r=V(0, 1, -.4), palm_r=V(0, 0, -1),
                  **_left_home(hand_l=V(20, -16, 146)))),
        (h[1] + 3 * F, {"foot_r": V(3, 14, 12)}),
        (h[2], left(22, 24, 22)),
        (h[2] + 5 * F, _p(_feet(30, 22, 3), 27, **_left_home(hand_l=V(28, -10, 154)), pelvis_pos=V(4, 3, -26), pelvis_rot=(40, 8, 4), spine_rot=(16, 22, 6),
                          head_rot=(-52, -24, -4), hand_r=V(0, 36, 108), hand_r_frame=.7, elbow_r=V(-1, .6, 0), palm_r=V(0, -.8, .6), clav_r=(-12, 0))),
        (h[3], _p(_feet(34, 24, rr=(8, -30, 0)), 31, **SNAP, extend_r=.5, pelvis_pos=V(15, 0, -26), pelvis_rot=(-26, 8, -4), spine_rot=(-30, 18, -4),
                  head_rot=(52, -22, 4), hand_r=V(70, 2, 116), hand_r_frame=1., elbow_r=V(.1, 1, .2), palm_r=V(0, -.3, -1), clav_r=(18, 2))),
        (cuts[3], _p(extend_r=.1, hand_r=V(48, -22, 116), pelvis_rot=(-34, 8, -4), spine_rot=(-36, 18, -4), head_rot=(64, -22, 4))),
        # Silencio: salta hacia atrás (backstep del núcleo, en los primeros 0,30 de la preparación), se hunde y espera.
        (cuts[3] + 5 * F, _p(_feet(34, 20, 9, 9, (0, 0, 0), (50, 0, 0)), 31, pelvis_pos=V(-2, 2, -16), pelvis_rot=(16, 4, 0), spine_rot=(0, 8, 2), head_rot=(-16, -10, 0),
                             hand_r=V(6, 22, 118), hand_l=V(40, -8, 146), hand_l_frame=.6, extend_r=0.)),
        (cuts[3] + 10 * F, _p(_feet(39, 15, 0, 0, (0, 0, 0), (60, 0, 0)), 31, pelvis_pos=V(-12, 3, -36), pelvis_rot=(58, 6, 0), spine_rot=(26, 12, 6),
                              head_rot=(-78, -16, 0), clav_r=(-18, 0), hand_r=V(-28, 25, 108), hand_r_frame=1., elbow_r=V(-1, .3, .3), palm_r=V(0, -.3, 1),
                              clav_l=(18, 4), hand_l=V(56, -4, 140), hand_l_frame=1., elbow_l=V(-.1, -1, -.5), fist_l=0., palm_l=V(1, 0, 0),
                              knuckle_l=V(.15, 0, 1))),
        (cuts[3] + 27 * F, _p(pelvis_pos=V(-17, 3, -44), hand_r=V(-33, 26, 105), hand_l=V(61, -4, 139))),
        (h[4], _p(_feet(67, 1, 0, 6, (0, 0, 0), (8, -50, 0)), 31, **SNAP, extend_r=1., pelvis_pos=V(24, 0, -26), pelvis_rot=(-34, 14, 0), spine_rot=(-34, 14, 0),
                  head_rot=(68, -24, 0), clav_r=(28, 2), hand_r=V(108, 3, 134), elbow_r=V(0, 1, -.3), palm_r=V(0, 0, -1), clav_l=(-16, 0),
                  hand_l=V(-26, -34, 116), hand_l_frame=.7, fist_l=1., elbow_l=V(-1, -.5, .2), palm_l=V(0, .6, .6), knuckle_l=None)),
        (cuts[4], _p(hand_r=V(111, 3, 133), pelvis_pos=V(26, 0, -27))),
    ]
    return {"names": ["FA_R_Uno", "FA_R_Dos", "FA_R_Tres", "FA_R_Costado", "FA_R_Final"], "keys": keys, "cuts": cuts,
            "recovery": [17 * F, 17 * F, 17 * F, 19 * F, 42 * F],
            "settle": [25 * F, 25 * F, 25 * F, 25 * F, 0.0],  # AttackAction::settle: pose que espera al clic siguiente
            "hits": [(h[0], "l", (1, 0, 0)), (h[1], "r", (1, 0, 0)), (h[2], "l", (1, 0, 0)), (h[3], "r", (.6, -.8, 0)), (h[4], "r", (1, 0, 0))]}


def marea():
    """Cinco golpes en un solo giro continuo: gancho abierto, revés con la misma mano, directo al cuerpo, gancho ascendente y palma.
    Azul: pinceladas de agua que siguen a los puños, crestas en cada impacto y una ola en la palma."""
    h=[.20,.42,.66,.94,1.40]
    k=[(0,GUARD),
     (.10,_p(**_right_home(),pelvis_pos=V(-4,-3,-18),pelvis_rot=(-8,6,-4),spine_rot=(-34,12,-8),head_rot=(40,-12,6),hand_l=V(4,-46,136),hand_l_frame=.8,elbow_l=V(-1,-.8,.2),palm_l=V(.3,.6,-.6),clav_l=(-14,4),feet=_feet(4,0,6),root=2)),
     # 1. Gancho abierto
     (h[0],_p(**SNAP,extend_l=.55,pelvis_pos=V(12,2,-13),pelvis_rot=(42,5,4),spine_rot=(28,10,8),head_rot=(-66,-12,-6),hand_l=V(70,6,150),hand_l_frame=1.,elbow_l=V(.1,-1,.6),palm_l=V(0,0,-1),clav_l=(20,8),feet=_feet(12,0,rr=(30,-14,0)),root=10)),
     (h[0]+.09,_p(extend_l=.15,pelvis_rot=(52,7,3),spine_rot=(42,12,8),head_rot=(-86,-14,-6),hand_l=V(44,38,140),pelvis_pos=V(11,4,-18),feet=_feet(12,8,rz=4),root=12)),
     # 2. Reves con la misma mano: el puño vuelve por donde vino
     (h[1],_p(**SNAP,extend_l=.85,pelvis_pos=V(13,0,-14),pelvis_rot=(20,4,-3),spine_rot=(-8,8,-6),head_rot=(-6,-8,4),hand_l=V(72,-10,154),elbow_l=V(0,-.7,-.7),palm_l=V(0,1,.2),clav_l=(8,4),hand_r=V(8,24,128),hand_r_frame=.3,elbow_r=V(-1,.5,0),palm_r=V(0,-.4,1),feet=_feet(18,12),root=17)),
     (h[1]+.10,_p(extend_l=.3,hand_l=V(48,-46,140),pelvis_rot=(26,6,-4),spine_rot=(4,16,-4),head_rot=(-22,-16,4),hand_r=V(-6,27,112),hand_r_frame=.7,clav_r=(-14,0),pelvis_pos=V(4,2,-24),feet=_feet(25,12,6),root=20)),
     # 3. Directo al cuerpo: sigue el mismo giro
     (h[2],_p(**SNAP,extend_r=1.,pelvis_pos=V(14,0,-28),pelvis_rot=(-28,8,0),spine_rot=(-34,20,4),head_rot=(58,-24,0),hand_r=V(82,4,114),hand_r_frame=1.,elbow_r=V(0,1,-.3),palm_r=V(0,0,-1),clav_r=(24,2),hand_l=V(4,-32,120),hand_l_frame=.5,elbow_l=V(-1,-.5,.1),palm_l=V(0,.4,1),clav_l=(-10,0),feet=_feet(34,14,rr=(10,-34,0)),root=31)),
     (h[2]+.12,_p(extend_r=.4,hand_r=V(58,-16,118),pelvis_pos=V(6,-3,-38),pelvis_rot=(-34,10,-3),spine_rot=(-38,24,-4),head_rot=(66,-32,4),hand_l=V(2,-26,84),hand_l_frame=.9,elbow_l=V(-1,-.4,.1),palm_l=V(.2,.2,1),feet=_feet(34,26,rz=3,rr=(30,-8,0)),root=34)),
     # 4. Gancho ascendente
     (h[3],_p(**SNAP,extend_l=.45,pelvis_pos=V(14,1,0),pelvis_rot=(36,-4,3),spine_rot=(28,-8,5),head_rot=(-58,2,-4),hand_l=V(56,-2,172),hand_l_frame=1.,elbow_l=V(.4,-.5,-1),palm_l=V(-1,0,.1),clav_l=(14,18),hand_r=V(6,24,124),hand_r_frame=.4,elbow_r=V(-1,.5,0),palm_r=V(0,-.4,1),extend_r=0.,feet=_feet(40,30,lz=1.5,lr=(45,-16,0)),root=42)),
     (h[3]+.10,_p(hand_l=V(40,8,196),pelvis_pos=V(12,2,2),pelvis_rot=(44,-3,3),spine_rot=(34,-6,5),head_rot=(-70,0,-4))),
     # Quietud con la palma atras
     (h[4]-.20,_p(pelvis_pos=V(-10,3,-36),pelvis_rot=(56,6,0),spine_rot=(28,12,6),head_rot=(-78,-16,0),clav_r=(-18,0),hand_r=V(-18,30,118),hand_r_frame=1.,elbow_r=V(-1,.4,.2),fist_r=0.,palm_r=V(1,0,0),knuckle_r=V(0,.2,1),hand_l=V(56,-6,140),hand_l_frame=1.,elbow_l=V(-.1,-1,-.5),palm_l=V(0,.3,-1),clav_l=(16,2),feet=_feet(58,34),root=52)),
     (h[4]-.06,_p(pelvis_pos=V(-13,3,-41),hand_r=V(-22,31,116),hand_l=V(58,-6,139))),
     # 5. Palma
     (h[4],_p(**SNAP,extend_r=1.,pelvis_pos=V(24,0,-26),pelvis_rot=(-32,12,0),spine_rot=(-32,12,0),head_rot=(64,-22,0),clav_r=(28,2),hand_r=V(104,3,138),elbow_r=V(0,1,-.3),palm_r=V(1,0,0),knuckle_r=V(.1,0,1),hand_l=V(-22,-34,116),hand_l_frame=.7,elbow_l=V(-1,-.5,.2),palm_l=V(0,.6,.6),clav_l=(-16,0),feet=_feet(96,42,rz=5,rr=(8,-46,0)),root=84)),
     (h[4]+.42,_p(hand_r=V(107,3,137),pelvis_pos=V(25,0,-27))),
     (h[4]+.75,dict(GUARD, **_p(_feet(84, 84), 84)))]
    return dict(id="marea",hits=[(h[0],"l",[0,1,0],.8),(h[1],"l",[.2,-1,.1],.8),(h[2],"r",[1,0,-.1],1),(h[3],"l",[.3,.1,1],1.3),(h[4],"r",[1,0,.1],2.4)],keys=k,len=h[4]+.95,freeze=[.02,.02,.03,.05,.16])


def eco():
    """Cuatro golpes pesados que impactan dos veces, la segunda 0,10 s después (echo): directo al cuerpo, codo ascendente, puño de
    arriba abajo y ascendente con las piernas. Tinta oscura y naranja: el segundo impacto es el grande."""
    h=[.22,.62,1.04,1.56]
    k=[(0,GUARD),
     (.11,_p(**_left_home(hand_l=V(32,-8,156)),pelvis_pos=V(-3,0,-28),pelvis_rot=(40,6,0),spine_rot=(16,24,-4),head_rot=(-52,-24,0),clav_r=(-12,0),hand_r=V(-8,25,110),hand_r_frame=.7,elbow_r=V(-1,.5,-.1),palm_r=V(0,-.4,1),feet=_feet(6,0,6),root=2)),
     # 1. Directo al cuerpo
     (h[0],_p(**SNAP,extend_r=1.,pelvis_pos=V(14,0,-31),pelvis_rot=(-26,8,0),spine_rot=(-34,24,4),head_rot=(56,-28,0),clav_r=(24,2),hand_r=V(81,4,112),hand_r_frame=1.,elbow_r=V(0,1,-.3),palm_r=V(0,0,-1),feet=_feet(16,0,rr=(8,-34,0)),root=13)),
     (h[0]+.12,_p(hand_r=V(84,4,111),pelvis_pos=V(16,0,-32))),
     (h[1]-.13,_p(**_right_home(),pelvis_pos=V(4,-2,-34),pelvis_rot=(-22,12,-4),spine_rot=(-34,18,-6),head_rot=(50,-28,4),hand_l=V(14,-22,122),hand_l_frame=.3,elbow_l=V(-1,-.6,-.4),clav_l=(-14,-4),feet=_feet(26,12,5),root=22)),
     # 2. Codo ascendente
     (h[1],_p(**SNAP,pelvis_pos=V(22,1,-6),pelvis_rot=(44,0,3),spine_rot=(34,0,4),head_rot=(-70,-4,-4),hand_l=V(22,6,166),hand_l_frame=1.,elbow_l=V(1,-.25,.75),palm_l=V(-.6,.2,-.8),clav_l=(24,16),feet=_feet(46,24,rr=(36,-20,0)),root=46)),
     (h[1]+.12,_p(pelvis_pos=V(23,1,-4),hand_l=V(20,8,170))),
     # 3. Puño de arriba abajo
     (h[2]-.14,_p(**_left_home(hand_l=V(38,-8,150)),pelvis_pos=V(-4,3,-10),pelvis_rot=(50,-6,4),spine_rot=(28,-14,8),head_rot=(-70,10,-6),hand_r=V(-10,30,184),hand_r_frame=.9,elbow_r=V(-1,.6,.3),palm_r=V(1,-.2,0),clav_r=(-14,22),feet=_feet(48,36,4),root=44)),
     (h[2],_p(**SNAP,extend_r=.7,pelvis_pos=V(16,-2,-30),pelvis_rot=(-28,20,-4),spine_rot=(-32,30,-6),head_rot=(54,-40,4),hand_r=V(74,-4,128),hand_r_frame=1.,elbow_r=V(-.1,1,.5),palm_r=V(0,-.2,-1),clav_r=(22,4),hand_l=V(6,-30,128),hand_l_frame=.4,feet=_feet(58,42,rr=(10,-30,0)),root=55)),
     (h[2]+.12,_p(hand_r=V(60,-14,96),pelvis_pos=V(12,-3,-38))),
     # 4. Ascendente con las piernas
     (h[3]-.20,_p(pelvis_pos=V(0,-4,-46),pelvis_rot=(-36,14,-5),spine_rot=(-36,26,-6),head_rot=(66,-38,6),hand_l=V(-4,-30,70),hand_l_frame=1.,elbow_l=V(-1,-.5,.1),palm_l=V(.3,.2,1),clav_l=(-12,-6),**_right_home(hand_r=V(28,8,154)),feet=_feet(62,48),root=57)),
     (h[3]-.06,_p(pelvis_pos=V(-2,-4,-50),hand_l=V(-10,-31,68))),
     (h[3],_p(**SNAP,extend_l=.8,pelvis_pos=V(16,2,8),pelvis_rot=(46,-8,4),spine_rot=(32,-14,6),head_rot=(-72,6,-6),hand_l=V(50,-2,188),elbow_l=V(.5,-.5,-1),palm_l=V(-1,0,.1),clav_l=(16,24),hand_r=V(-8,26,112),hand_r_frame=.5,elbow_r=V(-1,.5,0),feet=_feet(70,58,lz=6,rz=5,lr=(30,-34,0),rr=(40,-30,0)),root=69)),
     (h[3]+.42,_p(hand_l=V(44,0,196),pelvis_pos=V(16,2,10))),
     (h[3]+.78,dict(GUARD, **_p(_feet(69, 69), 69)))]
    return dict(id="eco",hits=[(h[0],"r",[1,0,0],1.2),(h[1],"le",[.4,0,1],1.2),(h[2],"r",[.5,-.1,-1],1.4),(h[3],"l",[.3,0,1],2.4)],keys=k,len=h[3]+1.,freeze=[.05,.05,.06,.14],echo=.10)


def split(chain):
    """Una animación por golpe, en el sitio (sin raíz) si el paso lo da el código."""
    out = []
    for i, name in enumerate(chain["names"]):
        start = chain["cuts"][i - 1] if i else 0.0
        cut, (hit, _, _) = chain["cuts"][i], chain["hits"][i]
        base = sample(chain["keys"], start)["root_pos"]
        first = dict(sample(chain["keys"], start))

        def local(key):
            """Pies y raíz desde donde empieza este golpe."""
            key = dict(key)
            for part in ("root_pos", "foot_l", "foot_r"):
                if key.get(part) is not None:
                    key[part] = tuple(a - b for a, b in zip(key[part], base))
            return key

        keys = [(0.0, local(first))]
        keys += [(t - start, local(k)) for t, k in chain["keys"] if start + 1e-6 < t < cut - 1e-6]
        end = local(sample(chain["keys"], cut))
        keys.append((cut - start, end))
        length = hit - start + chain["recovery"][i] + chain["settle"][i]
        rest = length - BACK
        # Sigue un poco en la dirección del golpe: congelado del todo se vería muerto.
        keys.append((rest, dict(end, pelvis_pos=tuple(a + b for a, b in zip(end["pelvis_pos"], V(1, 0, -2))))))
        # Vuelta a la guardia: recoge un pie y luego el otro, los dos por el aire.
        root = end["root_pos"]
        home = {k: tuple(a + b for a, b in zip(GUARD[k], root)) for k in ("foot_l", "foot_r")}

        def halfway(foot):
            return tuple((a + b) / 2 + c for a, b, c in zip(end[foot], home[foot], V(0, 0, 6)))

        # El cuerpo vuelve a la vez que los pies. Hay que darlo en cada clave: si no, hereda la pose del golpe y se queda
        # congelado hasta la última, y manos y tronco caen a la guardia de un tirón.
        guard = dict(end, **dict(GUARD, extend_l=0.0, extend_r=0.0, root_pos=root, **home))

        def body(u):
            u = u * u * (3 - 2 * u)
            return {k: _lerp_value(v, guard[k], u) for k, v in end.items()}

        def back(u, foot_l, foot_r):
            keys.append((rest + (length - rest) * u, dict(body(u), foot_l=foot_l, foot_r=foot_r)))

        back(0.25, end["foot_l"], halfway("foot_r"))
        back(0.5, end["foot_l"], home["foot_r"])
        back(0.75, halfway("foot_l"), home["foot_r"])
        keys.append((length, guard))
        moves = max(abs(c) for c in root) > 0.5
        out.append({"name": name, "length": length, "contact": hit - start, "keys": keys, "root_motion": moves})
    return out


def _nth(i):
    return lambda: split(relampago())[i]


ALL = [_nth(i) for i in range(5)]
