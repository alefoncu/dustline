# Dustline · Plan de acción de interfaz (26 dic 2026)

**Estado (27 dic):** el código ya está en `main`, **sin compilar ni probar** (el SSD no estaba). `[x]` hecho en el código · `[~]` a medias · `[ ]` pendiente.
**Decidido:** se quitan el lastre y el turbo manual; en manejo fácil, presión, bloqueo, reductora y cabrestante van solos.

**Diagnóstico:** nota media 4,9/10 en 20 críticos. La base visual gusta; sobra información y todo grita igual.
**Regla nueva:** en pantalla solo lo que sirve *ahora*. Una acción principal por pantalla y un solo aviso a la vez.

Maquetas: https://claude.ai/artifact/Fb9trsANohQ24AyqfXtKQX (privadas) · Informes completos: [Informes_20_criticos.md](Informes_20_criticos.md) (las capturas no están en el repositorio)

## Cómo ejecutarlo con el SSD
Lo que queda es compilar, arreglar y probar. Con el SSD conectado:

1. Ir a la copia del SSD y traer los cambios (si `git status` enseña cambios locales, no borrarlos):
   ```bash
   cd /Volumes/SSD/Dustline-UE && git status && git pull
   ```
2. Compilar e instalar, arreglando los errores que salgan:
   ```bash
   tools/ship_fast.sh "Compilar la interfaz nueva"
   ```
3. Si el coche o las luces se ven raros tras el envío rápido, empaquetar entero: `tools/ship.sh "mensaje"`.
4. Probar la lista de [PENDIENTE_PROBAR.md](../../PENDIENTE_PROBAR.md) y completar las casillas `[~]` y `[ ]` de abajo.

A Claude Code basta con pedirle: «ejecuta docs/interfaz/Plan_de_accion.md».

La versión anterior a la interfaz nueva queda en la etiqueta `antes-interfaz`.

## Objetivos medibles
| Zona | Hoy | Meta |
|---|---|---|
| Elementos fijos al conducir | ~15 | 3 (velocidad, minimapa, destino) |
| Categorías del Taller | 14 | 4 |
| Teclas de conducción reasignables | 19 | ~8 |
| Datos en la pausa | 8 | 0 |
| Canales de aviso | 5 | 1 |

## Fase 0 · Fallos (primero, todos pequeños)
Los seis primeros los he comprobado en el código; ninguno probado jugando.
- [x] **Con «Manejo arcade» apagado el teclado no acelera ni gira**: el `else` quedó dentro de un comentario (`DustlineCarDrive.cpp:1487`).
- [x] ABS y control de tracción no hacen nada con arcade activado (`DustlineCarDrive.cpp:1234`).
- [x] Mando: cruceta → con el mapa abierto cambia de destino **y** abre el Taller (`:1245` y `:1680`).
- [x] El aviso de vadeo («sin soltar el acelerador») no se oculta con el motor parado o roto (`DustlineCarState.cpp:121-126`).
- [x] El menú anuncia «Esc · Ajustes y pausa» y Esc no hace nada (`DustlineMenu.cpp:631`).
- [x] No hay pausa al cambiar de app (no encontré ningún gestor de foco).
- [x] El mapa sale estirado en horizontal (captura 15).
- [x] Dos botones amarillos a la vez en menú y pausa: no se sabe qué hará Intro.
- [x] En la pausa, «Menú principal» queda pisado por las ayudas de teclas (captura 07).
- [x] Rojos y ámbar salen lavados: están definidos en color lineal (según el crítico de sistema visual; sin comprobar). — *corregidos en el código en toda la interfaz; falta verlo en pantalla*

## Fase 1 · HUD y avisos (el mayor impacto)
- [x] Fijo: velocidad + marcha, minimapa, destino con flecha y distancia.
- [x] Quitar: brújula, nombre del coche, clima/temperatura/altitud, «PARADO/LLANO», superficie, RPM, turbo, barra de 7 atajos.
- [x] Solo cuando importe: inclinómetro (escora alta), chapa (tras un golpe).
- [x] Un único aviso arriba al centro, por prioridad: motor/volcado > vuelco/caída > atascado > terreno > información. Título de 1-2 palabras y una tecla.
- [x] Primera ayuda: «WASD conducir · Esc pausa»; desaparece al arrancar.

