"""Modelos de terceros (Megascans, Megaplants, Fab) que viste la zona de pruebas. PROVISIONAL hasta el hito 15.

Los assets NO se suben al repositorio (licencia de Fab): cada equipo los añade desde su cuenta de Fab
y create_test_zone.py los usa si están en el proyecto. Si una ruta está vacía o el asset no existe,
se usa la forma gris de siempre, así que el script funciona con o sin ellos.

Cada entrada es una ruta de objeto («/Game/...») o solo el nombre del asset, que se busca en ROOTS.
Para ver qué hay importado: Tools/Editor/list_zone_assets.py.
"""

# Carpetas de Content donde Fab deja los assets de terceros (todas en .gitignore).
ROOTS = ["/Game/Fab", "/Game/Megascans", "/Game/Megaplant_Library", "/Game/Megaplants", "/Game/Quixel"]

# Mallas estáticas por papel en el mapa. Las listas permiten variar (se elige una al azar con semilla fija).
MESHES = {
    "house": [],        # Casa del pueblo (sustituye cubo + tejado)
    "pine": [           # Pino T1 del bosquecillo (Norway Spruce de Megaplants, malla esquelética)
        "Tree_Norway_Spruce_01_A", "Tree_Norway_Spruce_01_B", "Tree_Norway_Spruce_01_C", "Tree_Norway_Spruce_01_D",
    ],
    "oak": [            # Roble T2 al pie de la montaña alta (English Oak de Megaplants, malla esquelética)
        "Tree_English_Oak_Forest_01_A", "Tree_English_Oak_Forest_01_B",
        "Tree_English_Oak_Forest_01_C", "Tree_English_Oak_Forest_01_D",
    ],
    "mountain": [],     # Roca o acantilado grande, escalado al tamaño de cada montaña
    "rock": [],         # Rocas sueltas y vetas de mineral
    "grass": ["SM_rbojr_VarA", "SM_rbojr_VarB", "SM_rbojr_VarC"],  # Matas de hierba (Megascans Grass Clumps)
}

# Materiales de superficie (Megascans). TILE_M = metros que cubre una repetición de la textura.
MATERIALS = {
    "ground": "",       # Hierba: suelo general
    "forest": "",       # Suelo de bosque: bosquecillo
    "path": "",         # Tierra o camino: plaza del pueblo y campamento
}
TILE_M = 4.0

