"""Edificios pequeños del pueblo de la zona de pruebas, montados con las piezas del pack «Modular Medieval House».

Cada edificio del pueblo tiene su propio tipo (cabaña de yeso, casa de piedra, casa con entramado, casita con
huerto, forja abierta, taller de carpintería, puesto del comerciante y almacén). Medidas en metros, PROVISIONALES.

Las piezas se ajustan a cajas a partir de su caja envolvente, así que no dependen de dónde tenga cada malla su
punto de origen. Convención del pack: paredes, puertas y ventanas son finas en X y largas en Y; los tejados a dos
aguas tienen la cumbrera a lo largo de X.
"""
import math

import unreal

KIT = "/Game/Medieval/Meshes"
M = 100.0


def kit(name, folder="Building"):
    path = f"{KIT}/{folder}/{name}.{name}"
    if not unreal.EditorAssetLibrary.does_asset_exist(path.split(".")[0]):
        return None
    return unreal.load_asset(path)


def available():
    """El pack está importado si existen sus paredes básicas."""
    return kit("SM_Wall_Plaster_1") is not None


class Builder:
    """Coloca piezas en coordenadas locales de un edificio (origen en su centro, frente hacia -Y)."""

    def __init__(self, actors, prefix, name, cx, cy, yaw):
        self.actors = actors
        self.prefix = prefix
        self.name = name
        self.cx, self.cy = cx * M, cy * M
        self.yaw = yaw % 360
        self.count = 0

    def _to_world(self, x, y):
        a = math.radians(self.yaw)
        return (self.cx + (x * math.cos(a) - y * math.sin(a)) * M,
                self.cy + (x * math.sin(a) + y * math.cos(a)) * M)

    def box(self, mesh, x0, x1, y0, y1, z0, z1, piece_yaw=0, collide=True):
        """Ajusta la malla a la caja local [x0,x1]×[y0,y1]×[z0,z1] (m), girada piece_yaw (múltiplo de 90)."""
        if mesh is None:
            return None
        bb = mesh.get_bounding_box()
        lmin, lmax = bb.min, bb.max
        size = (max(1.0, lmax.x - lmin.x), max(1.0, lmax.y - lmin.y), max(1.0, lmax.z - lmin.z))
        center_l = ((lmin.x + lmax.x) / 2, (lmin.y + lmax.y) / 2, (lmin.z + lmax.z) / 2)
        world_yaw = (self.yaw + piece_yaw) % 360
        # Tamaño de la caja en los ejes del edificio; con la pieza girada 90/270 se cruzan X e Y.
        tx, ty, tz = (x1 - x0) * M, (y1 - y0) * M, (z1 - z0) * M
        if piece_yaw % 180 == 90:
            tx, ty = ty, tx
        scale = (tx / size[0], ty / size[1], tz / size[2])
        # Centro de la caja en el mundo menos el centro de la malla escalado y girado.
        wx, wy = self._to_world((x0 + x1) / 2, (y0 + y1) / 2)
        a = math.radians(world_yaw)
        cxs, cys, czs = center_l[0] * scale[0], center_l[1] * scale[1], center_l[2] * scale[2]
        ox = cxs * math.cos(a) - cys * math.sin(a)
        oy = cxs * math.sin(a) + cys * math.cos(a)
        location = unreal.Vector(wx - ox, wy - oy, (z0 + z1) / 2 * M - czs)
        actor = self.actors.spawn_actor_from_class(unreal.StaticMeshActor, location)
        self.count += 1
        actor.set_actor_label(f"{self.prefix}{self.name}_{self.count:02d}")
        actor.static_mesh_component.set_static_mesh(mesh)
        actor.set_actor_scale3d(unreal.Vector(*scale))
        actor.set_actor_rotation(unreal.Rotator(0, 0, world_yaw), False)
        if not collide:
            actor.set_actor_enable_collision(False)
        return actor

    # --- Piezas compuestas -------------------------------------------------------------------------------

    def wall_x(self, mesh, y, x0, x1, h, z0=0.0, t=0.3):
        """Pared a lo largo de X (frente o fondo), partida en tramos de ~4 m."""
        n = max(1, round((x1 - x0) / 4.0))
        step = (x1 - x0) / n
        for i in range(n):
            self.box(mesh, x0 + i * step, x0 + (i + 1) * step, y - t / 2, y + t / 2, z0, z0 + h, piece_yaw=90)

    def wall_y(self, mesh, x, y0, y1, h, z0=0.0, t=0.3):
        """Pared a lo largo de Y (laterales)."""
        n = max(1, round((y1 - y0) / 4.0))
        step = (y1 - y0) / n
        for i in range(n):
            self.box(mesh, x - t / 2, x + t / 2, y0 + i * step, y0 + (i + 1) * step, z0, z0 + h)

    def opening_x(self, mesh, x, y, w, h, z0=0.0, out=-1):
        """Puerta o ventana en una pared a lo largo de X, un poco por fuera para que se vea."""
        yy = y + out * 0.18
        self.box(mesh, x - w / 2, x + w / 2, yy - 0.06, yy + 0.06, z0, z0 + h, piece_yaw=90, collide=False)

    def opening_y(self, mesh, x, y, w, h, z0=0.0, out=-1):
        xx = x + out * 0.18
        self.box(mesh, xx - 0.06, xx + 0.06, y - w / 2, y + w / 2, z0, z0 + h, collide=False)

    def gable_roof(self, L, W, h_wall, rise, overhang=0.4, gable=None):
        """Tejado a dos aguas con la cumbrera a lo largo de X, en tramos, y hastiales de pared en los extremos."""
        roof = kit("SM_Roof_2")
        n = max(1, round((L + 2 * overhang) / 2.4))
        step = (L + 2 * overhang) / n
        for i in range(n):
            x0 = -L / 2 - overhang + i * step
            self.box(roof, x0, x0 + step, -W / 2 - overhang, W / 2 + overhang, h_wall - 0.15, h_wall + rise)
        if gable is not None:
            for x in (-L / 2, L / 2):
                self.box(gable, x - 0.15, x + 0.15, -W / 2, W / 2, h_wall, h_wall + rise * 0.85)

    def floor(self, L, W):
        self.box(kit("SM_Floor"), -L / 2, L / 2, -W / 2, W / 2, 0.0, 0.1)

    def pillar(self, x, y, h, size=0.3):
        self.box(kit("SM_Pillar_1"), x - size / 2, x + size / 2, y - size / 2, y + size / 2, 0.0, h)

    def prop(self, name, x, y, w, d, h, z0=0.0, piece_yaw=0, collide=True):
        self.box(kit(name, "Props"), x - w / 2, x + w / 2, y - d / 2, y + d / 2, z0, z0 + h, piece_yaw, collide)

    def closed_house(self, L, W, H, wall, rise, gable_wall=None):
        """Cuatro paredes, suelo y tejado. Frente en -Y."""
        self.floor(L, W)
        self.wall_x(wall, -W / 2, -L / 2, L / 2, H)
        self.wall_x(wall, W / 2, -L / 2, L / 2, H)
        self.wall_y(wall, -L / 2, -W / 2, W / 2, H)
        self.wall_y(wall, L / 2, -W / 2, W / 2, H)
        self.gable_roof(L, W, H, rise, gable=gable_wall or kit("SM_Roof_Wall_2"))


