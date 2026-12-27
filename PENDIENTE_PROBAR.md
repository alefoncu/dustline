# Rama interfaz-plan: pendiente de compilar y probar

Estos cambios se escribieron sin Unreal Engine a mano: **nada está compilado ni probado**.

## Al volver (con el SSD)
1. `git fetch && git checkout interfaz-plan`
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
4. Si todo va bien, fusionar en `main`.

## Sin hacer
- Encuadre y paneles más bajos en el Taller (necesita verse).
- Mando completo en Taller y Ajustes.
- Luz de relleno del coche al conducir.
- Contraste y tamaño mínimo de texto.
