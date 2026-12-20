"""Modelos de terceros (Megascans, Megaplants, Fab) que viste la zona de pruebas. PROVISIONAL hasta el hito 15.

Los assets NO se suben al repositorio (licencia de Fab): cada equipo los añade desde su cuenta de Fab
y create_test_zone.py los usa si están en el proyecto. Si una ruta está vacía o el asset no existe,
se usa la forma gris de siempre, así que el script funciona con o sin ellos.

Cada entrada es una ruta de objeto («/Game/...») o solo el nombre del asset, que se busca en ROOTS.
Para ver qué hay importado: Tools/Editor/list_zone_assets.py.
"""

# Carpetas de Content donde Fab deja los assets de terceros (todas en .gitignore).
ROOTS = ["/Game/Fab", "/Game/Megascans", "/Game/Megaplant_Library", "/Game/Megaplants", "/Game/Quixel", "/Game/Medieval"]

# Mallas estáticas por papel en el mapa. Las listas permiten variar (se elige una al azar con semilla fija).
MESHES = {
    # Las casas se montan con el pack Modular Medieval House (zone_buildings.py), no con una malla entera.
    "pine": [           # Pino T1 del bosquecillo (Norway Spruce de Megaplants, malla esquelética)
        "Tree_Norway_Spruce_01_A", "Tree_Norway_Spruce_01_B", "Tree_Norway_Spruce_01_C", "Tree_Norway_Spruce_01_D",
    ],
    "oak": [            # Roble T2 al pie de la montaña alta (English Oak de Megaplants, malla esquelética)
        "Tree_English_Oak_Forest_01_A", "Tree_English_Oak_Forest_01_B",
        "Tree_English_Oak_Forest_01_C", "Tree_English_Oak_Forest_01_D",
    ],
    "ash": [            # Fresno europeo (European Ash de Megaplants, 20 dic): árbol principal de las arboledas
        "Tree_European_Ash_01_A", "Tree_European_Ash_01_B", "Tree_European_Ash_01_C", "Tree_European_Ash_01_D",
        "Tree_European_Ash_01_E", "Tree_European_Ash_01_F", "Tree_European_Ash_01_G",
    ],
    "mountain": [       # Rocas redondeadas de Megascans, escaladas a decenas de metros, que forman cada montaña
        "tbiwO_tier_0", "SM_wfcpbds_tier_0", "pkjsG_tier_0",
    ],
    "cliff": [          # Acantilados de Megascans: cerco de la zona, con la cara hacia dentro (abiertos por detrás)
        "veqnci0db_tier_0", "vefkehbva_tier_0", "uchoab3fa_tier_0", "uchwaffda_tier_0",
    ],
    "rock": [           # Rocas sueltas y vetas de mineral (Megascans)
        "SM_wfcpbds_tier_0", "tbiwO_tier_0", "pkjsG_tier_0", "vixtbbtdw_tier_0",
    ],
    "path_tile": ["vbhsfesga_tier_0"],  # Losas del camino de piedra (Megascans Rocky Forest Path)
    "grass": ["SM_rbojr_VarA", "SM_rbojr_VarB", "SM_rbojr_VarC", "SM_Grass_1"],  # Matas de hierba
}

# Hacia dónde mira la cara de cada acantilado, en grados en el espacio de la malla (0 = +X). Si falta, el script
# lo calcula solo; apuntarlo aquí solo si el cálculo no acierta.
CLIFF_FACE_YAW = {}

# Materiales de superficie (Megascans). TILE_M = metros que cubre una repetición de la textura.
MATERIALS = {
    "ground": "",       # Hierba: suelo general
    "forest": "",       # Suelo de bosque: bosquecillo
    "path": "",         # Tierra o camino: plaza del pueblo y campamento
}
TILE_M = 4.0