# --- Tipos de edificio --------------------------------------------------------------------------------------

def cabana_yeso(b):
    """Cabaña de yeso con entramado: 6 × 4 m, puerta en el centro y dos ventanas."""
    L, W, H = 6.0, 4.0, 3.0
    b.closed_house(L, W, H, kit("SM_Wall_Plaster_1"), 2.2)
    b.opening_x(kit("SM_Door_Wood"), 0.0, -W / 2, 1.1, 2.2)
    for x in (-1.9, 1.9):
        b.opening_x(kit("SM_Window_1"), x, -W / 2, 0.8, 1.3, z0=1.0)
    b.opening_y(kit("SM_Window_2"), L / 2, 0.0, 0.8, 1.1, z0=1.2, out=1)


def casa_piedra(b):
    """Casa de piedra con chimenea: 5 × 4 m, más baja y maciza."""
    L, W, H = 5.0, 4.0, 2.7
    b.closed_house(L, W, H, kit("SM_Wall_Stone_1"), 2.0)
    b.opening_x(kit("SM_Door_Wood"), -0.8, -W / 2, 1.0, 2.1)
    b.opening_x(kit("SM_Window_2"), 1.3, -W / 2, 0.8, 1.0, z0=1.1)
    b.box(kit("SM_Wall_Stone_9"), L / 2 - 1.2, L / 2 - 0.2, W / 2 - 1.0, W / 2, 0.0, H + 2.6)  # Chimenea


