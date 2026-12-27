# Dustline · 20 informes de interfaz (26 dic 2026)

Capturas en `capturas/`. Sin editar: salida de cada crítico.

## primeros-10s · 6/10

Conducir está a una tecla: carga de unos 2,7 s (tope 8 s, sin contar el arranque del motor, que no he medido), Intro y un fundido de menos de 1 s. El problema es que el menú enseña demasiado antes de la acción, la selección es ambigua y, ya en el juego, nadie dice con qué teclas se conduce.

### Hallazgos
- **[alta · S] Primeros segundos al volante (HUD)** — La barra de ayuda enseña 7 teclas avanzadas (pausa, taller, cámara, enderezar, presión, cabrestante, mapa) y ninguna de conducir. Un usuario nuevo no ve W A S D en el menú ni en el HUD, y la barra se va a los 11 s.
  - Propuesta: La primera ayuda debe ser grande y corta: «W A S D conducir · Espacio freno · Esc pausa» (con mando: RT, LT y stick). Quitarla al moverse el coche. Presión y cabrestante, solo cuando haya atasco.
  - Evidencia: 08_hud_parado.jpg; DustlineMenu.cpp:1058-1061
- **[alta · S] Menú principal** — Se ven dos botones amarillos iguales (Conducir y Taller) y no se sabe cuál está elegido. Conducir está siempre encendido; con el ratón sobre Taller, Intro lanza Conducir; la primera pulsación de ↓ no cambia nada visible porque el foco salta a Conducir.
  - Propuesta: Un solo resalte: el foco empieza en Conducir y se mueve con teclado, mando y ratón. Conducir se distingue por tamaño (bastante más alto), y los demás botones son pequeños y apagados.
  - Evidencia: 02_menu_principal.jpg; DustlineUI.cpp:475-478; DustlineMenu.cpp:537-548, 591-592
- **[media · S] Menú principal** — El pie anuncia «Esc · Ajustes y pausa», pero Esc en el menú principal no hace nada.
  - Propuesta: Borrar esa ayuda; Ajustes ya es un botón.
  - Evidencia: DustlineMenu.cpp:631 frente a OnEscape, 518-527 (Main cae en default: break)
- **[media · S] Menú principal** — Antes del primer botón hay cuatro capas de texto: etiqueta de género, logo a 188 pt, lema y «Explorado 4 de 10 · km». «Conducir» empieza por debajo de la mitad de la pantalla y el logo manda más que la acción.
  - Propuesta: Quitar etiqueta, lema y estadísticas (ya están en la pausa). Logo a la mitad. Conducir como elemento principal; debajo Taller, y Ajustes y Salir como enlaces pequeños.
  - Evidencia: 02_menu_principal.jpg; DustlineMenu.cpp:583-589
- **[media · S] Menú principal (ficha del vehículo)** — La ficha compite con Conducir: nombre a 96 pt, motor, tres barras con cifras (CV, km/h, kg), «1 / 7» y además 7 marcas de posición. Es información de taller en la puerta de entrada.
  - Propuesta: Dejar solo «‹ Clase G ›» bajo el coche. Cifras y barras, al Taller. Quitar «1 / 7» o las marcas.
  - Evidencia: 02_menu_principal.jpg; DustlineMenu.cpp:598-618
- **[media · M] Menú principal (escena)** — El coche, que es lo que se elige con ← →, queda tapado por el logo, los botones y la ficha; solo asoma un trozo oscuro en el centro.
  - Propuesta: Encuadrar el coche entero y bien iluminado en los dos tercios derechos, con el menú en una columna estrecha a la izquierda.
  - Evidencia: 02_menu_principal.jpg; DustlineMenu.cpp:624-630 (degradados y ficha a la derecha)

### Recortes
- **eliminar** · Etiqueta «Off-road · Mundo abierto» y lema: Se lee antes que la acción y no ayuda a decidir nada.
- **eliminar** · «Explorado X de 10 · km» en el menú: La pausa ya lo muestra (DustlineMenu.cpp:701-707).
- **ocultar** · Barras de potencia, velocidad y peso, y motor, en la ficha: Solo interesan al personalizar; dejarlas en el Taller.
- **eliminar** · Pie de ayudas de teclado del menú: Los botones se entienden solos y la ayuda de Esc es falsa.
- **ocultar** · «Versión 0.3 · Unreal Engine 5.8»: Pasarlo a Ajustes > Acerca.
- **ocultar** · Botón Salir: En Mac existe Cmd+Q; como mucho, un enlace pequeño (mantenerlo visible para quien juegue con mando).
- **mantener** · Consejos de la carga: No estorban, pero el primero debería ser cómo conducir: hoy todos son de funciones secundarias.

### Conservar
- Carga limpia: logo, barra, porcentaje y un consejo; se retira sola (mínimo 2,2 s, tope 8 s).
- Intro o A del mando conducen directamente desde el menú, sin submenús ni elegir mapa o modo.
- Conducir como primera opción, en amarillo y con texto grande.
- Menú sobre la escena viva y cambio de coche con ← → sin salir de la pantalla.
- El estilo visual (tipografía condensada inclinada, amarillo sobre oscuro): es legible y con carácter.

## menu-jerarquia · 5/10

El menú tiene un buen esqueleto (Conducir primero, coche detrás), pero el logo de 188 pt y la ficha con nombre de 96 pt pesan mucho más que la acción y tapan el coche, que debería ser el protagonista. Con tres ajustes queda claro de un vistazo: coche visible, selector simple «‹ Clase G ›» y Conducir como único botón destacado.

### Hallazgos
- **[alta · M] Menú principal** — El coche, que es lo que se está eligiendo, apenas se ve: el logo tapa su parte izquierda y la ficha la derecha. Entre los botones y la ficha queda un hueco de unos 230 px.
  - Propuesta: Dejar libre el centro y la derecha: sustituir la ficha alta por un selector compacto abajo a la derecha, bajo el coche, y encoger el logo. Ajustar después el desplazamiento de cámara del escaparate (hoy 0.30) para que el coche caiga entero en la zona libre.
  - Evidencia: 02_menu_principal.jpg; DustlineGarage.cpp, UpdateGarageCamera, bloque bShowcase (Shift = 0.30*d*tan) y DustlineMenu.cpp BuildMain (Card con HAlign_Right)
- **[alta · S] Menú principal: ficha del vehículo** — La ficha da demasiados datos y compite con Conducir: etiqueta «VEHÍCULO», «1 / 7», nombre a 96 pt (el doble que los botones), motor, tres barras con cifras, flechas y 7 marcas de página. La potencia sale dos veces (130 kW y 174 CV) y «Ligereza» muestra kg al revés (más barra = menos kg).
  - Propuesta: Dejar solo «‹  CLASE G  ›» y, como mucho, una línea pequeña con el motor. Quitar la etiqueta, el contador (las 7 marcas bastan) y las tres barras; las cifras ya están en el Taller.
  - Evidencia: 02_menu_principal.jpg; 16_taller_motor.jpg (mismas cifras); DustlineMenu.cpp BuildMain, construcción de Card
- **[alta · S] Menú principal: cabecera** — Antes del primer botón hay cuatro elementos: etiqueta «Off-road · Mundo abierto», logo a 188 pt, eslogan y «Explorado 4 de 10 · 6,8 km». El logo domina la pantalla (botones a 46 pt).
  - Propuesta: Quitar etiqueta y eslogan, reducir el logo a unos 96-110 pt arriba a la izquierda y quitar la línea de progreso (la pausa ya muestra lo explorado).
  - Evidencia: 02_menu_principal.jpg; 07_pausa.jpg; DustlineMenu.cpp BuildMain, primeras ranuras de Stack
- **[alta · S] Menú principal (y pausa)** — Puede haber dos botones amarillos idénticos (Conducir y Taller): el primario siempre va relleno y el enfocado o bajo el ratón usa el mismo relleno. No se sabe qué hará Intro; con el ratón encima de Taller, Intro sigue conduciendo.
  - Propuesta: Hacer Conducir claramente mayor (tamaño 64 frente a 34 del resto) y único con relleno. El foco de los demás, con borde o barra amarilla y sin relleno; o que el primario se apague cuando el foco esté en otro.
  - Evidencia: 02_menu_principal.jpg (Taller relleno pese a bPrim=false, presumiblemente por el cursor; no visible en la captura); DustlineUI.cpp:472-488; DustlineMenu.cpp:478 (hover) y 546 (Activate usa 0 si el foco es -1)
- **[media · S] Menú principal: botones** — Cuatro barras grandes de igual tamaño, numeradas 01-04, dan a «Salir» y «Ajustes» el mismo peso que a jugar. Los números no sirven: las teclas numéricas no activan el menú.
  - Propuesta: Dos niveles: Conducir grande y Taller mediano; Ajustes y Salir como enlaces pequeños en una fila. Quitar la numeración y los «›».
  - Evidencia: 02_menu_principal.jpg; DustlineMenu.cpp BuildMain (Item 01-04, todos 560 x 46); DustlineCarDrive.cpp:1696-1700 (sin atajos numéricos)
- **[media · S] Menú principal: pie** — «Esc · Ajustes y pausa» es falso en esta pantalla: Esc no hace nada en el menú principal. Además hay cuatro pistas de teclas y, a la derecha, la versión y «Unreal Engine 5.8», que no interesan al jugador.
  - Propuesta: Quitar la pista de Esc, «Intro» y «↑↓» (son evidentes); si se quiere, dejar «← →» junto al selector de coche. Mover versión y motor a Ajustes > Acerca.
  - Evidencia: 02_menu_principal.jpg; DustlineMenu.cpp, OnEscape (EScreen::Main cae en default: break) y pie de BuildMain; DustlineCarDrive.cpp:1679
- **[media · S] Menú principal: cambiar de coche** — Las flechas «<» «>» son pequeñas y están al fondo de la ficha, lejos del nombre y del coche. No se sabe qué otros coches hay sin ir pasando uno a uno.
  - Propuesta: Flechas grandes a ambos lados del nombre («‹ CLASE G ›»), pegadas al coche, con las 7 marcas debajo y clicables para saltar directamente a cada modelo. Mantener ← → y la cruceta.
  - Evidencia: 02_menu_principal.jpg; DustlineMenu.cpp BuildMain (Dots no interactivos, botones EBtn::Round al final de Card) y StepCar

### Recortes
- **eliminar** · Barras de Potencia, Velocidad máx. y Ligereza en el menú: Repiten lo del Taller y no hacen falta para elegir coche y salir a conducir.
- **eliminar** · Etiqueta «Off-road · Mundo abierto» y eslogan: Texto decorativo que retrasa la llegada a Conducir.
- **ocultar** · «Explorado X de Y · km recorridos» en el menú: La exploración ya sale en la pausa; si se quiere, también puede ir en el mapa.
- **fusionar** · Versión y «Unreal Engine 5.8»: Su sitio es Ajustes > Acerca.
- **ocultar** · Barra de pistas de teclado: Solo aporta «← →» junto al selector; la de Esc es errónea.
- **eliminar** · Contador «1 / 7» y etiqueta «VEHÍCULO»: Las marcas de página y el nombre ya lo dicen.
- **ocultar** · Botón «Salir»: Pasarlo a enlace pequeño; en Mac también está Cmd+Q.
- **mantener** · Cambio de coche desde el menú principal: Encaja con la idea de cambiar de coche cuando se quiera, sin compras.

### Conservar
- «Conducir» como primera opción, en amarillo y activable con Intro directamente al abrir
- Coche 3D real como fondo vivo del menú, con actualización al instante al cambiar de modelo
- Cambio de coche con ← → o cruceta, que guarda la elección automáticamente, sin pantalla intermedia
- Solo cuatro destinos (Conducir, Taller, Ajustes, Salir): no añadir más
- Identidad visual (amarillo, tipografía condensada inclinada, degradado oscuro a la izquierda), que se lee muy bien

## hud-jerarquia · 5/10

Conduciendo en normal hay unos 15 elementos fijos, varios repiten lo mismo (rumbo, inclinación, estado) y algunos se pisan. Fijos deberían ser solo velocidad, marcha, minimapa y distancia al objetivo; el resto, solo cuando importa y en un único hueco central.

### Hallazgos
- **[critica · S] HUD abajo izquierda (panel de estado)** — Es el segundo bloque más grande de la pantalla y está siempre visible: inclinómetro, «PARADO/AGARRE FIRME» a 58 pt, superficie, «LLANO», deriva y ayudas. En llano y parado no dice nada útil, y compite con la velocidad.
  - Propuesta: Ocultarlo en condiciones normales. Mostrar solo el inclinómetro (con los grados) cuando la escora supere unos 12° o la pendiente unos 10°. Quitar el texto de estado gigante, la superficie, «LLANO» y «DERIVA»; el derrape ya lo marcan los bordes naranjas. Dejar BLOQUEO, REDUCTORA y PRESIÓN como iconos pequeños junto a la marcha, solo si están activos; quitar ABS, TC, ESC y SUELO BATIDO.
  - Evidencia: 08_hud_parado («PARADO / HIERBA / LLANO / 4°»), 09 (DERIVA tapada); DustlineMenu.cpp:951-995 (StateW sin condición de visibilidad)
- **[alta · M] HUD avisos (atasco, vuelco, terreno, calado)** — Un mismo suceso se anuncia en dos o tres sitios a la vez. Atascado sale en el texto de estado y en un panel de dos líneas; el vuelco, en la banda, el inclinómetro y «AL LÍMITE». La banda (terreno), el panel de atasco y el rótulo rojo son independientes y pueden coincidir, por ejemplo barro con atasco, o vadeo con motor hidrobloqueado.
  - Propuesta: Un único hueco de aviso arriba al centro con prioridad: volcado o motor > vuelco o caída > atascado > terreno. Título de 2-3 palabras y una sola acción con tecla («ATASCADO · B bloqueo · R»). Quitar las frases explicativas («el suelo agarra hasta unos 30°», «Escora 35° de 46°»).
  - Evidencia: 11_hud_atascado (ATASCADO dos veces más PENDIENTE FUERTE); 10_hud_riesgo_vuelco; DustlineMenu.cpp:895, 910, 1024; DustlineCarState.cpp:104-112 (el aviso de terreno solo se suprime si está volcado o en el aire)
- **[alta · S] HUD avisos breves (arriba derecha)** — El toast se pinta encima del minimapa y llega a la brújula y a la banda de aviso. Sus textos son párrafos que no se leen conduciendo.
  - Propuesta: Acortar a menos de 30 caracteres («PRESIÓN BAJA», «CABLE 24 M · V recoger») y colocarlo abajo al centro, o dentro del hueco único de avisos. Ancho máximo de unos 400.
  - Evidencia: 12_hud_barro_y_toast y 14_hud_cabrestante (minimapa tapado; los textos son reales, DustlineCarDrive.cpp:1509 y DustlineWinch.cpp:49); DustlineMenu.cpp:1064 (ancho 640), posición Top 66 frente a minimapa Top 150
- **[alta · S] HUD abajo (barra de atajos)** — La barra de 7 atajos se superpone al panel de estado y a las RPM. Vuelve a salir 11 s cada vez que se reanuda la partida.
  - Propuesta: Mostrarla solo en las primeras sesiones, con 3 teclas (Esc, R, M). El resto ya está en Controles. Las teclas de recuperación aparecen dentro del aviso cuando hacen falta.
  - Evidencia: 09 y 10 (tapa «DERIVA 13°» y las RPM); DustlineMenu.cpp:503, 509 (RestartHintTimer), 1057-1062
- **[alta · S] HUD arriba (brújula, objetivo, minimapa, clima)** — La dirección al objetivo se da cuatro veces: brújula, rombo en el minimapa, tarjeta y el propio minimapa giratorio. Además hay clima, temperatura y altitud fijos, y una etiqueta «CLASE G» amarilla muy llamativa que el jugador ya sabe.
  - Propuesta: Quitar CLASE G, la franja de clima, temperatura y altitud (llevarla al mapa o la pausa) y la brújula. Juntar el objetivo bajo el minimapa en una línea («RÍO · 420 m»), sin ETA ni «A RUMBO: ARRANCA». El rombo pegado al borde del minimapa ya orienta.
  - Evidencia: 08_hud_parado; DustlineMenu.cpp:1003-1010, 1030, 1033, 1037-1053
- **[media · S] HUD abajo derecha (velocímetro)** — La cifra de velocidad funciona, pero la rodean RPM numéricas, barra de revoluciones, barra de turbo con rótulo y una caja de marcha amarilla de 112 px que llama más que casi todo, incluso en cambio automático.
  - Propuesta: Dejar la velocidad, la marcha en una caja de la mitad (sin fondo amarillo salvo en el corte o en manual) y una barra de revoluciones fina. Quitar las RPM en número y el medidor de turbo.
  - Evidencia: 08, 09, 11 («40 RPM»); DustlineMenu.cpp:870-892
- **[media · S] HUD arriba izquierda (daños)** — La silueta de chapa queda fija desde un daño del 2 %: «96 % · EL TALLER (G) LA REPARA» permanece todo el viaje y se solapa visualmente con la tarjeta de objetivo.
  - Propuesta: Mostrarla 4 s tras un golpe y dejarla fija solo por debajo del 50 %, sin la frase del taller.
  - Evidencia: 11_hud_atascado (96 %); DustlineMenu.cpp:1013 (DamageTotal() > 0.02f)

### Recortes
- **eliminar** · Etiqueta del modelo (CLASE G): El jugador sabe qué coche lleva.
- **eliminar** · Brújula superior: Repite el minimapa giratorio con su N y el rombo del objetivo. Si el dueño la prefiere, que sea ella o el rombo, no ambos.
- **ocultar** · Clima, temperatura y altitud: No cambian ninguna decisión al volante; van al mapa o la pausa.
- **ocultar** · Texto de estado, superficie, pendiente, deriva y siglas ABS/TC/ESC: Es telemetría; el coche, el sonido y los avisos ya lo comunican.
- **eliminar** · RPM numéricas y medidor de turbo: La barra de revoluciones basta.
- **fusionar** · Panel de atasco, rótulo rojo, banda de terreno y toast: Un solo hueco de aviso con prioridad evita duplicados y solapes.
- **fusionar** · Ajustes de HUD (velocímetro, minimapa, daños, opacidad, líneas de velocidad, atajos): Sustituirlos por «Interfaz: Mínima / Completa» y el tamaño. «Mostrar velocímetro» además oculta todo el HUD (DustlineMenu.cpp:771 y 1118).
- **automatizar** · Líneas de velocidad: Dejarlas siempre activas por encima de 45 km/h, sin ajuste propio.

