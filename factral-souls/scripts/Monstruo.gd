extends KinematicBody

var U = preload("res://scripts/Util.gd")
var jugador = null
var hp = 320.0
var hp_max = 320.0
var radio = 1.6
var estado = 0
var t = 0.0
var ataque = 0
var rabia = false
var mira = Vector3(0, 0, 1)
var vel = Vector3(0, 0, 0)
var flash = 0.0
var modelo
var anillo
var mat_cuerpo
var nombre = "ZARPAFUEGO"

func _ready():
	var c = CollisionShape.new()
	var s = SphereShape.new()
	s.radius = 1.4
	c.shape = s
	c.translation = Vector3(0, 1.4, 0)
	add_child(c)
	modelo = Spatial.new()
	add_child(modelo)
	var cuerpo = U.caja(modelo, Vector3(0, 1.5, 0), Vector3(2.2, 1.8, 3.6), Color(0.45, 0.12, 0.1))
	mat_cuerpo = cuerpo.material_override
	U.caja(modelo, Vector3(0, 1.9, -2.3), Vector3(1.3, 1.1, 1.5), Color(0.55, 0.15, 0.1))
	U.caja(modelo, Vector3(0.35, 2.1, -3.05), Vector3(0.2, 0.2, 0.1), Color(1.0, 0.8, 0.2))
	U.caja(modelo, Vector3(-0.35, 2.1, -3.05), Vector3(0.2, 0.2, 0.1), Color(1.0, 0.8, 0.2))
	U.caja(modelo, Vector3(0, 1.2, 2.8), Vector3(0.9, 0.8, 2.4), Color(0.4, 0.1, 0.08))
	U.caja(modelo, Vector3(1.3, 0.6, -0.8), Vector3(0.6, 1.2, 0.6), Color(0.35, 0.09, 0.07))
	U.caja(modelo, Vector3(-1.3, 0.6, -0.8), Vector3(0.6, 1.2, 0.6), Color(0.35, 0.09, 0.07))
	U.caja(modelo, Vector3(1.3, 0.6, 0.9), Vector3(0.6, 1.2, 0.6), Color(0.35, 0.09, 0.07))
	U.caja(modelo, Vector3(-1.3, 0.6, 0.9), Vector3(0.6, 1.2, 0.6), Color(0.35, 0.09, 0.07))
	anillo = MeshInstance.new()
	var cil = CylinderMesh.new()
	cil.top_radius = 4.8
	cil.bottom_radius = 4.8
	cil.height = 0.05
	anillo.mesh = cil
	anillo.material_override = U.mat(Color(1.0, 0.1, 0.05), 0.35, true)
	anillo.translation = Vector3(0, -0.9, 0)
	anillo.visible = false
	add_child(anillo)
	t = 1.5

func recibir(d):
	if hp <= 0.0:
		return
	hp -= d
	flash = 0.12
	if hp < hp_max * 0.5:
		rabia = true
	if hp <= 0.0:
		hp = 0.0
		anillo.visible = false

func _girar(dir, delta):
	mira = mira.linear_interpolate(dir, min(1.0, delta * 4.0))
	if mira.length() > 0.01:
		mira = mira.normalized()

func _physics_process(delta):
	if hp <= 0.0:
		modelo.rotation_degrees.z = lerp(modelo.rotation_degrees.z, 80.0, delta * 3.0)
		return
	flash = max(0.0, flash - delta)
	mat_cuerpo.albedo_color = Color(1.0, 0.5, 0.4) if flash > 0.0 else Color(0.45, 0.12, 0.1)
	var v = Vector3(0, 0, 0)
	if jugador != null and not jugador.muerto:
		var a = jugador.translation - translation
		a.y = 0
		var dist = a.length()
		var dir = Vector3(0, 0, 1)
		if dist > 0.01:
			dir = a / dist
		t -= delta
		if estado == 0:
			_girar(dir, delta)
			if dist > 3.2:
				v = dir * (5.6 if rabia else 4.2)
			if dist <= 4.4 and t <= 0.0:
				_iniciar(dist)
		elif estado == 1:
			if ataque == 0:
				_girar(dir, delta)
			if t <= 0.0:
				_impacto(dist, dir)
				estado = 2
				t = 0.25
				anillo.visible = false
		elif estado == 2:
			if t <= 0.0:
				estado = 3
				t = 0.5 if rabia else 0.9
		elif estado == 3:
			if t <= 0.0:
				estado = 0
				t = 0.0
	vel.x = v.x
	vel.z = v.z
	vel.y -= 24.0 * delta
	vel = move_and_slide(vel, Vector3(0, 1, 0))
	if is_on_floor():
		vel.y = 0.0
	modelo.rotation.y = atan2(-mira.x, -mira.z)

func _iniciar(dist):
	estado = 1
	if dist < 3.6 and randi() % 100 < 60:
		ataque = 0
		t = 0.45 if rabia else 0.6
	else:
		ataque = 1
		t = 0.75 if rabia else 1.0
		anillo.visible = true

func _impacto(dist, dir):
	if jugador == null:
		return
	if ataque == 0:
		if dist < 4.4 and dir.dot(mira) > 0.3:
			jugador.recibir(18.0)
	else:
		if dist < 5.0:
			jugador.recibir(28.0)