def casa_entramado(b):
    """Casa de entramado con postes vistos y tejadillo sobre la puerta: 7 × 4,5 m."""
    L, W, H = 7.0, 4.5, 3.2
    b.closed_house(L, W, H, kit("SM_Wall_Plaster_2"), 2.4)
    for x in (-L / 2, L / 2):
        for y in (-W / 2, W / 2):
            b.pillar(x, y, H, 0.35)
    b.opening_x(kit("SM_Door_Wood"), 1.5, -W / 2, 1.1, 2.3)
    b.opening_x(kit("SM_Window_1"), -1.5, -W / 2, 0.9, 1.4, z0=1.0)
    b.box(kit("SM_Cover"), 0.7, 2.3, -W / 2 - 0.9, -W / 2, 2.4, 2.75, piece_yaw=90)  # Tejadillo
    b.prop("SM_Barrel", -3.0, -W / 2 - 0.7, 0.7, 0.7, 1.0)


def casita_huerto(b):
    """Casita con zócalo de piedra y huerto vallado delante: 4,5 × 4 m."""
    L, W, H = 4.5, 4.0, 2.8
    b.floor(L, W)
    stone, plaster = kit("SM_Wall_Stone_7"), kit("SM_Wall_Plaster_3")
    for y in (-W / 2, W / 2):
        b.wall_x(stone, y, -L / 2, L / 2, 0.8, t=0.36)
        b.wall_x(plaster, y, -L / 2, L / 2, H - 0.8, z0=0.8)
    for x in (-L / 2, L / 2):
        b.wall_y(stone, x, -W / 2, W / 2, 0.8, t=0.36)
        b.wall_y(plaster, x, -W / 2, W / 2, H - 0.8, z0=0.8)
    b.gable_roof(L, W, H, 2.0, gable=kit("SM_Roof_Wall_2"))
    b.opening_x(kit("SM_Door_Wood"), 0.0, -W / 2, 1.0, 2.1)
    # Huerto vallado delante de la puerta, con un hueco para pasar.
    fence = kit("SM_Fence_2")
    b.box(fence, -L / 2, -0.7, -W / 2 - 3.0, -W / 2 - 2.9, 0.0, 0.9)
    b.box(fence, 0.7, L / 2, -W / 2 - 3.0, -W / 2 - 2.9, 0.0, 0.9)
    b.box(fence, -L / 2 - 0.05, -L / 2 + 0.05, -W / 2 - 3.0, -W / 2, 0.0, 0.9, piece_yaw=90)
    b.box(fence, L / 2 - 0.05, L / 2 + 0.05, -W / 2 - 3.0, -W / 2, 0.0, 0.9, piece_yaw=90)
    for x in (-1.5, -0.9, 1.2, 1.8):
        b.prop("SM_Pot", x, -W / 2 - 1.5, 0.3, 0.9, 0.4, collide=False)


def forja_abierta(b):
    """Forja: tres paredes de piedra, frente abierto con postes, tejado y una chimenea alta. 5 × 4 m."""
    L, W, H = 5.0, 4.0, 3.0
    b.floor(L, W)
    stone = kit("SM_Wall_Stone_1")
    b.wall_x(stone, W / 2, -L / 2, L / 2, H)
    b.wall_y(stone, -L / 2, -W / 2, W / 2, H)
    b.wall_y(stone, L / 2, -W / 2, W / 2, H)
    for x in (-L / 2 + 0.2, L / 2 - 0.2):
        b.pillar(x, -W / 2 + 0.2, H, 0.35)
    b.gable_roof(L, W, H, 1.8, gable=kit("SM_Roof_Wall_2"))
    b.box(kit("SM_Wall_Stone_9"), -L / 2 - 0.3, -L / 2 + 1.1, W / 2 - 1.4, W / 2 + 0.1, 0.0, H + 3.2)  # Chimenea
    b.prop("SM_Barrel", L / 2 - 0.7, -W / 2 - 0.8, 0.8, 0.8, 1.1)
    b.prop("SM_Wheel", L / 2 + 0.3, 0.8, 0.3, 1.2, 1.2, piece_yaw=90)