### Conservar
- Cifra de velocidad grande abajo a la derecha, legible de un vistazo
- Barra de revoluciones con zona roja
- Minimapa giratorio con rombo de objetivo y marca propia
- Avisos que aparecen solo cuando importan (vuelco, caída, vadeo, barro), con color ámbar o rojo
- Puntos de agarre por rueda condicionados a perder tracción, integrados en el aviso
- Degradados arriba y abajo y bordes naranjas al derrapar
- Modo foto con H y escalado automático de la interfaz según la ventana

## avisos · 4/10

Los avisos viven en cinco canales sin árbitro (banda, rótulo rojo, toast, panel de atasco y estado 58 pt), así que repiten lo mismo, se tapan y a veces se contradicen. Hace falta una sola ranura de alerta con prioridad, un verbo y una tecla; las capturas 12-14 son un peor caso forzado, y lo señalado abajo lo he contrastado con el código.

### Hallazgos
- **[critica · S] HUD: agua honda / motor parado** — Contradicción: el rótulo rojo dice 'SUELTA EL GAS Y VUELVE A ARRANCAR' o 'AL TALLER', y a la vez la banda VADEO pide 'entra despacio y sin soltar el acelerador'. Además no hay que arrancar nada: el motor revive solo.
  - Propuesta: Si bStalled o bHydrolock, suprimir toda la banda de terreno. Textos: 'MOTOR AHOGADO · Sal del agua, arranca solo' (en choque o vuelco: 'Espera, arranca solo') y 'MOTOR ROTO · G: Taller'.
  - Evidencia: DustlineCarState.cpp:121 solo excluye volcado y aire; :126 texto VADEO; DustlineMenu.cpp:895-901 rótulo; DustlineCarDrive.cpp:907-916 (se ahoga por agua) y :940 (rearranque automático a los 2,5 s).
- **[alta · S] HUD: atascado** — El atasco se anuncia tres veces: 'ATASCADO' gigante, panel central 'ATASCADO: …' y dos esquemas de cuatro ruedas. Encima, la banda 'PENDIENTE FUERTE 21°' repite el 'SUBIDA 21°' de abajo. El consejo útil es lo más pequeño.
  - Propuesta: Una sola alerta en la ranura central: 'ATASCADO' + una acción ('R: salir', secundaria 'B: bloqueo'). Eliminar TractionW y sus ruedas; con StuckKind!=0 ocultar la banda de terreno y la palabra de estado.
  - Evidencia: 11_hud_atascado.jpg; DustlineMenu.cpp:910-923 (panel), :961-963 (puntos de agarre visibles con StuckKind), :1141; DustlineCarState.cpp:70.
- **[alta · M] HUD: toast sobre banda y minimapa** — El toast (arriba a la derecha, hasta 640 px) pisa la banda de aviso y el minimapa. Ocurre justo al obedecer: en barro la banda pide pulsar T, T lanza el toast encima, y la banda sigue pidiendo bajar la presión aunque ya esté baja.
  - Propuesta: Cola única de avisos con prioridad (motor/volcado > vuelco/caída > atasco > terreno > información), uno visible a la vez. Información en una línea corta que nunca coincida con una alerta. Sub de barro según TirePress: 'T: bajar presión' y, si ya está baja, 'Mantén el gas'.
  - Evidencia: 12 y 14_hud (solapamiento de posiciones); DustlineMenu.cpp:1070 y :1138-1140; DustlineCarState.cpp:127 (texto fijo); DustlineCarDrive.cpp:1507-1511.
- **[media · S] Toasts (presión, cabrestante, descubrimientos)** — Son frases de dos líneas en mayúsculas cursivas que no se leen conduciendo y duran 4,5 s. Repiten información fija (presión en el panel de estado, 'Siguiente' en la tarjeta de objetivo). Hay una sola variable, así que cualquier toast borra el anterior, también un descubrimiento.
  - Propuesta: Máximo 4-5 palabras: 'PRESIÓN BAJA', 'ENGANCHADO 24 M', 'RÍO DESCUBIERTO 3/12', 'SIN ANCLAJE CERCA'. Quitar la línea 'Siguiente:'. Los controles del cabrestante (V, X, F), fijos y pequeños mientras siga enganchado.
  - Evidencia: DustlineCarDrive.cpp:1510-1511, :1548-1561; DustlineWinch.cpp:38 y :49; DustlineMenu.cpp:998 y :1065 (4,5 s); DustlineCar.h:179.
- **[alta · M] HUD: banda de terreno** — Barro, pendiente o vado dejan una banda grande en el centro todo el tiempo que dure la condición, incluso parado, con subtítulos explicativos ('el suelo agarra hasta unos 30°', 'escora 35° de 46°'). Lo urgente (vuelco, caída) se confunde con lo ambiental.
  - Propuesta: Banda grande solo para peligro (nivel 2, vuelco, caída), sin cifras y con un verbo: 'VUELCO · Endereza', 'CAÍDA · Frena'. Nivel 1 de barro, vado y pendiente: chip pequeño o solo al entrar, 2 s. 'Usa el control de descenso' debe ser 'Pon reductora (tecla)', porque el control se activa solo con ella.
  - Evidencia: 10, 11 y 12_hud; DustlineCarState.cpp:123-128 y :132 (se mantiene mientras W exista); DustlineCarDrive.cpp:416 (HDC automático en reductora).
- **[media · S] HUD: panel de estado** — La palabra de estado a 58 pt siempre está presente ('PARADO', 'AGARRE FIRME') y compite con la banda: 'AL LÍMITE' junto a 'RIESGO DE VUELCO'. La escora sale dos veces (inclinómetro y subtítulo) y 'VOLCADO' se repite abajo y en el rótulo rojo.
  - Propuesta: Quitar la palabra de estado, la línea de deriva y las siglas ABS/TC/ESC; el derrape ya se ve por los bordes naranjas y las ruedas. Dejar inclinómetro y chips de lo que el jugador activa (bloqueo, reductora, presión, cabrestante).
  - Evidencia: 08, 09 y 10_hud; DustlineMenu.cpp:956-995; DustlineCarState.cpp:76-78.
- **[media · S] HUD: barra de atajos** — La barra de 7 teclas tapa la deriva, los TC/ESC y las RPM, y vuelve 11 s cada vez que se sale de la pausa o se vuelve a conducir.
  - Propuesta: Mostrarla solo las primeras veces, con 'Esc Pausa · G Taller · M Mapa'. El resto de teclas, en contexto dentro de la alerta que las necesite y en Ajustes > Controles.
  - Evidencia: 09 y 10_hud (solape); DustlineMenu.cpp:503 y :509 (RestartHintTimer), :1058-1062.

### Recortes
- **fusionar** · Panel central de atasco/patinaje (TractionW): Duplica el estado 'ATASCADO' y los puntos de rueda; debe ser una alerta más de la ranura única.
- **eliminar** · Palabra de estado gigante (Parado, Agarre firme, Al límite…): No pide ninguna acción y le quita jerarquía a las alertas reales.
- **ocultar** · Indicadores ABS/TC/ESC y 'Deriva N°': Telemetría que el jugador no puede usar en marcha.
- **ocultar** · Avisos ambientales de nivel 1 (barro, vado, pendiente): El terreno ya se ve; basta un chip breve al entrar.
- **fusionar** · Toast de presión de neumáticos con explicación: El chip 'PRESIÓN BAJA' ya lo dice de forma fija.
- **eliminar** · 'Siguiente: X a N m' en el toast de descubrimiento: La tarjeta de objetivo lo muestra justo después.
- **ocultar** · 'El taller (G) la repara' fijo bajo CHAPA: Mostrarlo una vez tras un golpe fuerte; después basta la silueta y el %.
- **automatizar** · Presión de neumáticos ante barro: Opcional, al menos en modo arcade: evita un aviso que solo sirve para pedir una tecla.

### Conservar
- Rótulo rojo central para volcado y motor, con la tecla de salida: grande y claro.
- Código de color de dos niveles en la banda (ámbar precaución, rojo peligro).
- Orden de prioridad interno de la banda (vuelco > caída > agua > barro > pendiente), con un solo aviso a la vez y retención de 0,7 s contra el parpadeo.
- Avisos calculados con la física real (escora, desnivel por delante, hundimiento).
- Bordes naranjas al derrapar o patinar: se entienden sin leer.
- Silueta de daños que solo aparece cuando hay daños.

## taller-arquitectura · 4.5/10

El taller se ve bien y la vista previa es excelente, pero la navegación es plana: 14 pestañas de igual peso en orden técnico, listas que mezclan cosas distintas y categorías que no hacen nada en el coche actual. Con 4 grupos ordenados por lo que más cambia el coche, y mostrando solo lo aplicable, se resuelve casi toda la sensación de agobio.

### Hallazgos
- **[alta · M] Taller · pestañas (16-30)** — Hay 14 pestañas en 4 filas desiguales, todas con el mismo peso y en orden técnico. Ruedas, Neumáticos y Llantas están separadas (2.ª, 3.ª y última pestaña), igual que Pintura y Acabado o Motor y Turbo.
  - Propuesta: Dejar 4 grupos grandes en una sola fila, en este orden: 1) RUEDAS (tamaño, neumático, llanta); 2) PINTURA (color y acabado en la misma vista); 3) ACCESORIOS (defensas, baca, snorkel, luces); 4) MECÁNICA (motor con turbo, suspensión, tracción). Dentro de cada grupo, 2-3 secciones pequeñas. Capó y Chasis desaparecen como pestañas. Abrir el taller en Ruedas y no en Motor en rayos X.
  - Evidencia: 16_taller_motor.jpg; DustlineGarage.cpp:89 (GCatNames), 406-415 (Pills en SWrapBox), 369 (Focus por índice)
- **[alta · S] Taller · Defensas y Equipo** — Cada lista mezcla dos elecciones independientes: delantera y trasera (9 tarjetas), snorkel y baca. El carrusel salta a la última pieza instalada y la primera mitad queda fuera de pantalla: en las capturas no se ven ni el snorkel ni las defensas delanteras, sin ninguna pista de que existan.
  - Propuesta: Una fila o subpestaña por elección (Delantera, Trasera, Baca), cada una con su INSTALADO. El snorkel como interruptor Sí/No.
  - Evidencia: 23_taller_equipo.jpg, 25_taller_defensas.jpg; DustlineGarage.cpp:164-186 y 385 (InstalledIdx se queda con la última coincidencia)
- **[alta · S] Taller · Turbo, Capó, Luces y Equipo según el coche** — Se ofrecen opciones que no hacen nada: con motor eléctrico, Turbo muestra tarjetas pulsables que repiten «no aplica a motores eléctricos». En los modelos sin capó o sin luces la pestaña queda vacía y dice que el coche «ya sale de fábrica con snorkel y jaula».
  - Propuesta: Ocultar las secciones que no tengan opciones para el coche actual, y el turbo si es eléctrico. Así desaparecen las tarjetas muertas y el mensaje erróneo.
  - Evidencia: 17_taller_turbo.jpg; DustlineGarage.cpp:117, 189, 212, 383
- **[alta · M] Taller · todo (mando y teclado)** — Con mando no se puede cambiar de categoría ni elegir pieza, y la cruceta derecha cierra el taller. El teclado solo cambia de categoría (10 de las 14 con números) y no elige tarjetas.
  - Propuesta: LB/RB o Q/E para el grupo, arriba/abajo para la sección, izquierda/derecha para la pieza, A instala y B sale. Quitar los números.
  - Evidencia: DustlineCarDrive.cpp:1680, 1683-1688, 1694 (la navegación de menús excluye bGarage)
- **[media · M] Taller · tarjetas** — Caben 4 tarjetas grandes llenas de texto y el nombre se parte en 2-3 líneas. Hay que leer para decidir y desplazarse para ver el resto. «Original», «De serie» y «Sin…» duplican opciones (Turbo tiene Original y Sin turbo aparte de 5 niveles).
  - Propuesta: Tarjeta baja con nombre corto y 1-2 etiquetas de efecto, y la descripción solo al pasar por encima. Sustituir la tarjeta «Original» por una marca «de serie» en la opción equivalente. Turbo: No, Medio, Máximo. Motor: 3-4 opciones.
  - Evidencia: 16_taller_motor.jpg, 25_taller_defensas.jpg; DustlineGarage.cpp:100-117, 314-320
- **[media · M] Taller · panel derecho** — Lo primero que se ve son 4 cifras grandes, que ocupan más que la navegación, incluso al elegir pintura o llantas. Las categorías quedan arriba a la derecha y sus piezas abajo a la izquierda, así que la vista cruza toda la pantalla.
  - Propuesta: Poner los 4 grupos junto al carrusel, abajo. Dejar arriba solo nombre del coche y LISTO, y mostrar las cifras en una línea compacta únicamente en Ruedas y Mecánica. Reducir la barra de atajos a una línea discreta o quitarla tras el primer uso.
  - Evidencia: 28_taller_pintura.jpg, 30_taller_llantas.jpg; DustlineGarage.cpp:423-434, 455-464, 488-496
- **[media · S] Taller · pie** — «Categoría de serie» y «Todo de serie» pesan lo mismo que las pestañas. «Todo de serie» borra toda la personalización con un clic y la guarda, sin confirmar ni deshacer.
  - Propuesta: Quitar «Categoría de serie» (basta con elegir la opción de serie). Dejar «Restaurar coche» como enlace pequeño que pida mantener pulsado.
  - Evidencia: DustlineGarage.cpp:436-443

### Recortes
- **eliminar** · Chasis (lastre de −250 a +700 kg): Es un ajuste abstracto, sin atractivo visual claro, y las defensas y la baca ya añaden peso.
- **ocultar** · Capó (5 variantes): Solo cambia el aspecto, poco, y no existe en todos los coches. Si se conserva, que sea una sección menor de Accesorios.
- **fusionar** · Turbo como categoría: Va dentro de Motor, reducido a 3 niveles y oculto si es eléctrico.
- **fusionar** · Acabado y Llantas como categorías: Acabado va con Pintura y Llantas con Ruedas.
- **ocultar** · Tracción 4×4, trasera o delantera: En un off-road casi nadie querrá quitar el 4×4. Puede quedar como opción secundaria en Mecánica.
- **eliminar** · Tarjetas «Original» duplicadas y botón «Categoría de serie»: Son redundantes con la opción de serie marcada.
- **mantener** · Neumático según terreno: Es la decisión más propia de un off-road. Se podría proponer «Recomendado aquí».
- **eliminar** · Atajos numéricos 1-9/0: Sobran con 4 grupos, y la ayuda en pantalla ocupa sitio.

### Conservar
- Vista previa al pasar el ratón: las cifras muestran cómo quedaría antes de instalar.
- Etiquetas de diferencia en verde y rojo (+86 CV, −114 kg) y la marca INSTALADO en amarillo.
- Cámara que enfoca la zona que se modifica y rayos X en la mecánica.
- Instalar con un clic, gratis, con guardado automático y el botón LISTO visible.
- Muestras de color con vista previa instantánea en el coche.
- El estilo visual: titulares inclinados, amarillo para lo activo y paneles oscuros.

## taller-tarjetas · 5/10

La base para comparar es buena (cifras fijas arriba, vista previa al pasar el ratón, borde amarillo de instalado), pero las tarjetas son párrafos con datos repetidos o contradictorios y en el coche de serie aparecen opciones duplicadas. Para decidir de un vistazo: nombre, una o dos diferencias gráficas e instalado, sin prosa.

### Hallazgos
- **[alta · S] Taller: Motor, Turbo y Ruedas** — La tarjeta «Original/Originales» duplica un preajuste. En el Clase G de serie, «Original» y «V8 todoterreno» salen los dos como INSTALADO, igual que «Originales» y «Estándar 17"». Además, el carrusel se desplaza al último de los dos.
  - Propuesta: Quitar las tarjetas «Original». Poner la etiqueta «DE SERIE» en la opción que coincida con el coche y añadirla como tarjeta propia solo si ningún preajuste coincide.
  - Evidencia: DustlineGarage.cpp:100-104, 122-127 y 385; DustlineCar.cpp:24 (Clase G: 4000 cc, radio 0,40, ancho 0,285, dentro de la tolerancia 0,006 de la línea 77). Deducido del código; no hay captura del coche de serie.
- **[alta · S] Taller: Motor y Turbo** — La cifra de la tarjeta no es la que se obtiene: la descripción calcula los CV sin turbo (V8 = «260 CV»), mientras el panel y el chip lo incluyen. «Original» de turbo dice +50 % junto a otras tarjetas con otros porcentajes sobre la potencia sin tope.
  - Propuesta: Quitar CV, litros, cilindros y «Cubierta con nervios» de la prosa. Mostrar en grande la potencia resultante real (StatsFor(cand).PeakHP) y la diferencia.
  - Evidencia: DustlineGarage.cpp:78-83 y 112-115 frente a 62; DustlineCar.h:72-76 (turbo y tope suave). Captura 16.
- **[alta · S] Taller: Turbo con motor eléctrico** — Todas las tarjetas de turbo son botones muertos: suenan al clicar y no cambian nada. Cada una repite «(no aplica a motores eléctricos)» y «Sin turbo» figura como instalado.
  - Propuesta: Ocultar la pestaña Turbo con motor eléctrico, o dejar una sola línea «El motor eléctrico no usa turbo». Quitar el paréntesis de todas las tarjetas.
  - Evidencia: Captura 17; DustlineGarage.cpp:112 y 117 (Apply no hace nada si S.bElectric), 307-310.
