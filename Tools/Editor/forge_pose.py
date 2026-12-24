"""Motor de poses de Project Forge: cinemática directa e inversa sobre el esqueleto del maniquí, sin Unreal.

Es Python puro (sin numpy) para poder usarse dentro del editor (create_fist_anims.py) y fuera de él
(preview_anims.py dibuja las poses para revisarlas). No contiene datos de Epic: el esqueleto de referencia
se lee del propio maniquí instalado en el PC.

Convenciones del espacio de la malla del maniquí: +Y delante, +X izquierda, +Z arriba. Para escribir las poses se
usan coordenadas del personaje con V(delante, derecha, arriba). Ángulos en grados:
  giro (yaw) positivo = a la derecha, inclinación (pitch) positiva = hacia delante, ladeo (roll) positivo = a la derecha.
"""
import math

# ------------------------------------------------------------------ Vectores y cuaterniones (x, y, z, w)


def add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def mul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def length(a):
    return math.sqrt(dot(a, a))


def norm(a, fallback=(0.0, 0.0, 1.0)):
    n = length(a)
    return mul(a, 1.0 / n) if n > 1e-8 else fallback


def lerp(a, b, t):
    return add(a, mul(sub(b, a), t))


def V(fwd=0.0, right=0.0, up=0.0):
    """Vector en coordenadas del personaje → espacio de la malla."""
    return (-right, fwd, up)


QI = (0.0, 0.0, 0.0, 1.0)


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def qrot(q, v):
    p = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))
    return (p[0], p[1], p[2])


def qaxis(axis, deg):
    a = norm(axis)
    h = math.radians(deg) * 0.5
    s = math.sin(h)
    return (a[0] * s, a[1] * s, a[2] * s, math.cos(h))


def qnorm(q):
    n = math.sqrt(sum(c * c for c in q))
    return tuple(c / n for c in q)


def qchar(yaw=0.0, pitch=0.0, roll=0.0):
    """Rotación en ejes del personaje: primero ladeo, luego inclinación y por último giro."""
    return qmul(qaxis((0, 0, 1), yaw), qmul(qaxis((1, 0, 0), -pitch), qaxis((0, 1, 0), -roll)))


