extends Control

var jugador = null
var monstruo = null
var stick_id = -1
var stick_c = Vector2(0, 0)
var stick_p = Vector2(0, 0)
var fuente
const R_STICK = 70.0

func _ready():
	fuente = get_font("font", "Label")

func _process(delta):
	update()

func _tam():
	return get_viewport_rect().size

func _b_ataque():
	var s = _tam()
	return Vector2(s.x - 120, s.y - 140)

func _b_esq():
	var s = _tam()
	return Vector2(s.x - 250, s.y - 80)

func _fin():
	if jugador == null:
		return false
	return jugador.muerto or (monstruo != null and monstruo.hp <= 0.0)

func _input(ev):
	if jugador == null:
		return
	if ev is InputEventScreenTouch:
		if ev.pressed:
			if _fin():
				get_tree().reload_current_scene()
				return
			var p = ev.position
			if p.distance_to(_b_ataque()) < 64.0:
				jugador.atacar()
			elif p.distance_to(_b_esq()) < 50.0:
				jugador.esquivar()
			elif p.x < _tam().x * 0.5 and stick_id == -1:
				stick_id = ev.index
				stick_c = p
				stick_p = p
				jugador.dir_mov = Vector2(0, 0)
		elif ev.index == stick_id:
			stick_id = -1
			jugador.dir_mov = Vector2(0, 0)
	elif ev is InputEventScreenDrag:
		if ev.index == stick_id:
			var d = ev.position - stick_c
			if d.length() > R_STICK:
				d = d.normalized() * R_STICK
			stick_p = stick_c + d
			jugador.dir_mov = d / R_STICK

func _barra(x, y, w, h, frac, color):
	draw_rect(Rect2(x - 2, y - 2, w + 4, h + 4), Color(0.78, 0.66, 0.35))
	draw_rect(Rect2(x, y, w, h), Color(0.08, 0.04, 0.04))
	draw_rect(Rect2(x, y, w * clamp(frac, 0.0, 1.0), h), color)

func _texto(pos, txt, escala, color):
	draw_set_transform(pos, 0.0, Vector2(escala, escala))
	draw_string(fuente, Vector2(0, 0), txt, color)
	draw_set_transform(Vector2(0, 0), 0.0, Vector2(1, 1))

func _draw():
	if jugador == null:
		return
	var s = _tam()
	_barra(24, 20, 240, 14, jugador.hp / jugador.hp_max, Color(0.75, 0.12, 0.1))
	_barra(24, 44, 190, 10, jugador.st / jugador.st_max, Color(0.2, 0.65, 0.25))
	if monstruo != null:
		var w = 420.0
		_texto(Vector2(s.x / 2 - 60, s.y - 56), monstruo.nombre, 1.3, Color(0.95, 0.9, 0.8))
		_barra(s.x / 2 - w / 2, s.y - 44, w, 12, monstruo.hp / monstruo.hp_max, Color(0.8, 0.15, 0.1))
	if stick_id != -1:
		draw_circle(stick_c, R_STICK, Color(1, 1, 1, 0.12))
		draw_circle(stick_p, 30, Color(1, 1, 1, 0.35))
	else:
		draw_circle(Vector2(130, s.y - 120), R_STICK, Color(1, 1, 1, 0.07))
	draw_circle(_b_ataque(), 60, Color(0.8, 0.2, 0.15, 0.35))
	_texto(_b_ataque() + Vector2(-34, 6), "ATACAR", 1.2, Color(1, 1, 1, 0.9))
	draw_circle(_b_esq(), 46, Color(0.2, 0.5, 0.8, 0.35))
	_texto(_b_esq() + Vector2(-34, 6), "ESQUIVA", 1.1, Color(1, 1, 1, 0.9))
	if _fin():
		draw_rect(Rect2(0, 0, s.x, s.y), Color(0, 0, 0, 0.55))
		var msg = "HAS CAIDO"
		var col = Color(0.85, 0.15, 0.1)
		if not jugador.muerto:
			msg = "ZARPAFUEGO CAZADO"
			col = Color(0.95, 0.8, 0.3)
		_texto(Vector2(s.x / 2 - 130, s.y / 2 - 10), msg, 2.5, col)
		_texto(Vector2(s.x / 2 - 80, s.y / 2 + 40), "TOCA PARA REINTENTAR", 1.2, Color(1, 1, 1, 0.8))