def taller_carpintero(b):
    """Taller de carpintería: cobertizo sobre cuatro postes, banco de trabajo y tablones apilados. 4 × 3 m."""
    L, W, H = 4.0, 3.0, 2.6
    for x in (-L / 2, L / 2):
        for y in (-W / 2, W / 2):
            b.pillar(x, y, H, 0.25)
    b.gable_roof(L, W, H, 1.2)
    # Mesa de trabajo de tablón: el SM_Bench del kit es un banco de sentarse, con respaldo.
    b.box(kit("SM_Plank_1"), -1.3, 1.3, -0.05, 0.65, 0.83, 0.95, piece_yaw=90)  # Macizo; el 5 es un marco hueco
    for x in (-1.15, 1.15):
        for y in (0.07, 0.53):
            b.pillar(x, y, 0.83, 0.12)
    plank = kit("SM_Plank_4")
    for i in range(3):
        b.box(plank, -L / 2 - 1.6, -L / 2 - 0.2, -0.6, 0.6, i * 0.12, i * 0.12 + 0.12)


def puesto_comerciante(b):
    """Puesto del comerciante: mostrador de tablón bajo un toldo, con barriles y vasijas. 4 × 2,5 m."""
    L, W, H = 4.0, 2.5, 2.4
    for x in (-L / 2, L / 2):
        for y in (-W / 2, W / 2):
            b.pillar(x, y, H, 0.2)
    b.box(kit("SM_Roof_5"), -L / 2 - 0.3, L / 2 + 0.3, -W / 2 - 0.4, W / 2 + 0.4, H - 0.1, H + 1.0)
    b.box(kit("SM_Plank_5"), -L / 2 + 0.2, L / 2 - 0.2, -W / 2 + 0.1, -W / 2 + 0.7, 0.0, 1.0, piece_yaw=90)
    for x in (-1.2, 0.0, 1.2):
        b.prop("SM_Pot", x, -W / 2 + 0.4, 0.3, 0.6, 0.3, z0=1.0, collide=False)
    b.prop("SM_Barrel", L / 2 + 0.6, 0.0, 0.7, 0.7, 1.0)
    b.prop("SM_Barrel", L / 2 + 0.6, 0.9, 0.7, 0.7, 1.0)


def almacen(b):
    """Almacén comunitario: cobertizo bajo de tablas con barriles delante. 2,5 × 2 m."""
    L, W, H = 2.5, 2.0, 2.0
    b.floor(L, W)
    wood = kit("SM_Wall_Half_1")
    b.wall_x(wood, W / 2, -L / 2, L / 2, H, t=0.12)
    b.wall_y(wood, -L / 2, -W / 2, W / 2, H, t=0.12)
    b.wall_y(wood, L / 2, -W / 2, W / 2, H, t=0.12)
    b.gable_roof(L, W, H, 0.9, overhang=0.3)
    b.prop("SM_Barrel", -0.6, -W / 2 - 0.5, 0.6, 0.6, 0.9)
    b.prop("SM_Barrel", 0.2, -W / 2 - 0.5, 0.6, 0.6, 0.9)


TYPES = {
    "cabana_yeso": cabana_yeso,
    "casa_piedra": casa_piedra,
    "casa_entramado": casa_entramado,
    "casita_huerto": casita_huerto,
    "forja": forja_abierta,
    "carpinteria": taller_carpintero,
    "comerciante": puesto_comerciante,
    "almacen": almacen,
}


def build(actors, prefix, kind, name, x, y, yaw):
    """Construye un edificio del tipo pedido con el frente mirando hacia yaw (0 = hacia -Y del mundo)."""
    b = Builder(actors, prefix, name, x, y, yaw)
    TYPES[kind](b)
    return b.count