- **[alta · M] Taller: todas las tarjetas** — Demasiado texto: 2 a 5 líneas en gris de 15 pt. El peso aparece dos veces y parece contradecirse («+45 kg» en la prosa, «−33 kg» en el chip, uno respecto a serie y otro respecto a lo instalado). Hay jerga como «×0.6».
  - Propuesta: Tarjeta con nombre, hasta 4 palabras («Barro y tierra blanda»), chips grandes e instalado. La frase larga, solo al pasar el ratón en la línea de ayuda de la categoría. Quitar kg y «×» de la prosa. Nombres cortos para no partir en dos líneas («Cabrestante», «V8») y agrupar en Delante/Detrás en lugar de repetir el prefijo.
  - Evidencia: Capturas 20, 23, 25 y 27; DustlineGarage.cpp:144, 169-186 y 317-320.
- **[alta · M] Taller: Suspensión, Neumáticos, Tracción y peso** — Los chips solo comparan CV, km/h y kg. En Suspensión solo se ve el peso (−9 a −24 kg, lo menos relevante) y en Neumáticos y Tracción no hay nada comparable: hay que leer y memorizar. Los cambios de 3 a 7 kg meten ruido en verde y naranja.
  - Propuesta: Chip de altura libre en Suspensión y Ruedas. En Neumáticos, 4 barritas fijas (asfalto, barro, nieve, arena); en Suspensión y Tracción, 2 o 3 (por ejemplo roca y firme). Mostrar kg solo desde unos 25 kg y en gris.
  - Evidencia: Capturas 19, 20 y 21; DustlineGarage.cpp:277-292 (solo 3 magnitudes, umbral 2 kg); la altura libre sí está en las cifras (432).
- **[media · S] Taller: carrusel** — Se ven 4 tarjetas de hasta 9, sin barra, contador ni borde cortado claro. Al abrir se salta a la instalada y las primeras quedan ocultas. Las flechas < > salen aunque no haya nada que desplazar (Tracción, Pintura).
  - Propuesta: Tarjetas compactas (unos 200 px sin prosa) para que quepan 6 o 7. Flechas solo cuando haya más, atenuadas en los extremos y con indicador «4 de 9». Separar Defensas en Delante y Detrás.
  - Evidencia: Capturas 16, 21, 25 y 28; DustlineGarage.cpp:312, 387-388 y 474-475.
- **[media · S] Taller: restaurar** — «Categoría de serie» y «Todo de serie» son dos botones gemelos, pegados a las pestañas. «Todo de serie» borra toda la personalización con un clic, la guarda en disco y no permite deshacer.
  - Propuesta: Dejar un único enlace discreto «Volver a serie» de la categoría. Mover el reinicio total a un sitio secundario con pulsación mantenida o confirmación, o añadir «Deshacer».
  - Evidencia: DustlineGarage.cpp:435-443; todas las capturas del taller.

### Recortes
- **fusionar** · Tarjetas «Original/Originales»: Duplican un preajuste; basta la etiqueta «DE SERIE».
- **ocultar** · Descripciones largas en las tarjetas: Solo al pasar el ratón; la comparación debe ser gráfica.
- **ocultar** · Pestaña Turbo con motor eléctrico: No hace nada.
- **ocultar** · Botón «Todo de serie»: Destructivo, poco frecuente y sin deshacer.
- **fusionar** · Acabado y Llantas como pestañas aparte: Solo estética: Acabado con Pintura y Llantas con Ruedas, lo que quita 2 de 14 pestañas.
- **fusionar** · Turbos (6 niveles más Original): Bastan Sin, Medio, Doble y Extremo.
- **ocultar** · Flechas < > cuando todo cabe: Controles sin efecto.
- **mantener** · Cuatro cifras fijas con vista previa: Son la mejor herramienta para comparar.

### Conservar
- Las cuatro cifras fijas (potencia, peso, velocidad, altura) con «→ valor» en verde o naranja al pasar el ratón
- La marca del valor de serie en las barras (conviene hacerla más visible)
- El estado instalado con borde y fondo amarillo y la etiqueta INSTALADO
- Los chips de diferencia respecto a lo instalado
- Aplicar con un clic, guardado automático, sin precios ni confirmaciones por pieza
- Las muestras de pintura con vista previa en el coche

## taller-coche · 5/10

El Taller tiene buena base (cámaras por categoría, animaciones de montaje, cifras con diferencias), pero el coche no manda: panel y carrusel ocupan más de media ventana, hay 14 categorías y a menudo la pieza que cambias queda cortada, tapada por hierba o fuera de plano. Prioridad: encoger la interfaz, agrupar en 4 categorías y asegurar que cada elección se vea.

### Hallazgos
- **[critica · M] Taller (todas)** — El panel derecho (título, 4 cifras, 14 pestañas y 2 botones) y el carrusel de tarjetas altas se comen la ventana, y al coche le queda el cuadrante superior izquierdo. Las tarjetas llevan párrafos, datos técnicos y títulos que parten en 2-3 líneas; en Defensas llegan a unos 260 px de alto.
  - Propuesta: Carrusel de una sola fila baja (unos 110 px): nombre corto, marca de instalado y como mucho una diferencia; la descripción solo de la pieza bajo el cursor. Quitar el texto de ayuda de categoría. Cifras en una línea compacta (CV, kg, km/h) que se destaque solo al cambiar. Listo arriba a la derecha, suelto, y sin panel alto. Ajustar el desplazamiento de cámara (hoy 690 y 380 fijos) a las nuevas medidas.
  - Evidencia: 16, 23, 25 y 27 .jpg; DustlineGarage.cpp:312 (tarjeta 322x206 como mínimo), :317-320, :448 (panel de 640), :491 y :942
- **[alta · M] Taller: categorías** — Hay 14 pestañas en 4 filas irregulares, sin jerarquía: Ruedas, Neumáticos y Llantas están separadas, igual que Pintura y Acabado. La ayuda dice 1-9, pero hay 14 categorías.
  - Propuesta: 4 grupos grandes en una barra: Pintura (color y acabado), Ruedas (tamaño, neumático, llanta), Accesorios (defensas, luces, baca, snorkel, capó) y Mecánica (motor con turbo, suspensión, tracción). Dentro, subfilas cortas. Eliminar Chasis/lastre. Con 1-4 y Q/E basta.
  - Evidencia: 16_taller_motor.jpg; DustlineGarage.cpp:89, :412-415; DustlineCarDrive.cpp:1685-1687 (solo 1-9 y 0)
- **[alta · M] Taller: cámaras** — El encuadre corta el coche o no enseña lo que cambia. En Ruedas, Neumáticos y Llantas sale medio coche. En Equipo la baca queda fuera por arriba, y en Pintura el coche queda cortado. En Tracción se ve la carrocería cerrada, así que elegir 4x4 o trasera no cambia nada visible. Chasis solo da un rebote.
  - Propuesta: Calcular distancia y encuadre a partir de la caja del coche (con baca y ruedas montadas) y del hueco libre real. Ruedas y llantas: rueda delantera en primer plano, entera. Equipo: vista 3/4 elevada con el techo entero. Tracción: rayos X o fusionarla dentro de Mecánica marcando los ejes motrices. Quitar Chasis.
  - Evidencia: 18, 19, 21, 23, 28 y 30 .jpg; DustlineGarage.cpp:398-399 (Equipo usa órbita; rayos X solo en categorías 0, 1 y 4), :579, :887-915
- **[alta · M] Taller: fondo** — La hierba alta del mundo abierto cruza por delante de ruedas y bajos, justo lo que se personaliza. El fondo oscuro y con textura hace que neumáticos y llantas negros se pierdan. La comprobación de obstáculos de la cámara no detiene la hierba que se ve en las capturas.
  - Propuesta: Al abrir el Taller, ocultar la vegetación en un radio de unos 8 m, o llevar el coche a una plataforma o claro fijo y despejado, con un poco más de luz de relleno en las ruedas. Se puede seguir abriendo desde cualquier sitio y volver al mismo punto.
  - Evidencia: 18, 20, 21 y 30 .jpg; DustlineGarage.cpp:955-959
- **[alta · S] Taller: Defensas y Equipo** — Al entrar en Defensas la cámara mira el morro, pero el carrusel salta a las traseras, porque toma la última pieza instalada de la lista. Delanteras y traseras van mezcladas, igual que snorkel y bacas. Al pasar de delantera a trasera, la cámara se interpola en línea recta a través del coche.
  - Propuesta: Separar en subfilas Delantera y Trasera (Snorkel y Baca en Equipo), y que la cámara siga la subfila activa. Interpolar la cámara orbitando alrededor del coche (ángulo, radio y altura) y no la posición en línea recta.
  - Evidencia: 25_taller_defensas.jpg (morro en pantalla, tarjetas 'Trasera'); DustlineGarage.cpp:385 y :388, :580-581, :892-893 y :962. 24_..corte.jpg es compatible con ese cruce, pero es una transición y no se ha probado en ejecución.
- **[media · S] Taller: Turbo con motor eléctrico** — Con motor eléctrico, que es el de las capturas, se ofrecen 7 turbos que no hacen nada: el clic suena y no cambia nada. Cada descripción repite '(no aplica a motores eléctricos)'.
  - Propuesta: Ocultar Turbo cuando el motor es eléctrico. Con motor de combustión, mostrar 3 o 4 niveles dentro de Motor y borrar el paréntesis.
  - Evidencia: 17_taller_turbo.jpg; DustlineGarage.cpp:112 y :117 (Apply solo si !bElectric), :307-310
- **[media · S] Taller: elementos fijos** — La barra de atajos de cámara ocupa siempre la esquina superior y tapa el coche. 'Categoría de serie' y 'Todo de serie' están siempre a la vista, y 'Todo de serie' borra toda la personalización de un clic, sin confirmar ni deshacer, y la guarda.
  - Propuesta: Mostrar los atajos 4 s y ocultarlos al primer giro o zoom. Dejar un solo botón discreto 'De serie' para la categoría y quitar 'Todo de serie', o pedir confirmación.
  - Evidencia: 22 y 23 .jpg (barra encima del coche y del techo); DustlineGarage.cpp:435-443, :457-464

### Recortes
- **eliminar** · Chasis / lastre (Aligerado, Reforzado, Blindado): No cambia nada visible, solo el peso y un rebote.
- **ocultar** · Tracción trasera y delantera: En un off-road, 4x4 es lo normal y el cambio no se ve. Dejarlo como opción secundaria en Mecánica.
- **fusionar** · Turbo como categoría propia (7 niveles más 'Original'): Va dentro de Motor con 3 o 4 niveles, y se oculta con motor eléctrico.
- **fusionar** · Neumáticos, Llantas y Ruedas; Pintura y Acabado: Son dos decisiones repartidas en cinco pestañas.
- **ocultar** · Cifra 'Altura libre' y flecha de vista previa junto a las diferencias de la tarjeta: Es información duplicada. Bastan CV, kg y km/h.
- **eliminar** · Botón 'Todo de serie': Es destructivo, se usa poco y ocupa sitio fijo.
- **fusionar** · Opciones 'Original' repetidas cuando coinciden con otra pieza: Basta marcar 'De serie' en la tarjeta que corresponda.

### Conservar
- Cambios gratis e instantáneos, sin créditos ni confirmaciones de compra, y guardado automático
- Animaciones de montaje de ruedas, motor y suspensión
- Vista de rayos X para motor y suspensión (16 y 20)
- Vista previa del color al pasar el ratón por las muestras: es el modelo de carrusel bajo y limpio a seguir (28)
- Acercamiento automático a defensas, capó y luces (25, 26)
- Girar arrastrando y acercar la cámara; órbita automática que se detiene al tocar
- Marca amarilla de 'Instalado' y botón 'Listo' grande

## ajustes · 4.5/10

Ajustes son 4 pestañas con 6 filas de gráficos, 18 en Juego y unas 36 en Controles, mucha jerga y contenido cortado sin indicio de scroll; además, con el arcade (activado de fábrica) los interruptores ABS y control de tracción no hacen nada. Propongo una pantalla principal de unas 7 opciones, una pestaña de controles compacta y automatizar o borrar el resto.

### Hallazgos
- **[critica · S] Ajustes > Juego (Asistencias)** — «ABS» y «Control de tracción y estabilidad» son interruptores muertos con Manejo arcade activado, que es el valor de fábrica: el código los fuerza a encendidos. Se pueden apagar y no pasa nada.
  - Propuesta: Sustituir las tres filas por un selector «Conducción: Fácil (arcade) / Simulación» con una descripción de una línea. Mostrar ABS y tracción solo en Simulación, o eliminarlos y dejarlos siempre activos. «Cambio: Automático/Manual» se queda.
  - Evidencia: DustlineCarDrive.cpp:1232-1234 (if (bArcade) { bTc = true; bAbs = true; }); DustlineSettings.h (bArcade = true); DustlineMenu.cpp:759-762; 04_ajustes_juego.jpg
- **[alta · M] Ajustes (estructura)** — La pestaña Juego mezcla cámara, asistencias, sonido e interfaz: 18 filas y un párrafo sobre el clima. En la captura no se ven Sonido ni Interfaz, la barra de scroll está oculta y el título gigante con las pestañas ocupa cerca del 30 % de la altura.
  - Propuesta: Dejar 2 pestañas, «Ajustes» y «Controles». «Ajustes» cabe sin scroll: Conducción, Cambio, Calidad, Pantalla completa, Volumen, Música y km/h. Borrar el párrafo del clima, reducir el título a unos 56 pt y mostrar la barra de scroll donde haga falta.
  - Evidencia: 04_ajustes_juego.jpg (cortada en «Cambio»); DustlineMenu.cpp:753-777, 763, 841, 856 (ScrollBarVisibility Collapsed)
- **[alta · M] Ajustes > Gráficos** — Seis controles técnicos (VSync, límite de FPS, calidad, antialiasing TSR/FXAA, escala de render y modo de ventana) que el jugador tiene que equilibrar solo, con explicaciones sobre latencia y memoria.
  - Propuesta: Dejar «Pantalla completa» y «Calidad: Rendimiento / Equilibrado / Bonito». Cada preset fija calidad, antialiasing y escala de render. VSync siempre activado. Quitar el límite de FPS y la nota inferior.
  - Evidencia: 03_ajustes_graficos.jpg; DustlineMenu.cpp:739-746
- **[alta · M] Ajustes > Juego > Interfaz** — Siete opciones para decorar el HUD (velocímetro, minimapa, daños, tamaño, opacidad, líneas de velocidad, atajos). Además «Mostrar velocímetro» está mal rotulado: apaga todo el HUD, incluidos minimapa y avisos.
  - Propuesta: Sustituirlas por una sola fila «HUD: Completo / Mínimo (solo velocidad) / Oculto». Fijar opacidad al 100 % y tamaño automático (ya se ajusta a la ventana). Líneas de velocidad siempre activas. Atajos: solo en la primera partida o las primeras veces.
  - Evidencia: DustlineMenu.cpp:771-777; 1118 (bHUD oculta toda la capa); 1119-1124 (Fit automático); 1058 (atajos 11 s)
- **[media · M] Ajustes > Controles** — Unas 36 filas de una sola columna: 19 teclas reasignables, 11 filas de mando y 4 del mapa. Acelerar y girar pesan lo mismo que «soltar cable», y repetir el mando como lista de texto no se lee de un vistazo.
  - Propuesta: Arriba, una ficha a dos columnas sin scroll con lo esencial: conducir, freno de mano, turbo, enderezar, cámara, mapa y taller, en teclado o mando según el último dispositivo usado. El resto y la reasignación, tras «Cambiar teclas». Quitar el bloque Mapa (el mapa ya lo indica). Sensibilidad y zona muerta solo con mando conectado.
  - Evidencia: 05_ajustes_controles.jpg; DustlineMenu.cpp:794-812; el bloque Mapa duplica la línea de ayuda de la pantalla de mapa (15_mapa / DustlineMenu.cpp, «RUEDA: ZOOM · ARRASTRA: MOVER…»)
- **[media · S] Ajustes > Juego > Conducción** — «Cámara» duplica la tecla C y, además, no se guarda: se pierde al reiniciar. Campo de visión y vibración de cámara ocupan el primer lugar de la pestaña, por delante de cómo se conduce.
  - Propuesta: Quitar la fila Cámara (se cambia con C / Y) y guardar la elegida. Eliminar el campo de visión (dejar 75°). Vibración, fija o al final. Conducción y Cambio van arriba.
  - Evidencia: DustlineMenu.cpp:753-756; DustlineCar.h:269 (CamMode sin persistencia en DustlineSettings.h); 04_ajustes_juego.jpg
- **[media · S] Ajustes > Acerca de** — Una pestaña entera para créditos, contra la visión «sin créditos», y ahí está escondido «Restablecer ajustes», sin confirmación. Ese botón también pone la versión de ajustes a 0, así que en el siguiente arranque la calidad baja a Media, y no restablece los gráficos en el momento.
  - Propuesta: Eliminar la pestaña. Poner la versión en una línea al pie y «Restablecer» al final de Ajustes, con confirmación y conservando Ver=2. Las licencias, en el README.
  - Evidencia: 06_ajustes_acerca.jpg; DustlineMenu.cpp:826 (FDustlineSettings D; Save); DustlineSettings.h:17 (Ver = 0); DustlineSettings.cpp:16; DustlineGameMode.cpp:62 (SetQuality 1). Deducido del código, sin ejecutar.

### Recortes
- **eliminar** · Pestaña Acerca de y créditos: No aporta al jugar; basta la versión al pie.
- **automatizar** · VSync, límite de FPS, antialiasing y escala de render: Un preset de calidad los decide; VSync fijo.
- **fusionar** · Interruptores ABS y control de tracción/estabilidad: Con arcade no hacen nada; los absorbe «Fácil / Simulación».
- **fusionar** · Minimapa, daños, velocímetro, opacidad, tamaño, líneas de velocidad y atajos: Un solo selector de HUD con tres niveles.
- **eliminar** · Cámara y campo de visión en ajustes: La cámara ya va con C; el FOV es jerga.
- **eliminar** · Volumen de sonidos de interfaz: Basta con volumen general y música.
- **ocultar** · Reasignación de teclas, sensibilidad y zona muerta: Uso raro; detrás de «Cambiar teclas» o solo con mando.
- **mantener** · Cambio automático/manual y unidades km/h o mph: Preferencias reales que se entienden al instante.