## Fase 2 · Menú y pausa
- [x] Menú: logo pequeño, **Conducir** grande, Taller, y Ajustes/Salir discretos. Coche entero y visible, con «‹ Clase G ›». — *falta comprobar que el coche se vea entero*
- [x] Fuera: lema, «Explorado», barras de potencia/peso, contador 1/7, versión, ayudas de teclas.
- [x] Pausa: Seguir, Taller, Mapa, Ajustes, Salir. Sin fichas de datos ni «Menú principal».
- [x] El cambio de coche pasa al Taller. «Listo» en el Taller siempre devuelve a conducir.
- [x] Mapa: un solo destino; clic en un punto = ir allí; una línea de ayuda.

## Fase 3 · Taller
- [x] 4 grupos: **Ruedas** (tamaño, neumático, llanta) · **Pintura** (color, acabado) · **Accesorios** (defensas, capó, luces, baca, snorkel) · **Motor** (motor con turbo, suspensión, tracción).
- [x] Abrir en Ruedas, con el coche entero (sin rayos X). Delantera y trasera por separado.
- [x] Tarjetas: nombre grande + 4 palabras como mucho + «Puesto». Sin párrafos ni tarjetas «Original» duplicadas. — *sin párrafos ni duplicadas*
- [x] Ocultar lo que no aplica (turbo en eléctrico, pestañas vacías).
- [~] Coche protagonista: paneles bajos, encuadre completo, sin hierba tapando. — *encuadre ajustado y más luz al conducir, a ciegas; falta verlo y lo de la hierba*

## Fase 4 · Ajustes y automatismos
- [x] Una página: Conducción (Fácil/Realista), Imagen (Fluida/Bonita), Pantalla completa, Sonido, Indicadores, Unidades. Resto en «Controles» y «Avanzado».
- [x] En Fácil: presión de neumáticos, bloqueo y reductora automáticos; cabrestante con una sola tecla.

## Fase 5 · Mando y accesibilidad
- [x] Taller y Ajustes completos con mando; B/Esc = atrás en todas partes. — *escrito, sin probar con un mando*
- [x] Un interruptor «Reducir movimiento». Estados que no dependan solo del color. Texto mínimo legible. — *el texto ya tenía un mínimo de 17 en el código; falta verlo en pantalla*

## Qué descartar (decisión tuya)
| Función | Propuesta | Qué se pierde |
|---|---|---|
| Lastre de chasis | **Eliminar** | Ajustar el peso a mano |
| Brújula superior | **Eliminar** | Rumbo en grados |
| RPM, deriva, temperatura, altitud | **Eliminar** | Telemetría |
| Turbo manual (Mayús) | **Eliminar** | Un botón de empuje |
| Pestaña «Acerca de» | Mover a Avanzado | Nada (los créditos se conservan) |
| Presión, reductora, bloqueo | Automatizar | Control fino (queda en Realista) |
| Cabrestante (F, V, X) | Una sola tecla | Soltar cable a mano |
| Cambio manual, tracción 2WD | Esconder en Avanzado | Visibilidad |
| Turbo, acabado, llantas como categorías | Fusionar | Nada |

No tocar: Intro lleva a conducir desde el menú, vista previa de piezas en vivo, cambios gratis, destino automático, clima vivo, estilo (negro + amarillo, tipografía condensada).

## Aparte de la interfaz
Visto en las capturas: conduciendo, el coche es casi una silueta negra. Conviene darle luz de relleno.

## Alcance de la revisión
Los críticos revisaron 30 capturas de la app instalada (10 dic) y el código; no jugaron. Los avisos de las capturas 12-14 están forzados a la vez por el banco de pruebas. El mando no se probó con un mando real. Pantalla de remapeo y tarjeta de descubrimiento quedaron sin capturar. Las maquetas usan Barlow Condensed en lugar de la fuente del juego.
