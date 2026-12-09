# Pendientes del plugin MHP3rd

## Por probar
- Furia de sangre (SELECT + triangulo) y borde rojo
- Records por monstruo
- Menu por pestanas y depuracion

## Siguiente
- Probar Vampiro completo (robo de vida y doble dano)
- Probar animaciones del Vampiro y robo de vida
- Gremio del Cazador
- Detectar la captura
- Gremio del Cazador y despues uno cada vez
- Separar el dano propio del de los gatos (incierto)

## Hecho
- Doble dano del Vampiro comprobado en el juego
- Vida (09649B16, roja 09649B56, max 09649B58) y aguante (float 09649DF0, max 0964A49A)
- Records por monstruo comprobados
- Barra de jefe con marco, capturable al 20%, solo en mi zona (A)
- Dano, combo, DPS, resumen con rango, auto-recoger
- Funciona en multijugador (cuenta el dano de todos)

## Clase Arco (plan, a distancia)
- Nombre provisional: Cazador de Sombras / Arquero. Habilidades SELECT+TRI/CIR/CUAD/X.
- TRI: Flecha Perforante (dano x en linea, ignora parte de defensa). CIR: Lluvia de flechas (dano repartido en 3 s). CUAD: Marca de presa (+dano a ese monstruo por tiempo). X: Voltereta (reusa el Dash de Samurai hacia atras).
- Recurso: barra de Enfoque, sube con flechas que impactan en puntos debiles, baja al recibir dano.
- Pendiente: grabacion con arco (R, cargar, disparar) para detectar tipo de arma y flechas.