### Conservar
- Botón «Listo» con tecla Esc visible y vuelta a la pantalla de origen (pausa o menú)
- Estilo de filas y selectores segmentados: contraste alto y la opción activa en amarillo se lee sin esfuerzo
- Cambios aplicados y guardados al instante, sin botón «Aplicar»
- Reasignación de teclas con intercambio automático si la tecla ya está usada
- Cambio automático de fábrica y Manejo arcade como valor por defecto

## pausa · 5.5/10

El flujo base es corto (Intro conduce, Esc pausa y reanuda, M y G entran directo), pero la pausa se desborda con datos y no deja claro qué está seleccionado. Además, el Menú principal es un desvío necesario solo para cambiar de coche, y el Taller devuelve a un menú en vez de a conducir.

### Hallazgos
- **[alta · S] Pausa** — Hay 8 etiquetas de datos (coche, clima, temperatura, suelo, viaje, sesión, explorado, chapa) entre el título y las acciones. El conjunto no cabe: «Menú principal» queda pisado por la barra de atajos y «Partida en curso» toca el borde superior.
  - Propuesta: Quitar las dos filas de etiquetas y «Partida en curso», y reducir el título «PAUSA». Como mucho, una línea «Explorado 4/10». Las acciones van arriba y el bloque se escala según el alto de la ventana, como hace el HUD.
  - Evidencia: 07_pausa.jpg; DustlineMenu.cpp:687-705 (etiquetas), 720-722 (bloque centrado y atajos anclados abajo, sin escalado)
- **[alta · S] Pausa y menú principal** — Dos botones se ven amarillos a la vez (Reanudar y Mapa; Conducir y Taller). El principal está siempre encendido y el enfocado o apuntado usa el mismo amarillo, así que no se sabe qué activará Intro.
  - Propuesta: Un solo resaltado: el foco empieza en el botón principal y se mueve con ratón o teclado, y el principal se apaga cuando el foco está en otro. El atajo «Intro» debe decir «Aceptar», no «Conducir».
  - Evidencia: 02_menu_principal.jpg, 07_pausa.jpg; DustlineUI.cpp:475-483 (IsLit = bPrimary || Hot); DustlineMenu.cpp:631
- **[alta · M] Pausa / Menú principal / Taller** — «Menú principal» repite Conducir, Taller y Ajustes. Lo único propio es cambiar de vehículo y Salir. Cambiar de coche en partida exige Esc, Menú principal, flechas y Conducir, porque el Taller no permite elegir modelo.
  - Propuesta: Poner el selector de vehículo como primera categoría del Taller. La pausa queda en Reanudar, Taller, Mapa, Ajustes y Salir, sin «Menú principal». El menú principal queda solo como portada de arranque: Conducir, Taller y Ajustes.
  - Evidencia: DustlineMenu.cpp:591-594, 710-714; StepCar (566-571) es el único cambio de modelo de la interfaz (el resto de SelectModel son bancos de prueba)
- **[alta · S] Taller (salida)** — Abierto desde la pausa o el menú, «Listo» o Esc devuelven a ese menú y hay que pulsar Reanudar o Conducir. Abierto con G, devuelve directo al coche. El mismo botón hace cosas distintas y añade un paso.
  - Propuesta: «Listo» siempre lleva a conducir, con el texto «Conducir». Quitar el retorno a Pause/Main en OpenGarageFrom.
  - Evidencia: DustlineMenu.cpp:511-517; DustlineGarage.cpp:421 y final de CloseGarage (if (Cb) { Cb(); return; }); 16_taller_motor.jpg
- **[alta · L] Ajustes / Taller / Mapa con mando** — Con mando se entra pero no se puede operar. En Ajustes solo se cambia de pestaña y B no vuelve atrás. En el Taller no hay código para elegir pieza ni categoría. En el mapa no se puede poner marca. Con teclado tampoco se recorren las filas de Ajustes, aunque la pantalla dice que sí.
  - Propuesta: B = atrás en todas las pantallas. Cruceta para recorrer categorías y piezas en el Taller, que es lo prioritario. Recorrer filas en Ajustes, o quitar la frase que promete las flechas.
  - Evidencia: Lectura de código, sin probar: DustlineCarDrive.cpp:1682-1706 (Nav solo en Main y Pause; Taller solo 1-9, Q y E), 1678-1679; DustlineGarage.cpp sin teclas de mando; DustlineMenu.cpp:795
- **[media · M] Ajustes** — Son 4 pestañas y unas 50 filas. «Acerca de» ocupa una pestaña, ABS y Control de tracción no hacen nada con Manejo arcade activado, y «Mostrar velocímetro» en realidad oculta todo el HUD.
  - Propuesta: Dejar 3 pestañas. Créditos y versión como pie, y «Restablecer» al final de Gráficos. Ocultar ABS y TC en arcade. Gráficos visibles: ventana y calidad, con el resto en «Avanzado». Eliminar líneas de velocidad, opacidad, unidades de velocidad y campo de visión. Renombrar o quitar «Mostrar velocímetro», que ya cubre H.
  - Evidencia: 03-06_ajustes_*.jpg; DustlineMenu.cpp:735-827, 771, 1118; DustlineCarDrive.cpp:1234 (if (bArcade) { bTc = true; bAbs = true; })
- **[media · S] Atajos del menú principal y mapa** — El menú principal anuncia «Esc: ajustes y pausa», pero Esc no hace nada ahí. El mapa abre con una línea de cinco instrucciones pegada al título, y no tiene botón de cerrar.
  - Propuesta: Menú principal: quitar la barra de atajos entera. Mapa: dejar «M / Esc cerrar» y «Clic derecho: marca», con el resto en Controles, y añadir un botón Cerrar. Quitar también la leyenda «Tú» y «Tu marca».
  - Evidencia: 02_menu_principal.jpg, 15_mapa.jpg; DustlineMenu.cpp:518-528 (case Main cae en default), 631, 1084-1096

### Recortes
- **eliminar** · Etiquetas de estado de la pausa (8): No ayudan a decidir nada en pausa y provocan el desbordamiento. Clima y chapa ya salen en el HUD.
- **fusionar** · Entrada «Menú principal» de la pausa: Con el selector de vehículo en el Taller solo faltaría Salir, que va directo a la pausa.
- **fusionar** · Pestaña «Acerca de»: Créditos como pie de otra pestaña.
- **ocultar** · ABS y Control de tracción: Con arcade se fuerzan a activados, así que el interruptor engaña.
- **ocultar** · V-sync, límite de fps, antialiasing, escala de render: Bajo «Avanzado»; arriba solo ventana y calidad.
- **eliminar** · Líneas de velocidad, opacidad de interfaz, mph, campo de visión: Ajuste fino que no aporta a la visión de «ya»; dejar buenos valores fijos.
- **mantener** · Entrada «Mapa» de la pausa: Es el acceso con ratón; M ya sirve como atajo directo.
- **eliminar** · Fila de atajos del menú principal: Los botones se explican solos y una de las indicaciones es falsa.

### Conservar
- El menú principal sobre la escena viva con «Conducir» como primer botón: un Intro y se juega
- Esc abre la pausa y vuelve a Esc para reanudar; Esc desde Ajustes regresa a donde se estaba
- M y G como accesos directos desde la conducción, sin pasar por menús
- «Mapa» desde la pausa abre el mapa directamente, sin pantallas intermedias
- El mapa en sí: limpio, con nombres y los puntos sin descubrir marcados con «?»
- La pantalla de carga con un solo consejo
- El Taller sin costes ni créditos, con reparación automática al entrar
- La jerarquía visual de los botones grandes numerados y el botón «Listo» arriba

## mapa-objetivos · 5.5/10

La base es buena (tarjeta de objetivo, minimapa y descubrimiento automático), pero hay tres guías simultáneas para lo mismo (brújula, minimapa y tarjeta) y ninguna dice claramente «gira hacia allí». Además el mapa grande sale deformado y puede señalar dos destinos a la vez.

### Hallazgos
- **[alta · S] Mapa** — El mapa sale estirado en horizontal (unos 1022x665 px cuando debería ser cuadrado). La línea de ayuda ensancha el panel y la imagen lo rellena, así que distancias y direcciones engañan frente al minimapa. El título además choca con la ayuda («MAPARUEDA»).
  - Propuesta: Centrar la caja del mapa (HAlign_Center, relación 1:1) y sacar la ayuda de la fila del título.
  - Evidencia: 15_mapa.jpg; DustlineMenu.cpp:1085 (ayuda en la fila del título) y :1099 (caja 820x820 en un slot sin HAlign)
- **[alta · S] HUD (tarjeta de objetivo)** — Por debajo de 8 km/h pone «A RUMBO: ARRANCA» aunque el objetivo esté de lado o detrás, porque solo mira la velocidad. En la captura el rumbo es SE y el rombo está fuera de la cinta, a la derecha.
  - Propuesta: Sustituir esa línea y el tiempo estimado por una flecha grande relativa al coche, junto a la distancia, que gire hacia el destino. Es lo único que hace falta leer.
  - Evidencia: 08_hud_parado.jpg; DustlineMenu.cpp:1053
- **[alta · M] Mapa + HUD** — Con una marca puesta, la tarjeta, la brújula y el minimapa guían a la marca, pero el mapa sigue dibujando línea y anillo hacia el punto de interés. Con ← → cambia ese punto sin que el HUD cambie. Además, un punto del mapa no se puede elegir con clic.
  - Propuesta: Un solo «Destino». Clic en un punto lo fija, clic en terreno libre pone marca, y cada uno sustituye al otro. Línea y anillo solo en el destino activo, con su nombre y distancia arriba del mapa.
  - Evidencia: DustlineCarDrive.cpp:296 (la marca tiene prioridad) y :1243-1259; DustlineMenu.cpp:367-381 (línea y anillo siempre en ObjIdx) y :341-342 (solo clic derecho para marcar)
- **[alta · S] HUD (brújula, minimapa, tarjeta)** — El destino se muestra tres veces (rombo en la cinta, rombo en el minimapa y tarjeta). La cinta añade grados (120, 150), letras y marcas que no ayudan a decidir nada y ocupan el centro superior, donde salen los avisos.
  - Propuesta: Quitar la brújula por defecto (opción en Ajustes como mucho) y dejar minimapa más tarjeta con flecha. Los avisos pueden subir a ese hueco.
  - Evidencia: 08_hud_parado.jpg; DustlineMenu.cpp:49-112, :1030, :1137
- **[media · S] HUD (minimapa y avisos breves)** — El aviso breve se ancla arriba a la derecha y, con dos o más líneas, tapa el minimapa, justo al descubrir un punto y anunciar el siguiente. Bajo el minimapa, clima, temperatura y altitud añaden otra franja de texto permanente.
  - Propuesta: Llevar el aviso de descubrimiento al centro superior (libre sin brújula) y quitar la franja de clima del HUD; ya está en la pausa.
  - Evidencia: 13_hud_todos_avisos.jpg (la captura fuerza avisos, pero las posiciones son reales); DustlineMenu.cpp:998-1011, :1135 y :1140; DustlineCarDrive.cpp:1561
- **[media · M] Mapa** — La cabecera es un manual de cinco órdenes más una leyenda de cuatro colores. Las órdenes son solo de ratón y teclado, y con mando no hay zoom, desplazamiento ni marca.
  - Propuesta: Un pie corto y según el dispositivo (p. ej. «Clic: ir · M: cerrar»), sin leyenda ni botón Centrar (centrar al abrir ya se hace). Con mando: cursor central, A para fijar destino y gatillos para zoom.
  - Evidencia: 15_mapa.jpg; DustlineMenu.cpp:1085-1096, :309-356 (solo eventos de ratón); DustlineCarDrive.cpp:1243-1259 y :1682
- **[media · S] Mapa** — El objetivo casi no destaca. La línea y el anillo son amarillos, igual que las pistas y los puntos descubiertos, mientras que en el HUD el objetivo es naranja. La línea recta parece una pista más.
  - Propuesta: Destino siempre en el mismo color (naranja), con rombo grande y línea discontinua. Los puntos descubiertos, atenuados; los pendientes, solo un icono sin «Río ?» repetido.
  - Evidencia: 15_mapa.jpg («Río ?» con anillo fino); DustlineMenu.cpp:370 y :380 frente a DustlineUI.h:18

### Recortes
- **ocultar** · Brújula en cinta: Repite el minimapa y la tarjeta; ocultarla por defecto libera el centro superior.
- **eliminar** · Franja clima · temperatura · altitud bajo el minimapa: No sirve para orientarse; el clima y la temperatura ya salen en la pausa.
- **eliminar** · Tiempo estimado y «A RUMBO: ARRANCA»: El tiempo es en línea recta y el texto de rumbo puede ser falso; una flecha lo sustituye.
- **fusionar** · Elegir objetivo con ← → y marca propia como sistemas separados: Un único destino elegido con un clic.
- **eliminar** · Leyenda, ayuda larga y botón Centrar del mapa: Texto que compite con el mapa; se abre ya centrado en el coche.
- **mantener** · Objetivo automático al punto pendiente más cercano: Da dirección sin pedir nada al jugador.

### Conservar
- Objetivo automático y «Siguiente: … a X m» al descubrir un punto (DustlineCarDrive.cpp:1535-1561)
- Tarjeta de objetivo arriba a la izquierda con la distancia grande
- Minimapa giratorio con flecha central y destino sujeto al borde cuando queda fuera
- Mapa a pantalla completa con tecla M: relieve, pistas y agua se leen bien; zoom centrado en el cursor
- Contador Explorado X / 10 (basta en mapa y menú)
- Llegada automática que borra la marca

## controles · 4/10

Para conducir hay 19 teclas reasignables más Esc, y 17 entradas de mando. Casi la mitad son ajustes mecánicos (reductora, bloqueo, presión, tres del cabrestante, marchas, turbo) que el juego puede decidir solo, y las ayudas en pantalla enumeran teclas en vez de decir la única acción que toca.

### Hallazgos
- **[alta · M] Controles (teclado y mando)** — Hay 19 acciones reasignables más Esc y 17 entradas de mando, todas con el mismo peso. Para pasarlo bien bastan unas 8.
  - Propuesta: Dejar visibles W/S, A/D, Espacio, R, C, M, G y Esc, más F contextual. Automatizar L, B y T, fundir F/V/X y eliminar Turbo (Mayús). Cambio manual (E/Q, LB/RB) y H van a un bloque «Avanzado» plegado. Ajustes > Controles muestra primero solo lo básico.
  - Evidencia: 05_ajustes_controles.jpg; DustlineSettings.cpp:40-44 (19 acciones); DustlineMenu.cpp:797-800 y 806-810; DustlineCarDrive.cpp:453 (Mayús solo da +15 % de par)
- **[alta · M] HUD / conducción: bloqueo y reductora** — B y L exigen saber mecánica. L no hace nada, y no avisa, por encima de 8 km/h o si el coche no tiene reductora. El control de descenso depende de la reductora, pero el aviso dice «usa el control de descenso» sin decir cómo.
  - Propuesta: Bloqueo automático al patinar o atascarse por debajo de unos 15 km/h, y se suelta por encima de 20. Reductora automática en pendiente fuerte o suelo blando a baja velocidad. Control de descenso automático al bajar sin gas, sin depender de L. El HUD solo confirma con un icono pequeño. Quitar «bloqueo (B)» y la frase del descenso.
  - Evidencia: DustlineCarDrive.cpp:416, 1504, 1513; DustlineCarState.cpp (aviso de descenso); DustlineMenu.cpp:920
- **[alta · S] HUD / presión de neumáticos (T)** — T rota a ciegas entre 3 niveles y suelta un párrafo («más agarre en blando, más flexión en duro…»). El aviso de barro pide pulsar T aunque la presión ya esté baja, y otra pulsación puede devolverla a normal.
  - Propuesta: Presión automática según el suelo (blando: baja; duro: normal), con histéresis de unos 2 s. Eliminar la tecla, la cruceta ←, los tres toasts y el texto «PRESIÓN…» de la línea de estado. El aviso de barro queda en «ZONA DE BARRO · no pares».
  - Evidencia: DustlineCarDrive.cpp:1507-1512; DustlineCarState.cpp (Sub de Barro); DustlineWorld.cpp:485-493; 12_hud_barro_y_toast.jpg
- **[alta · M] HUD / cabrestante** — Usa tres teclas (F enganchar, V recoger, X soltar cable) y dos sticks pulsados. Las instrucciones llegan en un toast de 4,5 s que desaparece antes de aprenderlas.
  - Propuesta: Un solo botón. Al atascarse sale en grande «F · CABRESTANTE»; mantener F engancha y recoge, soltar para. El cable se suelta solo cuando el coche supera unos 8 km/h o al pulsar de nuevo. Eliminar V y X.
  - Evidencia: 14_hud_cabrestante.jpg; DustlineWinch.cpp:23-58; DustlineCarDrive.cpp:1505-1506
- **[alta · S] HUD / avisos, toast y panel de atasco** — Las instrucciones salen en tres sitios a la vez y se tapan. El toast de T, justo lo que pide el aviso de barro, cubre ese aviso y el minimapa. El panel de atasco repite «ATASCADO», ofrece cuatro salidas sin mencionar el cabrestante y pisa la caja de marcha.
  - Propuesta: Un único hueco central de aviso, con un título corto y una sola acción con su tecla, por prioridad (motor o vuelco, luego atasco, luego terreno). El toast se reserva para descubrimientos, en una línea y sin solaparse. Atascado: «F cabrestante · mantén R para volver».
  - Evidencia: 11_hud_atascado.jpg y 12_hud_barro_y_toast.jpg (coincidencia real al pulsar T en barro); DustlineMenu.cpp:920, 1140-1141
