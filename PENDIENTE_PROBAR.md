# Interfaz nueva: pendiente de compilar y probar

El plan completo está en [docs/interfaz/Plan_de_accion.md](docs/interfaz/Plan_de_accion.md).

Estos cambios se escribieron sin Unreal Engine a mano: **nada está compilado ni probado**.

## Al volver (con el SSD)
1. `git checkout main && git pull`
2. `tools/ship_fast.sh` y arreglar lo que no compile.
3. Probar:
   - Con manejo realista: el teclado acelera y gira.
   - Manejo fácil en barro y cuesta: presión, bloqueo y reductora entran y salen sin parpadear.
   - Cabrestante con una sola tecla: engancha, recoge y suelta.
   - La flecha del destino apunta bien al girar la cámara.
   - Un solo aviso: vuelco, atasco, vadeo, descubrimiento.
   - Menú y pausa: un solo botón amarillo; el coche se ve entero.
   - Mapa: clic = ir ahí; arrastrar no pone marca; no sale estirado.
   - Taller: 4 grupos, cambiar de coche dentro, coche que no tapa el panel.
   - Ajustes: las tres pestañas; pasar de Fácil a Realista.
   - Cambiar de app pausa la partida.
## Mando en Taller y Ajustes (nuevo, `DustlinePadNav.cpp`)
- Cruceta o stick izquierdo: moverse (marco amarillo). A: pulsar. B: atrás. LB/RB: pestaña o categoría. Stick derecho: girar y acercar el coche.
- Comprobar: la primera pulsación solo enseña el marco; una sola A = una sola acción (también después de haber usado el ratón);
  las tarjetas se desplazan solas y enseñan la vista previa; los deslizadores se mueven y guardan; el ratón sigue funcionando igual.
- Si no compila, lo más dudoso es `SButton::SimulateClick` y `SScrollBox::ScrollDescendantIntoView`.

## A ojo (valores puestos sin ver la imagen)
- Coche al conducir, de día, nublado y de noche: que no salga negro ni parezca que brilla (`DriveFill` en `DustlineCar.h`).
- Taller: el coche centrado en el hueco que dejan las tarjetas y el panel (el 300 de `UpdateGarageCamera`).

## Sin hacer
- Paneles más bajos y que la hierba no tape el coche en el Taller.
- Mirar en pantalla los colores de cuentarrevoluciones, minimapa, mapa y silueta de daños (ahora más saturados).
