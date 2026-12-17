"""Modelos de terceros (Megascans, Megaplants, Fab) que viste la zona de pruebas. PROVISIONAL hasta el hito 15.

Los assets NO se suben al repositorio (licencia de Fab): cada equipo los añade desde su cuenta de Fab
y create_test_zone.py los usa si están en el proyecto. Si una ruta está vacía o el asset no existe,
se usa la forma gris de siempre, así que el script funciona con o sin ellos.

Rutas de objeto de Unreal («/Game/...»). Para ver qué hay importado: Tools/Editor/list_zone_assets.py.
"""

# Mallas estáticas por papel en el mapa. Las listas permiten variar (se elige una al azar con semilla fija).
MESHES = {
    "house": [],        # Casa del pueblo (sustituye cubo + tejado)
    "pine": [],         # Pino T1 del bosquecillo (Norway Spruce de Megaplants)
    "oak": [],          # Roble T2 al pie de la montaña alta (English Oak de Megaplants)
    "mountain": [],     # Roca o acantilado grande, escalado al tamaño de cada montaña
    "rock": [],         # Rocas sueltas y vetas de mineral
}

# Materiales de superficie (Megascans). TILE_M = metros que cubre una repetición de la textura.
MATERIALS = {
    "ground": "",       # Hierba: suelo general
    "forest": "",       # Suelo de bosque: bosquecillo
    "path": "",         # Tierra o camino: plaza del pueblo y campamento
}
TILE_M = 4.0