- **[media · S] HUD / barra de ayudas** — Muestra 7 atajos, con T y F fuera de contexto, durante 11 s y vuelve tras cada pausa, reanudación o visita al taller. No enseña cómo conducir y muestra teclas aunque se use mando.
  - Propuesta: Solo en las primeras sesiones, con 3 elementos (WASD conducir · G taller · Esc pausa). Después, únicamente el aviso contextual de la acción que toca, con el glifo del dispositivo en uso. El ajuste «Mostrar atajos» deja de ser necesario.
  - Evidencia: 08_hud_parado.jpg; DustlineMenu.cpp:1056-1061, 480, 503, 509
- **[media · S] Pausa** — La barra «Esc Reanudar · ↑↓ Elegir · Intro Aceptar» se monta sobre el botón «05 Menú principal» y ninguno se lee bien. Además repite lo que el botón «Reanudar» ya dice.
  - Propuesta: Quitar la barra en pausa, o dejar solo «Esc» junto a Reanudar, y compactar los 8 chips de estado para que los 5 botones quepan enteros.
  - Evidencia: 07_pausa.jpg; DustlineMenu.cpp:721-722

### Recortes
- **automatizar** · Presión de neumáticos (T / cruceta ←): El juego ya sabe qué suelo pisa cada rueda.
- **automatizar** · Bloqueo de diferenciales y reductora (B, L): Son decisiones mecánicas deducibles del patinaje, la pendiente y la velocidad.
- **fusionar** · Cabrestante V y X: Un solo botón F, contextual, con recogida al mantener.
- **eliminar** · Turbo manual (Mayús / X): Es un +15 % sin decisión real y se confunde con la pieza «turbo» del taller.
- **ocultar** · Cambio manual (E/Q, LB/RB): Solo para quien lo busque en Avanzado; automático por defecto.
- **ocultar** · Barra de 7 atajos y ajuste «Mostrar atajos»: Sustituir por ayuda de primera vez y avisos contextuales.
- **ocultar** · Siglas ABS/TC/ESC/BLOQUEO/REDUCTORA/kN/SUELO BATIDO bajo el estado: Es telemetría que no pide ninguna acción; como mucho un icono.
- **mantener** · Enderezar / volver al campamento (R): Es la salida universal y se entiende al instante.

### Conservar
- WASD (y flechas) con gas y volante progresivos, y Espacio como freno de mano
- R: tocar endereza, mantener vuelve al campamento
- Alerta roja central de VOLCADO o motor, con una sola instrucción
- Cambio automático y manejo arcade por defecto
- Menú principal: «Conducir» primero, con Intro y la selección de vehículo con ← →
- Aviso de terreno con un único mensaje por prioridad (la lógica de DustlineCarState.cpp ya no los apila)

## navegacion · 4.5/10

Con ratón se navega bien, pero con mando (y en parte con teclado) no se puede usar el Taller ni Ajustes, no existe un «atrás» común y algunas ayudas en pantalla mienten. Todo sale de leer el código y ver capturas; no he ejecutado el juego.

### Hallazgos
- **[critica · S] Mapa (mando)** — Cruceta → con el mapa abierto cambia el objetivo y además abre el Taller en la misma pulsación, así que el mapa se cierra.
  - Propuesta: Excluir bMapOpen en la línea que llama a ToggleGarage. Mejor aún: quitar el Taller de la cruceta → y entrar por Pausa.
  - Evidencia: DustlineCarDrive.cpp:1245 (DPad_Right elige objetivo) y :1680 (DPad_Right llama a ToggleGarage si !Menu->IsOpen(); el mapa no cuenta como menú). :1681 cierra después el mapa.
- **[alta · L] Taller** — Con mando no se puede elegir nada: piezas, colores, categorías, «de serie» y Listo son solo de ratón, y cruceta → cierra el Taller. Con teclado solo se cambia de categoría (Q/E, o 1–0 para 10 de las 14), no de pieza. Las flechas se gastan en la cámara.
  - Propuesta: Un solo esquema: LB/RB (Q/E) categoría, ←→ pieza con vista previa, A/Intro instalar, B/Esc salir. La cámara pasa al stick derecho y al arrastre. Quitar los atajos numéricos y reducir las 14 pestañas a 4–5 grupos.
  - Evidencia: 16_taller_motor.jpg; DustlineCarDrive.cpp:1683-1688 (solo números, Q y E) y :1694 (la navegación de menús excluye bGarage); DustlineGarage.cpp:300-308 (tarjetas con solo OnHovered/OnClicked) y :871-872 (flechas y WASD mueven la cámara).
- **[alta · M] Ajustes** — Con teclado o mando solo se cambia de pestaña y se sale: no se pueden tocar filas, deslizadores ni interruptores, ni desplazar la lista. El propio texto promete «Los menús también se manejan con las flechas y Intro».
  - Propuesta: Foco por filas (↑↓ elegir, ←→ cambiar valor, A/Intro accionar, LB/RB pestaña) con desplazamiento automático. Hasta entonces, quitar la frase.
  - Evidencia: 05_ajustes_controles.jpg; DustlineCarDrive.cpp:1694-1706 (Nav/Activate solo en Main y Pause); DustlineMenu.cpp:795.
- **[alta · S] Todos los menús** — No hay un «atrás» único. B del mando no vuelve en ninguna pantalla. En el menú principal Esc no hace nada, aunque la ayuda dice «Esc: Ajustes y pausa». Desde Pausa → Mapa, cerrar vuelve a conducir y no a Pausa.
  - Propuesta: Esc y B = volver un nivel en todas partes, incluido el mapa (recordando si se abrió desde Pausa). Borrar la ayuda falsa de Esc del menú principal. Añadir el stick izquierdo para recorrer menús.
  - Evidencia: 02_menu_principal.jpg; DustlineMenu.cpp:518-528 (OnEscape sin caso Main), :631 (ayuda), :713 (Mapa hace Resume antes de abrir); DustlineCarDrive.cpp:1678-1699 (FaceButton_Right y el stick no intervienen en menús).
- **[alta · S] Menú principal y Pausa** — Salen dos botones amarillos a la vez y no se sabe cuál acepta Intro: el primario está siempre encendido y el que tiene foco o cursor también. Cuando el foco está en el primario, solo cambia un matiz.
  - Propuesta: Un único resaltado = el foco, que empieza en Conducir o Reanudar. El cursor mueve ese mismo foco (MenuFocus = índice, no -1), sin un estado hover aparte.
  - Evidencia: 02_menu_principal.jpg (Conducir y Taller), 07_pausa.jpg (Reanudar y Mapa); DustlineUI.cpp:472-485 (IsLit = bPrimary || Hot; el hover pone MenuFocus = -1).
- **[media · M] Ayudas de teclas (menú, pausa, HUD, taller)** — Hay barras de 3 a 7 atajos en casi cada pantalla y siempre de teclado, aunque se juegue con mando. En Pausa la barra se monta encima de «Menú principal».
  - Propuesta: Un pie común de como máximo «Aceptar · Volver», con los glifos del último dispositivo usado. En el HUD dejar solo «Esc Pausa» y el atajo contextual cuando haga falta (enderezar, cabrestante). Quitar de la Pausa los 8 datos en fichas o subirlos a una línea.
  - Evidencia: 07_pausa.jpg (solape), 08_hud_parado.jpg (7 atajos), 02_menu_principal.jpg; DustlineMenu.cpp:722 y :1055-1061; DustlineGarage.cpp:455-464.
- **[media · M] Mapa** — El zoom, el desplazamiento, la marca propia y «Centrar» son solo de ratón. La ayuda es una línea de 5 instrucciones que choca con el título.
  - Propuesta: Mando: stick mueve, gatillos zoom, A pone o quita la marca en el centro, B cierra; centrar automático al abrir (ya se hace) y quitar el botón «Centrar». Reducir la ayuda a «Marcar · Cerrar» en el pie.
  - Evidencia: 15_mapa.jpg; DustlineMenu.cpp:322-355 (solo eventos de ratón) y :1085-1086; DustlineCarDrive.cpp:1243-1262 (mando solo elige objetivo).

### Recortes
- **eliminar** · Atajos 1–9/0 de categoría en el Taller: Cubren 10 de 14 categorías y la ayuda dice 1-9; Q/E y LB/RB bastan.
- **eliminar** · Cruceta → como acceso al Taller: Provoca el fallo del mapa y gasta una dirección de navegación; el Taller ya está en Pausa.
- **automatizar** · Botón «Centrar» del mapa: El mapa ya se centra en el coche al abrirse.
- **fusionar** · Barras de atajos en menús y taller: Un pie único «Aceptar · Volver» según el dispositivo.
- **ocultar** · Barra de 7 atajos del HUD: Dejar Pausa y mostrar cada atajo solo cuando sirve.
- **ocultar** · Lista de reasignación de teclas: Son unas 19 filas; plegarla tras «Cambiar teclas» y mostrar solo las básicas.
- **mantener** · Flechas < > del carrusel del Taller: Sirven al ratón; el carrusel además debe seguir al foco del teclado o mando.

### Conservar
- Botones grandes y numerados del menú principal y de Pausa, con ↑↓ (W/S) e Intro/A
- ←→ para cambiar de vehículo desde el menú principal
- Esc/Menu coherente para cerrar Taller, Ajustes (vuelve a la pantalla de origen), Pausa y Mapa
- Botón «Listo» siempre arriba a la derecha en Ajustes y Taller
- Vista previa al pasar por piezas y colores en el Taller (debe valer también para el foco de mando)
- Ratón en el mapa: rueda con zoom hacia el cursor, arrastrar y clic derecho para marcar
- Reasignación de teclas con Esc para cancelar e intercambio si hay conflicto

## microcopia · 4.5/10

Los textos explican el simulador en vez de decir qué hacer: avisos de 10-20 palabras al volante, ajustes con párrafos de 30-44 y jerga (TC, ESC, hidrobloqueado, TSR, escora, deriva). Regla propuesta: en el HUD, máximo 4 palabras más la tecla; en ajustes y Taller, una línea de 8 palabras como mucho, o ninguna.

### Hallazgos
- **[alta · S] HUD atascado** — El atasco se anuncia dos veces: «ATASCADO» grande y una caja central de 15 palabras que repite «ATASCADO: …». Si StuckKind=2, la caja dice «BLOQUEADO» y el rótulo sigue en «ATASCADO»; además «BLOQUEO» significa diferenciales y existe «Ruedas bloqueadas». El consejo no menciona el cabrestante, que es la salida estrella.
  - Propuesta: Una sola línea en la caja, sin repetir el título. Caso 1: «Marcha atrás · B bloqueo · F cabrestante». Caso 2: «Retrocede y rodea». Quitar «PATINANDO» de la caja, que ya sale en el estado. Indicador «BLOQUEO» → «DIFERENCIAL».
  - Evidencia: 11_hud_atascado.jpg; DustlineMenu.cpp:920-922 y 988; DustlineCarState.cpp:72 y 84-85
- **[alta · S] HUD: avisos de terreno y alertas** — Los subtítulos son frases de 6 a 11 palabras con cifras que no se leen conduciendo («Escora 35° de 46° · endereza la trayectoria», 7). «Usa el control de descenso» no es un botón: actúa solo con reductora y sin pisar pedales. El aviso de barro pide bajar presión aunque ya esté baja. «HIDROBLOQUEADO» es jerga.
  - Propuesta: Vuelco: «Endereza». Caída: «Frena · %d m». Vadeo: «Despacio, sin soltar gas». Barro: «No pares · T baja presión», y solo «No pares» si TirePress>0. Pendiente: «Sube sin parar». Descenso: «Pon reductora y suelta pedales», o «Suelta pedales» si ya está puesta. «MOTOR HIDROBLOQUEADO / AL TALLER (G)» → «AGUA EN EL MOTOR / G: reparar». «MOTOR AHOGADO / SUELTA EL GAS Y VUELVE A ARRANCAR» → «MOTOR CALADO / Suelta y acelera». «PULSA R · MANTÉN R: CAMPAMENTO» → «R: enderezar · mantén: campamento».
  - Evidencia: 10_hud_riesgo_vuelco.jpg; 11_hud_atascado.jpg; DustlineCarState.cpp:113-117; DustlineCarDrive.cpp:416; DustlineMenu.cpp:899-901
- **[alta · S] HUD: mensajes de presión y cabrestante** — Los toasts son frases de 11 a 15 palabras. «Presión reducida» y «presión baja» no dejan claro cuál es menor. El del cabrestante enumera tres teclas fijas (V, X, F) aunque se pueden reasignar.
  - Propuesta: «Presión: NORMAL», «Presión: BAJA», «Presión: MUY BAJA · máx. 40 km/h en asfalto»; el indicador fijo usa los mismos nombres. «Enganchado · 24 m · V recoger · F soltar». «Sin anclaje delante». «Cable suelto». «¡Anclaje roto!». Teclas sacadas de DustlineKeys::Label.
  - Evidencia: 13_hud_todos_avisos.jpg (solo como muestra de longitud); DustlineCarDrive.cpp:1510; DustlineMenu.cpp:991; DustlineWinch.cpp:22,38,49,73
- **[media · S] HUD: estado e indicadores** — Aparecen siglas «TC  ESC» justo encima de la tecla «Esc PAUSA». También «DESCENSO», «DERIVA 12°», «A RUMBO: ARRANCA» y «el taller (G) la repara», que es texto permanente mientras hay daño.
  - Propuesta: Ocultar ABS/TC/ESC (o un solo icono de «ayuda activa»). Quitar DERIVA y «SUELO BATIDO». «A RUMBO: ARRANCA» → nada. «CHAPA 50 % / EL TALLER (G) LA REPARA» → «DAÑOS 50 % · G». «PARADO», «AGARRE FIRME» y «LLANO» no aportan: mostrar el estado solo si es un problema.
  - Evidencia: 10_hud_riesgo_vuelco.jpg; 08_hud_parado.jpg; DustlineMenu.cpp:972,977,984-992,1021,1053
- **[alta · S] Ajustes (Juego, Gráficos, Controles)** — Muros de texto: Arcade 28 palabras, control de tracción 34, clima 44, cambio 21, ayuda de controles 20. Hay jerga (TSR, antialiasing, escala de render, latencia). «Mostrar velocímetro» en realidad oculta la interfaz.
  - Propuesta: Arcade: «Más agarre y ayudas. Apagado: simulación.» Cambio: «Manual: E sube, Q baja.» ABS: sin descripción. «Control de tracción»: «Evita patinar y trompos.» Párrafo del clima: borrarlo. «Sincronización vertical» → «Evitar cortes de imagen». «Antialiasing» → «Suavizado de bordes», «Fino: más bonito, menos fps.» «Escala de render» → «Nitidez», «Menos nitidez, más fps.»; borrar el párrafo inferior. «Mostrar velocímetro» → «Interfaz al conducir», «H la oculta.» Controles: «Haz clic para cambiar una tecla.» Cámara: «Tecla C». Vibración: «Apágala si marea.»
  - Evidencia: 03, 04 y 05_ajustes_*.jpg; DustlineMenu.cpp:740,745-747,759-763,771,795
- **[media · M] Taller** — Cada categoría lleva frase de cabecera y cada tarjeta otra de hasta 18 palabras, más especificaciones (L, cil., kW, «×1.9», «par», «frenada regenerativa», «rayos X») que duplican los chips de diferencia. Los nombres largos parten en dos líneas.
  - Propuesta: Quitar las 14 frases de cabecera. Tarjeta = nombre + máximo 6 palabras + chips. Eléctrico: «Empuje inmediato, sin marchas». V8: sin descripción. Tracción: «Máximo agarre» / «Derrapa más» / «Floja en cuestas». Neumáticos: «Para casi todo» / «Barro y tierra blanda» / «Nieve y hielo» / «Arena y nieve blanda». Baca: «Carga completa · +45 kg». Nombres: «V8», «Eléctrico», «Barras», «Acampada», «Expedición». «CATEGORÍA DE SERIE» → «QUITAR CAMBIOS»; «TODO DE SERIE» → «RESTAURAR COCHE».
  - Evidencia: 16_taller_motor.jpg, 21_taller_traccion.jpg, 23_taller_equipo.jpg; DustlineGarage.cpp:82-87,133-134,150,169-172,408-412,436-443
- **[media · S] Menú, mapa, pausa y coherencia general** — El mapa lleva 13 palabras de instrucciones pegadas al título. El menú dice «Esc: Ajustes y pausa», repite AJUSTES y mete lema y versión. Se mezclan «de serie», «de fábrica» y «original»; «taller» y «garaje»; y teclas escritas a mano (G, B, T, R) aunque son reasignables.
  - Propuesta: Mapa: «CLIC DERECHO: MARCAR · M: CERRAR». Menú: quitar lema, pie de versión y la pista de Esc; progreso «4/10 lugares · 6,8 km». Pausa: dejar solo «Explorado 4/10» y quitar clima, °C, superficie, viaje, sesión y chapa. Usar solo «de serie» y «Taller». Todas las teclas desde DustlineKeys::Label.
  - Evidencia: 02_menu_principal.jpg, 07_pausa.jpg, 15_mapa.jpg; DustlineMenu.cpp:582,631-632,693-703,826,901,920,1021,1085

### Recortes
- **eliminar** · Párrafo del clima y frases de cabecera del Taller: No piden ninguna decisión.
- **ocultar** · Indicadores ABS/TC/ESC, DERIVA y SUELO BATIDO: Jerga que el jugador no puede accionar.
- **fusionar** · Ajustes ABS y control de tracción: Dentro de «Manejo arcade» (un solo interruptor de ayudas).
- **fusionar** · Caja de tracción en atasco y estado «ATASCADO»: Un título y una línea de acción.
- **eliminar** · Datos de la pausa (clima, temperatura, superficie, sesión, viaje, chapa): Unos 8 datos que compiten con «Reanudar».
- **ocultar** · Créditos y enlace al código en «Acerca de»: El dueño quiere el juego sin créditos; conservar las licencias fuera de la interfaz (LICENSE o README) y dejar solo «Restablecer» en Juego.
- **automatizar** · Control de descenso y bajada de presión: Si se activan solos, sobran dos avisos con instrucciones. La presión automática requiere cambiar la lógica.

