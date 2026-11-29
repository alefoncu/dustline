# Créditos y licencias de recursos

Todos los recursos de terceros usados son de dominio público (**CC0**):

- **Kenney – Car Kit 3.1** (carrocerías de los coches): https://kenney.nl/assets/car-kit — CC0.
- **Kenney – Impact Sounds 1.0** (grabaciones de golpes para los choques; `Content/Data/impacts.bin`, generado con `tools/make_impacts.py`): https://kenney.nl/assets/impact-sounds — CC0.
- **ambientCG** (texturas PBR del terreno): Grass004, Ground071, Ground106, Ground080, Rock058, Snow014 — https://ambientcg.com — CC0.
- **Poly Haven** (modelos y texturas de vegetación y rocas): rock_09, rock_07, stone_01, boulder_01, dead_tree_trunk, tree_stump_01, shrub_03, shrub_04, fir_sapling, fir_sapling_medium — https://polyhaven.com — CC0.

El resto (código, generadores de mallas, árboles, ruedas, motor, materiales y scripts) es propio.

## Interfaz

- Tipografía: se carga en tiempo de ejecución la fuente del sistema (SF de macOS, `/System/Library/Fonts`); no se incluye en este repositorio. Si no existe, se usa Roboto de Unreal Engine.
- Icono de la aplicación: diseño propio generado por código (`tools/make_icon.py`).