def qfrom_matrix(m):
    # m[i][j]: fila i, columna j; m aplicado a vectores columna.
    t = m[0][0] + m[1][1] + m[2][2]
    if t > 0:
        s = math.sqrt(t + 1.0) * 2
        return qnorm(((m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, 0.25 * s))
    if m[0][0] > m[1][1] and m[0][0] > m[2][2]:
        s = math.sqrt(1.0 + m[0][0] - m[1][1] - m[2][2]) * 2
        return qnorm((0.25 * s, (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s, (m[2][1] - m[1][2]) / s))
    if m[1][1] > m[2][2]:
        s = math.sqrt(1.0 + m[1][1] - m[0][0] - m[2][2]) * 2
        return qnorm(((m[0][1] + m[1][0]) / s, 0.25 * s, (m[1][2] + m[2][1]) / s, (m[0][2] - m[2][0]) / s))
    s = math.sqrt(1.0 + m[2][2] - m[0][0] - m[1][1]) * 2
    return qnorm(((m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, 0.25 * s, (m[1][0] - m[0][1]) / s))


def frame(a, b):
    """Base ortonormal con el primer eje en a y el segundo en el plano de a y b."""
    e1 = norm(a)
    e2 = norm(sub(b, mul(e1, dot(b, e1))), fallback=norm(cross(e1, (0.3, 0.2, 1.0))))
    return e1, e2, cross(e1, e2)


def qframes(src, dst):
    """Rotación que lleva la base src (3 ejes) a la base dst."""
    m = [[sum(dst[k][i] * src[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    return qfrom_matrix(m)


def qbetween(a, b):
    """Rotación mínima que lleva la dirección a a la dirección b."""
    a, b = norm(a), norm(b)
    c = dot(a, b)
    if c < -0.9999:
        perp = norm(cross(a, (1, 0, 0)), fallback=norm(cross(a, (0, 1, 0))))
        return qaxis(perp, 180)
    axis = cross(a, b)
    return qnorm((axis[0], axis[1], axis[2], 1.0 + c))


def signed_angle(a, b, axis):
    """Ángulo (grados) de a a b alrededor de axis, en el plano perpendicular a axis."""
    axis = norm(axis)
    a = sub(a, mul(axis, dot(a, axis)))
    b = sub(b, mul(axis, dot(b, axis)))
    return math.degrees(math.atan2(dot(cross(a, b), axis), dot(a, b)))


# ------------------------------------------------------------------ Esqueleto


class Skeleton:
    """Esqueleto de referencia: nombres, padres y transformaciones (locales y de componente)."""

    def __init__(self, bones):
        # bones: lista de dicts {name, parent, local:{t,q}, world:{t,q}} en orden jerárquico.
        self.names = []
        self.parent = {}
        self.ref_local = {}
        self.ref_pos = {}
        self.ref_rot = {}
        for b in bones:
            if b["name"] != "root" and b["parent"] in ("", "None", None):
                continue  # Huesos del esqueleto que la malla no usa (correctivos)
            n = b["name"]
            self.names.append(n)
            self.parent[n] = None if n == "root" else b["parent"]
            self.ref_local[n] = (tuple(b["local"]["t"]), tuple(b["local"]["q"]))
            self.ref_pos[n] = tuple(b["world"]["t"])
            self.ref_rot[n] = tuple(b["world"]["q"])
        self.children = {n: [] for n in self.names}
        for n in self.names:
            if self.parent[n]:
                self.children[self.parent[n]].append(n)

    def check_fk(self):
        """Error máximo (cm) al recomponer las posiciones de componente con las locales: valida la convención."""
        pos, rot, err = {}, {}, 0.0
        for n in self.names:
            t, q = self.ref_local[n]
            p = self.parent[n]
            if p is None:
                pos[n], rot[n] = t, q
            else:
                pos[n] = add(pos[p], qrot(rot[p], t))
                rot[n] = qmul(rot[p], q)
            err = max(err, length(sub(pos[n], self.ref_pos[n])))
        return err


FINGERS = ("index", "middle", "ring", "pinky")


class Rig:
    """Datos derivados del esqueleto para posar: cadenas, bisagras de codos y rodillas, palmas y dedos."""

    def __init__(self, skel):
        self.s = skel
        P = skel.ref_pos
        self.limbs = {}
        for side in ("l", "r"):
            self.limbs["arm_" + side] = self._limb("upperarm_" + side, "lowerarm_" + side, "hand_" + side, None)
            self.limbs["leg_" + side] = self._limb("thigh_" + side, "calf_" + side, "foot_" + side, V(fwd=1))
        self.palm = {}
        self.knuckles = {}
        self.finger_axis = {}
        center = P["spine_01"]
        for side in ("l", "r"):
            hand = P["hand_" + side]
            fdir = norm(sub(P["middle_01_" + side], hand))
            kline = norm(sub(P["index_01_" + side], P["pinky_01_" + side]))
            n = norm(cross(fdir, kline))
            to_body = sub((center[0], hand[1], hand[2]), hand)  # Hacia el plano medio del cuerpo
            if dot(n, to_body) < 0:
                n = mul(n, -1)
            self.palm[side] = n          # Normal de la palma (sale por la palma)
            self.knuckles[side] = fdir   # De la muñeca a los nudillos
            # Eje de cierre: el giro positivo dobla los dedos hacia la palma.
            axis = norm(cross(n, fdir))
            tip = norm(sub(P["middle_02_" + side], P["middle_01_" + side]))
            moved = qrot(qaxis(axis, 30), tip)
            if dot(moved, n) < dot(tip, n):
                axis = mul(axis, -1)
            self.finger_axis[side] = axis
            # Pulgar: se cierra hacia la palma y por delante de los dedos.
            tdir = norm(sub(P["thumb_02_" + side], P["thumb_01_" + side]))
            taxis = norm(cross(tdir, n))
            moved = qrot(qaxis(taxis, 30), tdir)
            if dot(moved, n) < dot(tdir, n):
                taxis = mul(taxis, -1)
            self.finger_axis["thumb_" + side] = taxis
        # Pie: dirección de la puntera y «arriba» del pie en referencia.
        self.foot_up = {s: (0.0, 0.0, 1.0) for s in ("l", "r")}

    def _limb(self, a, b, c, fallback_pole):
        P = self.s.ref_pos
        u = sub(P[b], P[a])
        l = sub(P[c], P[b])
        d = norm(sub(P[c], P[a]))
        off = sub(P[b], P[a])
        n = sub(off, mul(d, dot(off, d)))
        if length(n) < 0.5 and fallback_pole is not None:
            n = fallback_pole
        n = norm(sub(n, mul(d, dot(n, d))))
        hinge = norm(cross(n, d))
        return {"bones": (a, b, c), "u": u, "l": l, "lu": length(u), "ll": length(l), "hinge": hinge}


# ------------------------------------------------------------------ Parámetros de pose

# Valores por omisión de una pose (todos opcionales en cada clave).
DEFAULTS = {
    "pelvis_pos": V(),               # Desplazamiento de la pelvis (cm)
    "pelvis_rot": (0.0, 0.0, 0.0),   # giro, inclinación, ladeo de la pelvis (mueve todo el cuerpo)
    "spine_rot": (0.0, 0.0, 0.0),    # Total repartido por la columna
    "head_rot": (0.0, 0.0, 0.0),     # Total repartido por cuello y cabeza
    "clav_l": (0.0, 0.0), "clav_r": (0.0, 0.0),  # Hombro adelante, arriba (grados)
    # Manos: posición de la muñeca; marco 0 = pecho (se mueve con el torso), 1 = personaje.
    "hand_l": V(30, -10, 148), "hand_r": V(24, 12, 150),
    "hand_l_frame": 0.0, "hand_r_frame": 0.0,
    "elbow_l": V(-0.2, -0.5, -1), "elbow_r": V(-0.2, 0.5, -1),  # Hacia dónde apunta el codo
    "palm_l": V(0, 1, 0), "palm_r": V(0, -1, 0),                # Hacia dónde mira la palma
    "knuckle_l": None, "knuckle_r": None,                        # Hacia dónde apuntan los nudillos (None: recto con el antebrazo)
    "fist_l": 1.0, "fist_r": 1.0,                                # Cierre de la mano: 0 abierta, 1 puño
    "thumb_l": 0.0, "thumb_r": 0.0,                              # Pulgar del puño: 0 suelto, 1 recogido encima de los dedos
    # Estirar el brazo hacia el punto pedido: 0 = la mano va donde se pide, 1 = la mano se aleja del hombro en esa
    # dirección hasta dejar el codo recto (golpes rectos); valores intermedios lo estiran a medias (gancho).
    "extend_l": 0.0, "extend_r": 0.0,
    # Pies: posición del tobillo; marco 0 = suelo (personaje), 1 = pelvis (pierna en el aire).
    "foot_l": V(12, -13, 8.2), "foot_r": V(-14, 15, 8.2),
    "foot_l_frame": 0.0, "foot_r_frame": 0.0,
    "foot_l_rot": (-5.0, 0.0, 0.0), "foot_r_rot": (30.0, 0.0, 0.0),  # giro, punta arriba (+), ladeo
    "knee_l": V(1, -0.2, 0), "knee_r": V(1, 0.3, 0),
    # Avance de la raíz (movimiento raíz, 20 dic): todo el cuerpo se desplaza con ella salvo los pies apoyados
    # (marco 0 = suelo del MUNDO, no se mueven con la raíz). Las manos en marco 1 sí van con ella.
    "root_pos": V(0, 0, 0),
}

SPINE = (("spine_01", 0.15), ("spine_02", 0.2), ("spine_03", 0.2), ("spine_04", 0.25), ("spine_05", 0.2))
NECK = (("neck_01", 0.3), ("neck_02", 0.3), ("head", 0.4))
FIST_CURL = {"01": 85.0, "02": 100.0, "03": 70.0}
THUMB_CURL = {"01": 25.0, "02": 35.0, "03": 45.0}
# Recogido: la base gira hacia la palma y el pulgar cruza por encima de los dedos doblados, sin meterse en ellos.
THUMB_TUCK = {"01": 5.0, "02": 55.0, "03": 42.0}
THUMB_TUCK_TURN = 45.0


def _scale_rot(r, s):
    return qchar(r[0] * s, r[1] * s, r[2] * s)


SOLE_SNAP = 2.5  # cm: un pie apoyado más cerca del suelo que esto lo pisa


def solve(rig, prm):
    """Devuelve {hueso: (posición, rotación)} en espacio de componente para los parámetros dados."""
    s = rig.s
    p = dict(DEFAULTS)
    p.update(prm)
    C = {}    # Rotación añadida respecto a la referencia, por hueso (espacio de componente)
    pos = {}
    fixed = {}  # Huesos con rotación absoluta resuelta por IK u orientación

    def place(n):
        par = s.parent[n]
        if par is None:
            C[n] = QI
            pos[n] = add(s.ref_pos[n], p["root_pos"])
            return
        pos[n] = add(pos[par], qrot(C[par], sub(s.ref_pos[n], s.ref_pos[par])))
        if n == "pelvis":
            pos[n] = add(pos[n], p["pelvis_pos"])
        if n in fixed:
            C[n] = fixed[n]
        else:
            C[n] = qmul(C[par], local_delta.get(n, QI))

    local_delta = {}
    local_delta["pelvis"] = qchar(*p["pelvis_rot"])
    for n, w in SPINE:
        local_delta[n] = _scale_rot(p["spine_rot"], w)
    for n, w in NECK:
        local_delta[n] = _scale_rot(p["head_rot"], w)
    for side, sign in (("l", 1.0), ("r", -1.0)):
        fwd, up = p["clav_" + side]
        # Clavícula: hacia delante gira sobre Z; hacia arriba, sobre el eje adelante.
        local_delta["clavicle_" + side] = qmul(qaxis((0, 0, 1), sign * fwd), qaxis((0, 1, 0), -sign * up))
        curl = p["fist_" + side]
        for f in FINGERS:
            for j in ("01", "02", "03"):
                local_delta[f"{f}_{j}_{side}"] = qaxis(rig.finger_axis[side], FIST_CURL[j] * curl)
        for j in ("01", "02", "03"):
            tuck = p["thumb_" + side]
            bend = qaxis(rig.finger_axis["thumb_" + side], (THUMB_CURL[j] + (THUMB_TUCK[j] - THUMB_CURL[j]) * tuck) * curl)
            if j == "01" and tuck > 0.0:
                bend = qmul(qaxis(rig.knuckles[side], -sign * THUMB_TUCK_TURN * tuck * curl), bend)
            local_delta[f"thumb_{j}_{side}"] = bend

    order = s.names

    def map_frame(point, bone, w, is_dir=False):
        """Mezcla del punto interpretado en el marco de un hueso (w=0) o del personaje (w=1)."""
        if w >= 1.0:
            return point
        if is_dir:
            moved = qrot(C[bone], point)
        else:
            moved = add(pos[bone], qrot(C[bone], sub(point, s.ref_pos[bone])))
        return lerp(moved, point, w)

    # Pasada en orden jerárquico; al llegar al inicio de cada extremidad se resuelve su IK.
    for n in order:
        if n.startswith("upperarm_") and n[-2:] in ("_l", "_r") and "twist" not in n:
            side = n[-1]
            place(n)  # Posición del hombro ya con clavícula y torso
            w = p["hand_%s_frame" % side]
            target = add(map_frame(p["hand_" + side], "spine_05", w), mul(p["root_pos"], w))
            pole = map_frame(p["elbow_" + side], "spine_05", w, True)
            palm = map_frame(p["palm_" + side], "spine_05", w, True)
            kn = p["knuckle_" + side]
            kn = map_frame(kn, "spine_05", w, True) if kn is not None else None
            ext = p["extend_" + side]
            if ext > 0.0:
                limb = rig.limbs["arm_" + side]
                full = limb["lu"] + limb["ll"]
                to = sub(target, pos[n])
                d = length(to)
                if d < full:
                    target = add(pos[n], mul(norm(to), d + (full - d) * min(1.0, ext)))
            _solve_arm(rig, side, pos[n], target, pole, palm, kn, fixed)
            C.pop(n)
            pos.pop(n)
        elif n.startswith("thigh_") and n[-2:] in ("_l", "_r") and "twist" not in n:
            side = n[-1]
            place(n)
            w = p["foot_%s_frame" % side]
            target = map_frame(p["foot_" + side], "pelvis", 1.0 - w)
            if w <= 0.0:
                # Pie en el suelo: la interpolación no lo mete bajo tierra.
                target = (target[0], target[1], max(target[2], s.ref_pos["foot_" + side][2]))
            pole = map_frame(p["knee_" + side], "pelvis", 1.0 - w, True)
            yaw, tip, roll = p["foot_%s_rot" % side]
            frot = qchar(yaw, -tip, roll)  # qchar inclina hacia delante (+); en el pie, + es la punta hacia arriba
            if w <= 0.0:
                # Suela: talón y bola a ras de suelo como mucho. Con el talón levantado los dedos se doblan y siguen planos.
                ankle, ball = s.ref_pos["foot_" + side], s.ref_pos["ball_" + side]
                toes = norm((ball[0] - ankle[0], ball[1] - ankle[1], 0.0))
                heel_z = target[2] + qrot(frot, (-5 * toes[0], -5 * toes[1], -ankle[2]))[2]
                ball_z = target[2] + qrot(frot, (15 * toes[0], 15 * toes[1], -ankle[2]))[2]
                low = min(heel_z, ball_z)
                if low < SOLE_SNAP * 2.0:
                    # A menos de SOLE_SNAP cm el pie está apoyado, no en el aire: baja hasta pisar. De ahí al doble se suelta poco a poco.
                    k = min(1.0, max(0.0, low / SOLE_SNAP - 1.0))
                    wanted = max(0.0, low) * k * k * (3.0 - 2.0 * k)
                    target = (target[0], target[1], target[2] + wanted - low)
                    ball_z += wanted - low
                flat = max(0.0, 1.0 - max(0.0, ball_z) / 6.0) if tip < 0.0 else 0.0
                fixed["ball_" + side] = _qslerp(frot, qchar(yaw), flat)
            if w > 0.0:
                # En el aire, la orientación del pie se lleva con la pelvis.
                frot = qnorm(_qslerp(frot, qmul(C["pelvis"], frot), w))
            _solve_leg(rig, side, pos[n], target, pole, frot, fixed)
            C.pop(n)
            pos.pop(n)
        place(n)

    # Huesos de IK del esqueleto: copian a sus homólogos (por si algún nodo los usa).
    out = {}
    for n in order:
        out[n] = (pos[n], qmul(C[n], s.ref_rot[n]))
    for ik, src in (("ik_foot_l", "foot_l"), ("ik_foot_r", "foot_r"), ("ik_hand_l", "hand_l"),
                    ("ik_hand_r", "hand_r"), ("ik_hand_gun", "hand_r")):
        if ik in out and src in out:
            out[ik] = out[src]
    return out


def _qslerp(a, b, t):
    d = sum(x * y for x, y in zip(a, b))
    if d < 0:
        b = tuple(-x for x in b)
        d = -d
    if d > 0.9995:
        return qnorm(tuple(x + (y - x) * t for x, y in zip(a, b)))
    th = math.acos(d)
    sa, sb = math.sin((1 - t) * th) / math.sin(th), math.sin(t * th) / math.sin(th)
    return tuple(x * sa + y * sb for x, y in zip(a, b))


def _two_bone(limb, root, target, pole):
    """Codo o rodilla: direcciones del primer y segundo hueso y bisagra deseada."""
    a, b = limb["lu"], limb["ll"]
    to = sub(target, root)
    d = min(length(to), (a + b) * 0.9992)  # Casi recto del todo: los golpes estirados llegan con el codo recto
    d = max(d, abs(a - b) + 1.0)
    dirv = norm(to)
    n = norm(sub(pole, mul(dirv, dot(pole, dirv))), fallback=norm(cross(dirv, (1, 0, 0))))
    cos_a = max(-1.0, min(1.0, (a * a + d * d - b * b) / (2 * a * d)))
    sin_a = math.sqrt(1 - cos_a * cos_a)
    elbow = add(root, add(mul(dirv, a * cos_a), mul(n, a * sin_a)))
    end = add(root, mul(dirv, d))
    hinge = norm(cross(n, dirv))
    return sub(elbow, root), sub(end, elbow), hinge


def _chain(limb, U, L, H):
    c_up = qframes(frame(limb["u"], cross(limb["hinge"], limb["u"])), frame(U, cross(H, U)))
    l_now = qrot(c_up, limb["l"])
    c_low = qmul(qaxis(H, signed_angle(l_now, L, H)), c_up)
    return c_up, c_low


def _solve_arm(rig, side, shoulder, target, pole, palm, knuckle, fixed):
    limb = rig.limbs["arm_" + side]
    U, L, H = _two_bone(limb, shoulder, target, pole)
    c_up, c_low = _chain(limb, U, L, H)
    up, low, hand = limb["bones"]
    # Mano: nudillos en la dirección pedida (o rectos con el antebrazo) y palma lo más cerca posible de la pedida.
    kdir = norm(knuckle) if knuckle is not None else norm(L)
    c_hand = qframes(frame(rig.knuckles[side], rig.palm[side]), frame(kdir, palm))
    # El giro del antebrazo se reparte: el codo no se tuerce, la muñeca sí, y los huesos de giro en medio.
    twist = signed_angle(qrot(c_low, rig.palm[side]), qrot(c_hand, rig.palm[side]), L)
    fixed[up] = c_up
    fixed["upperarm_twist_01_" + side] = c_up
    fixed["upperarm_twist_02_" + side] = c_up
    c_low_tw = qmul(qaxis(L, twist * 0.2), c_low)
    fixed[low] = c_low_tw
    fixed["lowerarm_twist_02_" + side] = qmul(qaxis(L, twist * 0.5), c_low)
    fixed["lowerarm_twist_01_" + side] = qmul(qaxis(L, twist * 0.8), c_low)
    fixed[hand] = c_hand


def _solve_leg(rig, side, hip, target, pole, foot_rot, fixed):
    limb = rig.limbs["leg_" + side]
    U, L, H = _two_bone(limb, hip, target, pole)
    c_up, c_low = _chain(limb, U, L, H)
    th, calf, foot = limb["bones"]
    fixed[th] = c_up
    fixed["thigh_twist_01_" + side] = c_up
    fixed["thigh_twist_02_" + side] = c_up
    fixed[calf] = c_low
    fixed["calf_twist_01_" + side] = c_low
    fixed["calf_twist_02_" + side] = c_low
    fixed[foot] = foot_rot


def to_local(skel, comp):
    """Pasa {hueso: (pos, rot)} de componente a transformaciones locales (las que guarda la animación)."""
    out = {}
    for n in skel.names:
        p, q = comp[n]
        par = skel.parent[n]
        if par is None:
            out[n] = (p, q)
            continue
        pp, pq = comp[par]
        iq = qinv(pq)
        out[n] = (qrot(iq, sub(p, pp)), qnorm(qmul(iq, q)))
    return out


# ------------------------------------------------------------------ Claves e interpolación


def _lerp_value(a, b, t):
    if a is None or b is None:
        return b if t >= 0.5 else a
    if isinstance(a, (int, float)):
        return a + (b - a) * t
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def _hermite(p0, p1, p2, p3, t, stop_start=False, snap_end=False):
    """Tramo p1→p2 con tangentes de Catmull-Rom (velocidad continua).

    stop_start: el tramo sale de p1 parado (golpe que se frena en seco al contactar).
    snap_end: el tramo llega a p2 a toda velocidad (acelera hacia el impacto en vez de frenar antes)."""
    if p1 is None or p2 is None:
        return p2 if t >= 0.5 else p1
    p0 = p1 if p0 is None else p0
    p3 = p2 if p3 is None else p3
    if not isinstance(p1, (int, float)):
        return tuple(_hermite(a, b, c, d, t, stop_start, snap_end) for a, b, c, d in zip(p0, p1, p2, p3))
    m1 = 0.0 if stop_start else 0.5 * (p2 - p0)
    m2 = 1.8 * (p2 - p1) if snap_end else 0.5 * (p3 - p1)
    t2, t3 = t * t, t * t * t
    return ((2 * t3 - 3 * t2 + 1) * p1 + (t3 - 2 * t2 + t) * m1 + (-2 * t3 + 3 * t2) * p2 + (t3 - t2) * m2)


def _catmull(p0, p1, p2, p3, t):
    return _hermite(p0, p1, p2, p3, t)


def sample(keys, time):
    """keys: lista de (tiempo, {parámetro: valor}); cada clave hereda lo no indicado de la anterior.

    Interpola con Catmull-Rom (velocidad continua). Marcas de una clave (no se heredan):
      «_snap»: clave de impacto; se llega a ella acelerando y se sale frenada en seco (sensación de golpe).
      «_linear»: el tramo que sale de ella es lineal."""
    full = []
    flags = []
    cur = dict(DEFAULTS)
    for t, k in keys:
        cur = dict(cur)
        cur.update({n: v for n, v in k.items() if not n.startswith("_")})
        full.append((t, cur))
        flags.append({n: v for n, v in k.items() if n.startswith("_")})
    if time <= full[0][0]:
        return dict(full[0][1])
    if time >= full[-1][0]:
        return dict(full[-1][1])
    i = max(j for j in range(len(full) - 1) if full[j][0] <= time)
    t0, k1 = full[i]
    t1, k2 = full[i + 1]
    u = (time - t0) / max(1e-6, t1 - t0)
    k0 = full[i - 1][1] if i > 0 else k1
    k3 = full[i + 2][1] if i + 2 < len(full) else k2
    linear = flags[i].get("_linear", False)
    stop = flags[i].get("_snap", False)
    snap = flags[i + 1].get("_snap", False)
    out = {}
    for name in DEFAULTS:
        if linear:
            out[name] = _lerp_value(k1[name], k2[name], u)
        else:
            out[name] = _hermite(k0[name], k1[name], k2[name], k3[name], u, stop, snap)
    return out


def bake(rig, anim, fps=60):
    """Devuelve (número de fotogramas, {hueso: [(pos, rot) por fotograma]}) en espacio local."""
    frames = max(1, int(round(anim["length"] * fps)))
    tracks = {n: [] for n in rig.s.names}
    for f in range(frames + 1):
        prm = sample(anim["keys"], f / fps)
        local = to_local(rig.s, solve(rig, prm))
        for n in rig.s.names:
            tracks[n].append(local[n])
    return frames, tracks