### Conservar
- Menú principal y pausa con verbos de una palabra: Conducir, Taller, Ajustes, Salir, Reanudar, Mapa.
- Pistas de teclas «tecla + una palabra» y su desaparición a los 11 s.
- Chips de diferencia en el Taller (+86 CV, −114 kg) e «INSTALADO»: se entienden sin leer.
- Tarjeta de objetivo: nombre, distancia y minutos.
- Títulos de aviso cortos: «RIESGO DE VUELCO», «CAÍDA POR DELANTE», «VADEO».
- Español de España coherente en tono de tú.

## tipografia · 5.5/10

Los números y títulos grandes se leen de un vistazo, pero casi todo lo demás va en el mismo registro (condensada, mayúsculas, inclinada y en tamaños muy parecidos), así que no hay jerarquía y las frases largas cuestan. Además hay solapes de texto reales en pausa, mapa y avisos, y textos secundarios que desaparecen sobre la escena.

### Hallazgos
- **[alta · S] HUD: aviso breve (toast)** — El toast mete frases de hasta unos 80 caracteres en condensada, mayúsculas e inclinada, a dos líneas, arriba a la derecha. Tapa parte del minimapa y del aviso central. Pasa jugando: el aviso de barro pide pulsar T, y T lanza ese toast.
  - Propuesta: Dejarlo en 2-4 palabras, p. ej. 'PRESIÓN REDUCIDA', sin paréntesis explicativos. Limitar el ancho a unos 360 (no 640) y colocarlo donde no pise minimapa ni aviso. El estado de presión ya sale en la línea de ayudas abajo a la izquierda, así que la explicación sobra.
  - Evidencia: 12_hud_barro_y_toast.jpg (banco, pero la coincidencia es posible jugando); DustlineCarDrive.cpp:1510-1511 (texto) y 1649 (aviso que pide T); DustlineMenu.cpp:1070 (MaxDesiredWidth 640, tamaño 24) y ToastW en top 66
- **[alta · S] Pausa y Mapa (1520x880)** — Hay texto encima de texto. En pausa, la fila de teclas (Esc/Elegir/Intro) se monta sobre '05 MENÚ PRINCIPAL' y ambos quedan ilegibles. En el mapa, el título 'MAPA' se pega a la línea de instrucciones.
  - Propuesta: Pausa: quitar las dos filas de 8 etiquetas (coche, clima, temperatura, superficie, viaje, sesión, explorado, chapa) y la fila de teclas; con eso cabe todo. Mapa: cabecera con solo 'MAPA' y Centrar, y una ayuda corta abajo ('Clic derecho: marcar · M: cerrar').
  - Evidencia: 07_pausa.jpg; 15_mapa.jpg; DustlineMenu.cpp:1095-1097 (cabecera del mapa en una sola fila horizontal sin margen entre título e instrucciones)
- **[media · M] Global (estilo)** — Se aplica cursiva falsa (shear) a botones, pestañas, píldoras, menús, tarjetas y avisos, sobre una condensada en mayúsculas. En letras pequeñas los trazos se emborronan, y los títulos de dos líneas de las tarjetas quedan descuadrados.
  - Propuesta: Reservar la inclinación para rótulos grandes (logo, PAUSA, TALLER, velocidad). Pestañas, píldoras, toast, nombres de pieza y subtítulos: rectos. Nombres de pieza en una sola línea ('V8', 'Eléctrico', 'Acampada'). El fondo inclinado puede quedarse si el texto va recto.
  - Evidencia: DustlineUI.cpp:309-314 (SSkew inclina todo el contenido), 360, 396, 406, 490; 16_taller_motor.jpg y 23_taller_equipo.jpg ('BARRAS / TRANSVERSALES', 'V8 / TODOTERRENO'); 17 pestañas inclinadas y apretadas en las capturas del taller
- **[media · M] Global (escala tipográfica)** — Font() impone un mínimo de 17, así que los 14, 15 y 16 pedidos salen iguales. Lo principal y lo accesorio (ayudas, subtítulos, leyendas) pesan casi lo mismo. En el taller, además, todo se escala a unos 0,89 a 1520x880, y la letra pequeña encoge.
  - Propuesta: Fijar solo 3 niveles: héroe (40 o más), acción o dato (24-28) y secundario (18, en SF recta, minúsculas y sin versalitas). Lo que no quepa en esos niveles se elimina en vez de hacerlo más pequeño. Aplicar el mínimo de 18 después de la escala de ventana.
  - Evidencia: DustlineUI.cpp:63 (Size = max(Size, 17)) y 65 (x1,12 en la condensada); DustlineGarage.cpp FitScale: min(W/1700, H/950), limitado a 0,62-1
- **[media · S] HUD y Taller: texto secundario sobre escena** — Las letras grises finas sin placa se pierden sobre hierba y suelo claro. 'EL TALLER (G) LA REPARA' va al 38 % de opacidad y prácticamente no se ve. La descripción de la categoría del taller flota sobre el terreno. En menor grado, superficie ('HIERBA') y RPM.
  - Propuesta: Quitar 'EL TALLER (G) LA REPARA' y la descripción de categoría. Todo texto que se quede sobre la escena: blanco al 90 % o más, con sombra o placa. No usar Label3 para texto, solo para adornos.
  - Evidencia: 11_hud_atascado.jpg y 12 (subtítulo de CHAPA, contraste medido ≤3,5:1); 28_taller_pintura.jpg ('El color de la carrocería'); DustlineUI.h:15-16; DustlineMenu.cpp BuildHud (DmgW usa Label3 a 14); DustlineGarage.cpp:473
- **[alta · S] HUD (jerarquía de textos)** — Compiten la velocidad, la caja de marcha, un 'PARADO' gigante, el nombre del coche siempre visible, el objetivo, el clima con temperatura y altitud, y la superficie. 'PARADO' o 'LLANO' repiten lo que ya se ve, a un tamaño mayor que los avisos de peligro (58 frente a 40).
  - Propuesta: Ocultar el nombre del coche y la línea de clima/temperatura/altitud. Mostrar el estado solo si es anómalo (derrape, atascado, volcado) y a unos 36. Superficie y pendiente solo cuando importen. Que los únicos textos grandes sean velocidad y aviso activo.
  - Evidencia: 08_hud_parado.jpg; DustlineMenu.cpp:956 (estado 58), 1027 (aviso 40), 1033 (CarTag), y línea de clima del MiniW
- **[media · S] HUD: indicador de marcha** — El punto muerto se lee como una 'n' minúscula, no como 'N', en el elemento más contrastado del HUD junto a la velocidad.
  - Propuesta: Revisar el glifo a ese tamaño (probar otra fuente o un tamaño menor) y dibujarlo recto. De paso, reducir la caja de 112 a unos 80 para que no rivalice con la velocidad.
  - Evidencia: 08_hud_parado.jpg, 11, 12 y 13 (ampliado: parece 'n'); el código pide "N" en DustlineMenu.cpp:873-874; causa no verificada

### Recortes
- **eliminar** · Etiquetas de estado en pausa (coche, clima, temperatura, superficie, viaje, sesión, explorado, chapa): Son 8 datos que no sirven para decidir nada en pausa y empujan el menú hasta solaparlo.
- **eliminar** · Nombre del coche fijo en el HUD: El jugador ya sabe qué coche lleva.
- **ocultar** · Clima, temperatura y altitud bajo el minimapa: Es texto permanente sin ninguna acción asociada.
- **ocultar** · Líneas de instrucciones permanentes (cabecera del mapa, barra de teclas del taller, pie de menús): Son frases largas en letra pequeña. Mostrarlas solo la primera vez o reducirlas a 1-2 teclas.
- **ocultar** · Descripciones largas de las tarjetas del taller y de cada categoría: Dejar nombre y diferencia (+CV, −kg); la descripción, al pasar el ratón.
- **eliminar** · Explicaciones entre paréntesis en los toasts: No da tiempo a leerlas en 4,5 s mientras se conduce.

### Conservar
- La velocidad gigante blanca abajo a la derecha: se lee sin mirar.
- Los titulares grandes en condensada (DUSTLINE, PAUSA, TALLER, nombre del vehículo) dan identidad.
- Negro sobre amarillo en el botón principal y en la selección: contraste excelente.
- El aviso rojo o ámbar con título grande en el centro (MOTOR HIDROBLOQUEADO, PENDIENTE FUERTE).
- La letra recta en minúsculas de las descripciones sobre placa oscura y del panel de atascado: es lo más legible y debería ser el modelo.
- Las filas de Ajustes: título claro, subtítulo corto y buen aire.
- Las cifras del taller (CV, kg, km/h, cm) y las etiquetas verdes o rojas de diferencia.

## sistema-visual · 5.5/10

Hay una identidad reconocible (DIN inclinada, amarillo sobre negro), pero el color no tiene reglas: amarillo y naranja marcan a la vez acción, foco, decoración, dato y peligro, y varios rojos y ámbar salen lavados por un error de espacio de color. Todo va inclinado, en mayúsculas y con barra de acento, así que nada destaca y la app abruma.

### Hallazgos
- **[alta · S] HUD (avisos, estado, ruedas)** — Los colores de estado están escritos como FLinearColor (lineal), no en sRGB. El rojo de peligro se ve rosa salmón y el ámbar, amarillo pálido. 'PELIGRO DE VUELCO' y 'ATASCADO' parecen desactivados y no coinciden con el rojo sólido de 'MOTOR HIDROBLOQUEADO'.
  - Propuesta: Crear solo tres tokens con DUI::Col y prohibir FLinearColor literal para color de interfaz: Danger = Col(255,62,56), Warn = Col(255,159,10), Ok = Col(60,224,120). Sustituirlos en el estado, los puntos de rueda, el agarre, WarnW y el daño.
  - Evidencia: Capturas 11, 12 y 13. DustlineMenu.cpp:931-936, 948, 1025, 283, 908. Comparar con Alert, que usa Col(255,62,56).
- **[alta · S] Menú principal y Pausa** — Un botón secundario con ratón o foco se pinta igual que el primario (amarillo macizo). Se ven dos acciones principales ('Conducir' y 'Taller', 'Reanudar' y 'Mapa') y no se sabe cuál activa Intro. Además, la numeración 01-05 no corresponde a ninguna tecla mostrada.
  - Propuesta: El amarillo macizo queda solo para la acción primaria. El foco es un contorno blanco de 3 px con fondo blanco al 14 %, también sobre el primario (sin pasarlo a naranja). Quitar 01-05 y el '›'. El primario, 1,4 veces más alto que el resto; Salir y Menú principal, como texto pequeño.
  - Evidencia: Capturas 02 y 07. DustlineUI.cpp:483-487. DustlineMenu.cpp:591-592 y 710-711: solo el 01 es bPrimary.
- **[alta · M] HUD: toasts** — El toast sale arriba a la derecha con 640 px de ancho y tapa el aviso central, la brújula y el minimapa. Coincide de verdad: el aviso de barro pide pulsar T y el toast de presión lo tapa. Con su barra naranja y mayúsculas en 24 pt parece otra alarma.
  - Propuesta: Un solo carril de mensajes bajo la brújula: si hay aviso, el toast espera o va debajo. Toast en una línea, 18-20 pt, sin barra naranja ni inclinación, máximo 40 caracteres ('Presión reducida'), sin explicación.
  - Evidencia: Capturas 12, 13 y 14. DustlineMenu.cpp:1064-1070 y 1140 (Padding 0,66,60,0), frente a WarnW en la línea 1135 aprox. (top 130) y MiniW (top 150).
- **[alta · S] HUD: énfasis y repetición** — El mismo suceso se dice varias veces: estado 'ATASCADO' en 58 pt, caja 'ATASCADO: ...' con cuatro puntos, otros cuatro puntos de agarre y bordes naranjas. Además, el nombre del coche va en una etiqueta amarilla permanente, el elemento de más contraste arriba a la izquierda.
  - Propuesta: Presupuesto de énfasis: en pantalla solo un bloque relleno de color, y es el aviso activo. Quitar la etiqueta del coche y los bordes de derrape. Con StuckKind activo, ocultar StateText y los puntos de agarre. El estado normal ('Parado', 'Agarre firme', 'Llano') no se muestra.
  - Evidencia: Capturas 08 y 11. DustlineMenu.cpp:911-924, 956-961, 1033, 1107-1112.
- **[media · M] Todas (paleta)** — El naranja Accent2 sirve para objetivo, distancia, explorado, nombre del motor, rótulo CHAPA, subida, ayudas activas, barra del toast y hover del primario. Orange() es un segundo naranja casi igual para 'empeora' en el Taller, que además mezcla rojo y naranja. El amarillo se usa a la vez para acción, selección, barras de dato, títulos y adornos.
  - Propuesta: Reglas: amarillo (255,212,0) = lo que se puede pulsar o está elegido; blanco = datos y títulos; ámbar = atención; rojo = peligro o empeora; verde = mejora; azul = tú y agua. Eliminar Accent2 como color de texto informativo y unificarlo con Orange() como Warn. Objetivo, explorado y motor, en blanco.
  - Evidencia: Capturas 02, 08, 11, 15 y 16. DustlineUI.h:17-22. DustlineMenu.cpp:585, 609, 966, 980, 1018, 1045. DustlineGarage.cpp:251, 258, 291.
- **[media · M] Menús, Taller, Ajustes, HUD (ruido decorativo)** — Se inclina casi todo (botones, chips, pestañas, datos, paneles, interruptores) y se suman barras de acento de 4, 7, 8 y 9 px en amarillo o naranja, etiquetas amarillas que no se pulsan ('OFF-ROAD', 'PARTIDA EN CURSO', 'VEHÍCULO') con aspecto de botón, y una línea diagonal. En Pausa hay 8 chips de datos antes del primer botón, y el último queda pisado por la ayuda de teclas.
  - Propuesta: La inclinación, solo en el logotipo, los títulos de pantalla y el botón primario. Quitar etiquetas, diagonal y lengüeta amarilla de Glass. Un único panel (Ink 80 %, sin barra). En Pausa, borrar los chips, lo que también arregla el solapamiento.
  - Evidencia: Capturas 02, 04, 07 y 16. DustlineUI.h:30 (kSkew). DustlineUI.cpp (Glass, lengüeta 46x4). DustlineMenu.cpp:580, 627, 684-687, 719.
- **[media · M] Todas (tipografía y contraste)** — Font() eleva a 17 cualquier tamaño menor, así que los rótulos de 14-16 pt no crean nivel secundario. Hay muchos tamaños sueltos (16 a 188) y frases enteras en mayúsculas condensadas. El texto Label3 (38 % de alfa) sobre el terreno no se lee ('EL TALLER (G) LA REPARA').
  - Propuesta: Cuatro tokens: Hero 96, Título 40, Cuerpo 22, Apoyo 17. Mayúsculas solo en títulos y botones; explicaciones en caja normal. Nada de Label3 sobre la escena 3D: si no merece leerse, se quita.
  - Evidencia: Capturas 11, 13 y 15 (en 15, el título MAPA queda pegado a la ayuda). DustlineUI.cpp:63. DustlineMenu.cpp:1021.

### Recortes
- **eliminar** · Numeración 01-05 y '›' de los menús: No informan ni tienen atajo visible.
- **eliminar** · Etiquetas amarillas decorativas, línea diagonal y lengüetas de panel: Compiten con las acciones y parecen pulsables.
- **eliminar** · Chips de datos en Pausa (clima, temperatura, sesión, viaje, chapa...): Retrasan llegar a Reanudar y provocan el solapamiento inferior.
- **eliminar** · Etiqueta permanente con el nombre del coche en el HUD: El jugador ya sabe qué coche lleva.
- **eliminar** · Bordes naranjas de derrape: Duplican el estado y gastan el color de aviso.
- **ocultar** · Clima, temperatura y altitud bajo el minimapa; RPM numéricas: No cambian ninguna decisión inmediata.
- **ocultar** · Panel de chapa con la carrocería intacta o casi (p. ej. 96 %): Mostrarlo solo al recibir un golpe o por debajo del 75 %.
- **fusionar** · Cajas de atasco, toast y aviso de terreno: Un solo carril de mensajes con prioridad: peligro, atasco, atención, información.

### Conservar
- Amarillo sobre negro con texto negro en la acción primaria: se lee al instante.
- La fuente DIN Condensed en velocidad, marcha, títulos y el logotipo inclinado.
- Velocidad grande en blanco abajo a la derecha, con la marcha al lado.
- Brújula superior e inclinómetro: gráficos, discretos y sin paneles.
- El selector amarillo de pestañas y opciones de Ajustes, y el botón 'Listo' siempre en el mismo estilo.
- Tarjetas del Taller: borde amarillo e 'INSTALADO', con diferencias en verde y rojo (+CV / −kg).
- Pintura como muestras de color sin texto.
- El mapa: limpio, con descubierto y sin descubrir distinguidos, y leyenda corta.

## jugador-impaciente · 5/10

Conducir es inmediato (una pulsación tras la carga, de hasta 8 s), pero cambiar ruedas (4 acciones conduciendo, 6 desde pausa) e ir a un punto (3, con gestos ocultos) obligan a leer y adivinar. El HUD y el taller enseñan todo a la vez y lo urgente se repite hasta tres veces.

### Hallazgos
- **[alta · M] Taller (entrada y categorías)** — Al entrar se abre en Motor con rayos X: tu coche desaparece y queda un chasis. Hay 14 pestañas en 4 filas y tres para ruedas (Ruedas, Neumáticos, Llantas), así que "cambiar ruedas" no tiene una respuesta única. El atajo anunciado "1-9" no cubre las 14.
  - Propuesta: Abrir con el coche entero y 4 grupos grandes: Ruedas (tamaño, goma, llanta), Aspecto (pintura, acabado, defensas, capó, luces), Potencia (motor, turbo), Terreno (suspensión, tracción, equipo). Ocultar Chasis/lastre. Rayos X solo al elegir motor. Quitar la barra de atajos superior.
  - Evidencia: 16, 18, 19; DustlineGarage.cpp:89 (14 categorías) y :403-404 (BuildTab(0) + SetXRay(true))
- **[alta · M] Mapa** — Para ir a un punto, el clic izquierdo sobre su nombre no hace nada (solo arrastra). Hay que adivinar clic derecho (marca) o ←/→, que solo recorre los puntos sin descubrir: no puedes elegir "Campamento" ni un mirador ya visitado. La ayuda es una línea de 5 instrucciones pegada al título.
  - Propuesta: Clic izquierdo sin arrastre en un punto (o en cualquier sitio) = destino, cerrar el mapa y avisar "Rumbo a X". Puntos con zona de clic grande y todos seleccionables. Dejar de ayuda solo "Clic: ir allí · M: cerrar" y quitar el botón Centrar y la leyenda.
  - Evidencia: 15; DustlineMenu.cpp:334-345 (izquierdo = arrastrar, derecho = marca); DustlineCarDrive.cpp:1251 (Open = solo !bFound)
- **[alta · M] HUD conduciendo** — Parado hay unos 14 elementos: nombre del coche, objetivo, brújula, minimapa, clima·temperatura·altitud, inclinómetro, "PARADO" enorme, superficie, "LLANO", marcha, velocidad, barra de rpm y 7 atajos. Los atajos no dicen cómo conducir (WASD) e incluyen presión y cabrestante. "A RUMBO: ARRANCA" sale con cualquier velocidad menor de 8 km/h, aunque mires al lado contrario.
  - Propuesta: Fijo: velocidad y marcha, minimapa y destino con distancia. Quitar nombre del coche, clima/altitud, rpm y brújula (o dejar solo ella, sin duplicar el minimapa). Inclinómetro, superficie, pendiente y estado solo cuando hay riesgo. Ayuda inicial: "WASD conducir · G taller · M mapa". Cambiar la frase por una flecha de dirección.
  - Evidencia: 08; DustlineMenu.cpp:1053 (A RUMBO solo mira SpeedKmh<8), :1058-1062 (7 atajos)
- **[alta · S] HUD atascado y avisos** — Atascado salen a la vez "ATASCADO" rojo abajo, una tarjeta central "ATASCADO…" con dos líneas y 4 opciones, y la banda "PENDIENTE FUERTE" con grados. El aviso temporal largo (cabrestante, dos líneas) cae sobre brújula, banda y minimapa.
  - Propuesta: Un solo aviso a la vez, por prioridad (volcado > atascado > riesgo > info), con una acción: "ATASCADO · pulsa R". Ocultar estado y banda mientras tanto. Toasts de una línea, corta, en una zona libre.
  - Evidencia: 11 (caso real: WarnLevel y StuckKind son independientes), 14; DustlineMenu.cpp:917-922 y :1140
- **[media · M] Taller (tarjetas de piezas)** — Solo se ven 4 tarjetas y el desplazamiento no tiene barra. En Defensas se salta directamente a las traseras y las delanteras quedan escondidas, con títulos de 3 líneas. Según el código, con mando no hay forma de enfocar ni elegir piezas ni cambiar de categoría (no se ha probado).
  - Propuesta: Separar delantera y trasera en dos filas. Nombres de 1-2 palabras, sin párrafo y con un solo dato. Mostrar todas en rejilla o dejar una tarjeta cortada visible. Con mando: LB/RB categoría, cruceta elegir, A montar, B salir.
  - Evidencia: 25, 18; DustlineGarage.cpp:388 (scroll a la pieza instalada, barra Collapsed); DustlineCarDrive.cpp:1680-1688 (cruceta → cierra; categorías solo 1-0/Q/E)
- **[media · S] Pausa** — A 1520x880 la barra de teclas se pinta encima de "Menú principal". Antes de llegar a Reanudar hay 8 fichas de datos (clima, grados, sesión, viaje, chapa…). Además, salir del taller abierto desde pausa vuelve a pausa: una pulsación más para conducir.
  - Propuesta: Quitar las 8 fichas y la barra de teclas. Cuatro botones: Seguir, Mapa, Taller, Ajustes (Menú principal dentro de Ajustes). "Listo" en el taller debe volver siempre a conducir si había partida.
  - Evidencia: 07; DustlineMenu.cpp:692-721 (fichas y barra), :509 (OpenGarageFrom vuelve a ShowPause)
- **[media · S] Menú principal y pausa** — Pueden verse dos botones amarillos (el primario fijo y el señalado), sin saber cuál se activa. Al pasar el ratón por "Taller" el foco queda en -1, e Intro activa el primero (Conducir/Reanudar), no el resaltado.
  - Propuesta: Un único resaltado: solo el elemento con foco va en amarillo. Al pasar el ratón, asignar MenuFocus al índice de ese botón. El foco inicial es el primero.
  - Evidencia: 02 y 07 (dos amarillos); DustlineUI.cpp:475-478; DustlineMenu.cpp Activate() usa 0 si el foco es <0

### Recortes
- **eliminar** · Chasis (lastre Aligerado/Reforzado/Blindado): Abstracto, sin valor visible para un jugador casual y suma una pestaña.
- **fusionar** · Neumáticos, Llantas, Acabado: Neumáticos y llantas dentro de Ruedas; acabado dentro de Pintura.
- **automatizar** · Presión de neumáticos (T): Bajar sola en barro, arena o nieve; elimina una tecla, avisos y texto de ayuda.
- **automatizar** · Reductora, bloqueo de diferencial y cambio manual: Con manejo arcade, el juego decide; dejar las teclas como opción oculta.
- **ocultar** · Cabrestante (F/V/X): Tres teclas. Mostrar solo al estar atascado, con una tecla que engancha y recoge; R como salida principal.
- **eliminar** · Fichas de la pausa y clima/temperatura/altitud/rpm del HUD: Información que no cambia ninguna decisión.
- **fusionar** · "Todo de serie" y "Categoría de serie": Un solo "Restaurar" discreto con deshacer; "Todo de serie" borra la personalización de un clic y la guarda.
- **ocultar** · Ajustes: FOV, opacidad y tamaño de interfaz, líneas de velocidad, indicador de daños, zona muerta, escala de render: Mandarlos a "Avanzado".

### Conservar
- Carga con barra y un solo consejo; después Intro = Conducir
- G abre el taller desde la conducción, "Listo" grande y vuelve directo a conducir
- Tarjetas de pieza con diferencias en verde/naranja, vista previa al pasar el ratón y marca INSTALADO
- Taller gratis y que además repara la chapa
- Minimapa y tarjeta de destino con distancia grande
- Velocidad y marcha muy grandes abajo a la derecha
- Estilo visual: amarillo para la acción principal y tipografía grande e inclinada

## recortes · 5/10

La base visual es buena, pero Dustline enseña telemetría de simulador mientras por defecto juega en arcade: el HUD, el Taller (14 pestañas) y los Ajustes piden leer mucho antes de actuar. El recorte de más impacto es un HUD mínimo (velocidad, minimapa/objetivo y un solo aviso), el Taller en 4 grupos y los Ajustes en una sola página con «Avanzado».

### Hallazgos
- **[critica · M] HUD conduciendo** — Aun parado hay unos 15 datos: nombre del coche, objetivo con tiempo, brújula, minimapa, clima·°C·altitud, inclinómetro, estado («PARADO»), superficie, pendiente, marcha, velocidad, RPM, turbo y 7 atajos. Al conducir se suman puntos de agarre, deriva y etiquetas ABS/TC/ESC. Nada destaca salvo por tamaño.
  - Propuesta: HUD por defecto: velocidad y marcha, minimapa con distancia al objetivo y un hueco de aviso. Quitar nombre del coche, «PARADO/AGARRE FIRME», superficie, pendiente/«LLANO», deriva, RPM, barra de turbo, clima·°C·altitud y tiempo estimado. El inclinómetro solo si la escora pasa de unos 12°. La telemetría actual pasa a un modo «HUD completo».
  - Evidencia: 08_hud_parado, 11_hud_atascado; DustlineMenu.cpp:951-1022 y 1033-1064
- **[alta · M] HUD, avisos** — El mismo problema se dice varias veces. Atascado sale como «ATASCADO» grande abajo a la izquierda y otra vez en la caja central, con los puntos de rueda duplicados, y a la vez puede salir la banda de pendiente. Alerta roja, banda de terreno, tracción y toast tienen condiciones independientes y no hay prioridad (la captura 13 es un caso forzado; la 11 es plausible).
  - Propuesta: Un solo hueco central con prioridad: volcado/motor > caída/vuelco > atascado > agua/barro/pendiente > toast. Frase de máximo 4 palabras y una sola tecla (p. ej. «ATASCADO · F cabrestante»). Quitar el StateText y los puntos duplicados mientras haya aviso.
  - Evidencia: 11_hud_atascado; DustlineMenu.cpp:895-930, 961-963, 1024; DustlineCarState.cpp (StateText y WarnText se calculan por separado)
- **[alta · M] Taller** — 14 categorías como etiquetas pequeñas en 4 filas, todas al mismo nivel, más dos botones «de serie». La ayuda dice «1-9», así que desde Defensas en adelante el número no está anunciado. Es la pantalla central de la visión y la que más obliga a leer.
  - Propuesta: 4 grupos grandes: Aspecto (pintura y acabado, llantas, luces, defensas, equipo, capó), Ruedas (tamaño, neumático), Motor (motor y turbo), Chasis (suspensión, tracción, lastre). Abrir en Aspecto. Un solo «Restaurar de serie» discreto. Tarjetas con nombre y 1 efecto, sin párrafo.
  - Evidencia: 16_taller_motor, 23_taller_equipo, 25_taller_defensas; DustlineGarage.cpp:89, 406, 463
- **[alta · S] Ajustes · Juego y Gráficos** — Con «Manejo arcade» activado (por defecto) el código fuerza ABS y control de tracción, así que esos dos interruptores no hacen nada. Alrededor hay 8 opciones de interfaz, 3 volúmenes y textos explicativos largos, todo en una lista con scroll.
  - Propuesta: Una página «Básico»: Conducción (Arcade/Simulación), Calidad, Pantalla completa, Volumen, HUD (Mínimo/Completo/Oculto). ABS, TC y cambio manual solo visibles en Simulación. El resto va a «Avanzado». Borrar el párrafo sobre el clima.
  - Evidencia: 04_ajustes_juego; DustlineCarDrive.cpp:1234; DustlineSettings.h:21; DustlineMenu.cpp:751-777
- **[alta · M] Conducción, controles** — Hay 19 teclas reasignables y cerca de la mitad son mecánica de simulador: diferenciales, reductora, subir/bajar marcha, presión y 3 de cabrestante. La barra inicial anuncia Presión y Cabrestante como si fueran básicos.
  - Propuesta: En arcade: bloqueo, reductora y presión automáticos según superficie y pendiente. Cabrestante de una tecla (F engancha, recoge solo y suelta al salir). La barra inicial queda en 3 entradas: R Enderezar, G Taller, M Mapa.
  - Evidencia: 05_ajustes_controles, 08_hud_parado; DustlineSettings.h:47; DustlineCarDrive.cpp:1505-1513; DustlineMenu.cpp:1060
- **[alta · S] Pausa** — Antes de «Reanudar» hay 8 fichas de datos (coche, clima, temperatura, suelo, viaje, sesión, explorado, chapa). Con ellas y 5 botones no cabe: «Menú principal» queda pisado por la fila de ayudas de teclado.
  - Propuesta: Quitar las 8 fichas (como mucho «Explorado 4/10»). Botones: Reanudar (grande), Taller, Mapa, Ajustes, y «Salir al menú» pequeño. Quitar la fila de ayudas.
  - Evidencia: 07_pausa; DustlineMenu.cpp:678-723
- **[media · S] Menú principal** — La ayuda promete «Esc · Ajustes y pausa», pero en el menú principal Esc no hace nada. Además hay 4 ayudas de teclado, versión y motor, eslogan y estadísticas compitiendo con «Conducir».
  - Propuesta: Quitar la fila de ayudas, «Unreal Engine 5.8», el eslogan y las estadísticas. «Salir» pequeño. Dejar Conducir dominante, Taller segundo y el selector de coche. O hacer que Esc abra Ajustes.
  - Evidencia: 02_menu_principal; DustlineMenu.cpp:631; OnEscape (~DustlineMenu.cpp:518-530) sin caso Main

### Recortes
- **ocultar** · Telemetría del HUD: estado, superficie, pendiente, deriva, puntos de agarre, etiquetas ABS/TC/ESC, RPM, turbo, clima/°C/altitud, nombre del coche, bordes naranjas, líneas de velocidad: Solo en «HUD completo». El sonido y la cámara ya transmiten gran parte.
- **fusionar** · Interruptores de velocímetro, minimapa, daños, opacidad, tamaño, líneas de velocidad y atajos: Un selector Mínimo/Completo/Oculto (H) sustituye 7 ajustes; el tamaño puede quedar en Avanzado.
- **automatizar** · Bloqueo de diferenciales, reductora, presión de neumáticos, ABS, TC y cambio manual: En arcade se deciden solos (ABS y TC ya lo hacen); a mano solo en Simulación.
- **fusionar** · Cabrestante (F, V, X y sticks): Una acción contextual que se ofrece solo al atascarse.
- **fusionar** · Categorías Turbo, Acabado, Llantas y Capó del Taller: Turbo en Motor, Acabado en Pintura, Llantas en Ruedas y Capó en Aspecto. De 14 pestañas a 4 grupos.
- **ocultar** · VSync, límite de fps, antialiasing, escala de render, campo de visión, unidades, vibración de cámara, volúmenes de música e interfaz, zona muerta, sensibilidad y reasignación de teclas: Se tocan una vez o nunca: plegar en «Avanzado».
- **eliminar** · Fichas de la pausa, pestaña «Acerca de», versión/motor y estadísticas del menú principal: No ayudan a decidir nada. Los créditos pueden quedar como enlace al pie de Ajustes.
- **ocultar** · Daños: silueta, % de chapa y «el taller la repara»: Mostrar unos segundos tras un golpe o con daño grave, sin texto permanente. La reparación sigue en el Taller.

### Conservar
- Menú principal con el coche real de fondo, «Conducir» como primer botón amarillo y selector de coche con 3 barras
- Estilo visual coherente (amarillo, cursiva condensada, alto contraste)
- Taller libre sin créditos, vista previa al pasar el ratón, cifras de potencia/peso/velocidad/altura y marca «Instalado»
- Pintura por muestras de color: se usa sin leer
- Mapa a pantalla completa con objetivo, puntos por descubrir y marca propia
- Minimapa, objetivo automático con distancia y aviso de descubrimiento
- R para enderezar o mantener para volver al campamento, G Taller, M Mapa, C cámara, H modo foto
- Alerta roja grande para volcado o motor ahogado, con la tecla que lo resuelve
- Clima automático sin menú, y los 7 vehículos

## accesibilidad · 5/10

La base es buena (cifras grandes, amarillo sobre negro, opciones de tamaño y opacidad), pero al conducir casi todo se explica con párrafos en mayúsculas repartidos en varios sitios, y parte de la información depende solo del color. Faltan además lo básico de accesibilidad: un control real del movimiento de cámara, pausa automática y menús completos con mando.

### Hallazgos
- **[alta · M] HUD: atascado, barro, cabrestante** — Un mismo problema sale en 3 o 4 sitios a la vez (aviso superior, rótulo de estado, caja central y notificación a la derecha), todo con frases largas en mayúsculas que no se pueden leer conduciendo. La notificación además tapa el aviso central y el minimapa.
  - Propuesta: Una sola zona de aviso y un aviso cada vez, por prioridad. Formato: icono grande, 1 o 2 palabras y tecla o botón (p. ej. «ATASCADO · R»). Quitar la caja TractionW y los subtítulos explicativos. La notificación no debe aparecer mientras haya un aviso, ni pisarlo.
  - Evidencia: 11_hud_atascado (pendiente, «ATASCADO» y caja central a la vez); 14_hud_cabrestante (la notificación tapa «Zona de barro» y el minimapa; escena forzada, pero la coincidencia es posible). DustlineMenu.cpp:907-924, 1024-1028, 1064-1070.
- **[alta · S] Cámara / Ajustes > Juego** — «Vibración de cámara» solo apaga la sacudida de los golpes. Siguen activos el temblor continuo del suelo, el balanceo de hasta 6° al derrapar, la apertura de campo de +13° con la velocidad y el desenfoque de movimiento. Quien se marea no puede evitarlo, y la vibración del mando tampoco se puede apagar.
  - Propuesta: Un único interruptor «Reducir movimiento» que ponga a cero temblor, balanceo, apertura de campo, desenfoque y líneas de velocidad (sustituye a «Vibración de cámara» y «Líneas de velocidad»). Añadir un interruptor «Vibración del mando».
  - Evidencia: DustlineCarDrive.cpp:1154 (campo de visión), 1174 (única parte que respeta bShake), 1176-1179 (temblor y balanceo sin condición); DustlineGameMode.cpp:77 (MotionBlurAmount 0.15); DustlineCarState.cpp:139-151; DustlineMenu.cpp:756.
- **[alta · S] Conducción (pausa)** — El juego solo se pausa desde sus propios menús o con el mapa. No encontré nada que pause al perder el foco (Cmd+Tab) ni al desconectarse el mando, así que el coche puede seguir rodando y caer o volcar.
  - Propuesta: Abrir Pausa automáticamente al desactivarse la app y al desconectarse el mando.
  - Evidencia: Las únicas asignaciones de bPaused están en DustlineMenu.cpp:485-509. Una búsqueda de eventos de foco, activación o conexión de mando en los .cpp de Source/Dustline no da resultados. No probado en ejecución.
- **[alta · S] HUD: puntos de agarre y avisos de terreno** — El agarre por rueda se distingue solo por verde, ámbar y rojo, indistinguible para daltonismo rojo-verde. En los avisos, nivel 1 y 2 comparten título y se diferencian por el fondo (ámbar o salmón). El texto blanco sobre ese salmón tiene un contraste de unos 2,3:1.
  - Propuesta: Agarre: relleno que crece o rueda con trama y contorno al perder agarre, sin verde. Nivel 2: rojo oscuro (Col(200,30,25)), icono de peligro, parpadeo lento y sonido. Nivel 1: ámbar sin icono de peligro.
  - Evidencia: DustlineMenu.cpp:962-968 (color de GripDot), 1025-1028 (FLinearColor(1,0.24,0.20) es lineal y se ve salmón); 09 y 11 (puntos verde y rojo); 13 («Peligro de vuelco» blanco sobre salmón).
- **[alta · L] Taller, Ajustes y avisos con mando** — El mando solo recorre el menú principal y la pausa. En Ajustes solo cambia de pestaña, y en el Taller no encontré forma de elegir pestaña, pieza ni color sin ratón o teclado. Los avisos y atajos dicen «PULSA R» o «(G)» aunque se juegue con mando.
  - Propuesta: Foco navegable en Taller (LB/RB categoría, cruceta pieza o color, A instalar, B salir) y en las filas de Ajustes. Mostrar el glifo según el último dispositivo usado.
  - Evidencia: DustlineCarDrive.cpp:1684-1706 (Nav solo en Main/Pause; el Taller usa 1-9, Q y E); ninguna referencia a Gamepad en DustlineGarage.cpp; DustlineMenu.cpp:902 y 1057-1061. No probado con mando.
- **[media · S] HUD: textos secundarios** — Superficie, deriva, RPM, «EL TALLER (G) LA REPARA» y las siglas TC/ESC son texto pequeño, gris o naranja, directamente sobre el paisaje. Sobre follaje o nieve no se leen y añaden ruido.
  - Propuesta: Quitar del HUD RPM, deriva, temperatura, altitud y la frase del taller. Dejar velocidad, marcha, objetivo, minimapa y un aviso. Lo que quede, con placa oscura y opacidad plena. Las ayudas activas, como iconos.
  - Evidencia: 11 (la frase de «Chapa» es ilegible sobre el follaje); 10 (TC ESC diminuto). DustlineUI.h:16 (Label3 con alfa 0,38); DustlineMenu.cpp:888, 996-1022.
- **[media · S] Pausa y HUD: barras de atajos** — En Pausa la barra de teclas se monta sobre «Menú principal», que queda cortado y con el objetivo de clic tapado. En el HUD la barra de 7 atajos cubre las RPM, la deriva y las ayudas al empezar a conducir.
  - Propuesta: En Pausa, quitar las etiquetas de datos (clima, viaje, sesión, chapa) para subir los botones, y quitar la barra de teclas. En el HUD, sustituir los 7 atajos por «Esc Pausa» y listar los controles en Pausa o Ajustes.
  - Evidencia: 07_pausa (solape visible); 09 y 10 (barra sobre deriva, TC/ESC y RPM). DustlineMenu.cpp:1055-1062.

### Recortes
- **fusionar** · Caja central de tracción/atascado (TractionW): Repite el rótulo «ATASCADO» y los puntos de agarre; debe ser el aviso único.
- **eliminar** · RPM, deriva en grados, temperatura y altitud: No cambian ninguna decisión rápida.
- **ocultar** · Barra de 7 atajos en el HUD: Tapa datos; basta con «Esc Pausa».
- **fusionar** · «Líneas de velocidad» y «Vibración de cámara»: Pasan a un solo «Reducir movimiento», más completo.
- **eliminar** · Opacidad de la interfaz: Bajarla (hasta 40 %) solo empeora la lectura; el tamaño sí es útil.
- **ocultar** · Puntos de agarre por rueda: Es información de experto y depende del color; mostrar solo en simulación.
- **automatizar** · Pausa al perder foco o mando: No debe depender de que se pulse Esc a tiempo.
- **mantener** · Tamaño de la interfaz: Es la principal ayuda de legibilidad.

### Conservar
- Velocidad y marcha gigantes abajo a la derecha: se leen sin mirar.
- Menú principal y pausa con botones enormes, navegables con teclado y mando.
- Amarillo con texto negro para la selección: contraste alto, y la selección se distingue por relleno, no solo por tono.
- En el mapa, los lugares sin descubrir llevan «?» además del color.
- La pieza instalada se marca con la etiqueta «INSTALADO» además del borde.
- El mapa pausa el juego.
- Las opciones de tamaño de interfaz, campo de visión, teclas reasignables y los volúmenes separados.
- La banda de aviso de vuelco, grande y centrada: mantener su posición y tamaño.

## onboarding · 4/10

No hay revelación progresiva: el interruptor «Manejo arcade» (activado por defecto) cambia la física y la cámara, pero HUD, taller y ajustes enseñan lo mismo al novato y al experto. Además, leyendo el código (sin ejecutar el juego), al apagar el arcade el teclado deja de acelerar y girar.

### Hallazgos
- **[critica · S] Modo simulación (Ajustes > Juego)** — Con «Manejo arcade» apagado, el teclado no acelera, ni frena, ni gira: el `else` que alimenta KeyThr/KeySteer ha quedado dentro de un comentario. El «modo experto» está roto con teclado.
  - Propuesta: Pasar el comentario a su propia línea y dejar el `else { Ramp(...) }` como código. Probar en el juego con arcade apagado.
  - Evidencia: DustlineCarDrive.cpp:1487: `if (bArcade) {...}   // ... else { Ramp(KeyThr...); Ramp(KeySteer...); }`. No hay más asignaciones que la puesta a cero de :1534. Verificado solo por lectura.
- **[alta · M] Ajustes > Juego (modo)** — El modo sencillo/experto es un interruptor enterrado a mitad de página y solo afecta a la conducción. En arcade, ABS y control de tracción se fuerzan a encendido, pero sus interruptores siguen visibles y no hacen nada.
  - Propuesta: Un único selector arriba, «Sencillo | Simulación», que gobierne también HUD, teclas y taller. En Sencillo: ocultar ABS, TC, cambio manual, presión, bloqueo y reductora (o automatizarlos).
  - Evidencia: 05/04_ajustes; DustlineCarDrive.cpp:1233-1234 fuerza bAbs/bTc; DustlineMenu.cpp:759-762; el HUD (:860-1144) no consulta bArcade.
- **[alta · M] HUD en marcha y parado** — Parado en llano hay coche, objetivo, ETA, brújula, minimapa, clima, temperatura, altitud, inclinómetro, grados, estado, superficie, pendiente, marcha, velocidad y RPM. Se lee «PARADO» y «LLANO», que no informan de nada.
  - Propuesta: Sencillo por defecto: velocidad, minimapa y objetivo con distancia. Inclinómetro y pendiente solo a partir de unos 10°; estado solo si algo va mal; chapa solo unos segundos tras un golpe. Quitar nombre del coche, temperatura, altitud, RPM, turbo y ETA (pasan a Simulación).
  - Evidencia: 08_hud_parado; DustlineMenu.cpp:951-1010, 1033, 1053, 1092, 1211-1216.
- **[alta · M] HUD atascado y avisos** — Atascado aparecen a la vez «ATASCADO» abajo, otra tarjeta «ATASCADO» con cuatro soluciones, dos esquemas de cuatro ruedas, «PENDIENTE FUERTE», chapa y objetivo. No se sabe qué pulsar. El aviso breve largo, además, tapa el minimapa.
  - Propuesta: Un solo canal de avisos con prioridad: una frase y una sola tecla («Atascado · F cabrestante», y si falla, «R»). Mientras esté activo, ocultar estado, puntos de agarre, aviso de pendiente y objetivo. Aquí es donde enseñar cabrestante, bloqueo y presión.
  - Evidencia: 11_hud_atascado (caso posible: StuckKind no excluye WarnW); DustlineMenu.cpp:920, 961, 990, 1024, 1138-1141; 13 (toast sobre minimapa, :1135 y :1140).
- **[media · S] HUD: barra de atajos** — Siete atajos de golpe, incluidos Presión y Cabrestante que aún no hacen falta, y vuelven 11 s cada vez que se reanuda.
  - Propuesta: La primera vez, solo «Esc Pausa · M Mapa». El resto, pista suelta en el momento útil (barro: T; atasco: F; volcado: R). No repetirla al reanudar.
  - Evidencia: 08_hud_parado; DustlineMenu.cpp:509 (RestartHintTimer en Resume), 1058-1061.
- **[alta · M] Taller** — 14 categorías planas con el mismo peso, técnicas mezcladas con estéticas. Se abre en Motor. Con motor eléctrico, Turbo sigue ofreciendo tarjetas que no hacen nada, cada una con «(no aplica a motores eléctricos)».
  - Propuesta: Cuatro grupos: Aspecto (pintura, acabado, llantas, capó, luces), Ruedas (ruedas, neumáticos, suspensión), Motor (motor, turbo) y Equipo (defensas, snorkel, baca). Abrir en Aspecto. Ocultar Turbo en eléctricos. Tracción y Chasis solo en Simulación. Las 4 cifras, solo en Motor y Ruedas.
  - Evidencia: 16, 17, 21_taller; DustlineGarage.cpp:89, 115-116, 415.
- **[media · M] Ajustes** — Juego mezcla cámara, asistencias, clima explicado, sonido e interfaz (unas 18 opciones con texto). Controles lista unas 20 teclas reasignables más el mando. Lo importante no destaca.
  - Propuesta: Primera vista: modo, cámara, volumen, calidad y pantalla completa. El resto bajo «Avanzado» plegado. Quitar el párrafo del clima. En Controles, mostrar solo acelerar, frenar, girar, enderezar y cámara; lo demás plegado.
  - Evidencia: 03, 04, 05_ajustes; DustlineMenu.cpp:749-891.

### Recortes
- **fusionar** · Opacidad y tamaño de interfaz, líneas de velocidad, indicador de daños, mostrar velocímetro/atajos: Un solo selector «Interfaz: Mínima / Completa / Oculta» (H) cubre casi todo.
- **ocultar** · ABS y control de tracción: En arcade están forzados; solo tienen sentido en Simulación.
- **automatizar** · Presión de neumáticos, bloqueo de diferencial y reductora: En Sencillo deben activarse solos en barro, arena o atasco.
- **fusionar** · Recoger y soltar cable con teclas propias: En Sencillo basta F para enganchar y el gas para recoger.
- **ocultar** · Temperatura, altitud, RPM, barra de turbo, deriva y ETA en el HUD: No cambian ninguna decisión en modo sencillo.
- **ocultar** · Turbo con motor eléctrico: No tiene efecto.
- **ocultar** · Categorías Tracción y Chasis del taller: Ajustes de experto, sin cambio visual claro.
- **eliminar** · Párrafo sobre el clima en Ajustes: Es texto explicativo, no un ajuste.

### Conservar
- Menú principal: Conducir primero y resaltado, ficha del coche con tres barras
- Pausa con Reanudar y Mapa destacados (conviene quitar las fichas de datos y evitar que la barra de teclas pise «Menú principal»)
- Objetivo con distancia grande, brújula y minimapa
- Velocidad y marcha grandes abajo a la derecha
- Avisos, chapa y puntos de agarre que ya aparecen solo por condición: es el patrón que hay que extender
- Taller: tarjetas con diferencias +/− en verde y rojo, «Instalado», prueba al pasar el ratón y vista de rayos X
- Mapa limpio con los puntos «?» por descubrir
- Manejo arcade activado por defecto

## referencia · 5/10

Dustline tiene buena identidad visual y un Taller gratuito con efecto medible, pero enseña a la vez lo que el género reparte por contexto. art of rally casi no tiene HUD, Forza Horizon se queda en mapa y velocidad, y SnowRunner deja sus herramientas para cuando hacen falta (patrones citados de memoria, no comprobados ahora).

### Hallazgos
- **[alta · M] HUD de conducción** — Hay unos diez bloques fijos o casi fijos. El estado ('PARADO', 'AL LÍMITE') va a 58 pt, más grande que los avisos de peligro (40 pt), y dice lo que ya se ve.
  - Propuesta: Patrón art of rally/Forza: dejar fijos solo velocidad y marcha, minimapa y objetivo (una línea). Quitar el estado gigante, la superficie, la etiqueta del coche, clima/temperatura/altitud, el número de RPM, la barra de turbo y la brújula (ya hay minimapa). El inclinómetro y la pendiente, solo al pasar de unos 15°.
  - Evidencia: 08_hud_parado.jpg; DustlineMenu.cpp:961-995 (columna de estado), 1010 (clima y altitud), 1030-1033, 1137-1138
- **[alta · M] HUD: avisos** — Toast, aviso de terreno, tarjeta de atasco y estado compiten. El toast tapa la brújula, el minimapa y parte del aviso. El aviso de barro pide pulsar T, y al pulsarla sale un toast largo encima. 'ATASCADO' aparece dos veces a la vez.
  - Propuesta: Un solo hueco de mensaje con prioridad: peligro > atasco > información. Cada mensaje con un título de 2-3 palabras y como mucho una tecla. Los toasts cortos ('PRESIÓN BAJA') y en otra zona. Quitar el 'ATASCADO' de la columna de estado cuando ya sale la tarjeta.
  - Evidencia: 11_hud_atascado.jpg (pendiente, tarjeta y 'ATASCADO' a la vez); 12 y 14 (solapes, con avisos forzados); DustlineCarState.cpp (Sub de barro '(T)') + DustlineCarDrive.cpp:1507-1511; DustlineMenu.cpp:1139-1142
- **[alta · M] Controles y HUD en modo arcade** — El manejo arcade viene activado, pero se siguen ofreciendo herramientas de simulador: presión, cabrestante con tres teclas, bloqueo, reductora y siglas ABS/TC/ESC. La barra de ayuda lista 7 atajos y tapa las RPM y la columna de estado.
  - Propuesta: Patrón SnowRunner simplificado: en arcade, ocultar presión, bloqueo, reductora y siglas. Una sola tecla contextual (F, cabrestante que engancha y recoge solo) que aparece únicamente al atascarse. La barra de ayuda, solo con Esc, M y G. El modo simulación conserva todo.
  - Evidencia: DustlineSettings.h:21 (bArcade=true); DustlineMenu.cpp:982-995, 1055-1062; 10_hud_riesgo_vuelco.jpg (ayuda sobre las RPM y 'TC ESC')
- **[alta · M] Taller: categorías** — Hay 14 pestañas de texto del mismo peso en cuatro filas, con lo mecánico y lo estético mezclado. La ayuda dice '1-9' para 14 categorías.
  - Propuesta: Agrupar en 4: Aspecto (pintura, acabado, llantas, capó, luces), Accesorios (defensas, baca, snorkel), Ruedas (tamaño, neumático, suspensión) y Motor (motor, turbo, tracción). Chasis/lastre, fuera. Abrir por Aspecto, con la cámara por categoría como en la referencia.
  - Evidencia: 16_taller_motor.jpg; DustlineGarage.cpp:89 y 464; Referencia_Offroad_Sim_7dic.md §4 (8 categorías y cámara por categoría)
- **[media · M] Taller: tarjetas** — Para elegir hay que leer: títulos enormes en 2-3 líneas y descripción con cifras, sin imagen. Defensas mezcla delanteras y traseras en un carrusel de 4 visibles y repite el prefijo 'Trasera:' en cada tarjeta.
  - Propuesta: Patrón de la referencia: miniatura, nombre de 1-2 palabras y un clic para probar. Como mucho un dato (+/- CV o kg). Separar Delantera y Trasera en dos filas. La descripción larga, solo en la pieza seleccionada.
  - Evidencia: 25_taller_defensas.jpg, 23_taller_equipo.jpg; DustlineGarage.cpp:178-186
- **[media · S] Menú principal y Pausa** — Dos botones amarillos compiten (Conducir y Taller; Reanudar y Mapa). La pausa abre con 8 fichas de datos que empujan el menú hasta que la barra de teclas pisa 'Menú principal'.
  - Propuesta: Patrón Forza/art of rally: un único botón primario grande y el resto neutros. Quitar las fichas de la pausa (como mucho 'Explorado 4/10') y el 'Salir al menú' como fila pequeña. En el inicio, quitar el eslogan y los km recorridos.
  - Evidencia: 07_pausa.jpg (solape visible), 02_menu_principal.jpg
- **[media · S] Mapa** — Las instrucciones arrancan pegadas al título 'MAPA' y ocupan la cabecera con cinco órdenes, más una leyenda de cuatro colores. Lo importante, a dónde ir, no destaca.
  - Propuesta: Patrón Forza: clic en un punto para fijar destino y ficha con nombre y distancia. Instrucciones reducidas a 2-3 glifos abajo ('clic: ir', 'Esc: cerrar'). Leyenda fuera o mínima y el destino activo resaltado en grande.
  - Evidencia: 15_mapa.jpg; DustlineMenu.cpp:1085

### Recortes
- **ocultar** · Estado de conducción gigante, superficie, deriva, agarre por rueda y siglas ABS/TC/ESC: Es telemetría de simulador. Solo debe quedar en el modo simulación.
- **eliminar** · Clima, temperatura, altitud, RPM, turbo y etiqueta del coche en el HUD: No cambian ninguna decisión al volante.
- **fusionar** · Brújula superior: Duplica al minimapa y a la tarjeta de objetivo. El rumbo al destino puede ir como flecha en el minimapa.
- **automatizar** · Presión de neumáticos, bloqueo de diferencial y reductora: En arcade el juego puede decidirlos según el terreno.
- **automatizar** · Cabrestante (F, V, X): Una sola tecla contextual al atascarse que enganche y recoja.
- **fusionar** · Chasis/lastre y turbo como categorías propias: El lastre aporta poco al jugador y el turbo cabe dentro de Motor.
- **fusionar** · Pintura, acabado y llantas como tres pestañas: Todo es aspecto y cabe en una sola categoría.
- **mantener** · Aviso de peligro (vuelco, caída, vadeo): Es útil, calculado por la física, y es el patrón central del juego de referencia.

### Conservar
- Identidad visual (amarillo, cursiva inclinada, paneles oscuros)
- Velocidad enorme abajo a la derecha y la marcha al lado
- Aviso central de terreno con título corto y color ámbar o rojo, calculado por la física
- Taller gratuito, accesible con G en cualquier momento, sin créditos
- Cifras con variación en verde o rojo y las cuatro fichas de potencia, peso, velocidad y altura
- Muestras de color de Pintura: se elige sin leer
- Mapa a pantalla completa con pistas y puntos 'Río ?' por descubrir
- Menú principal con Conducir arriba e Intro para entrar al momento
