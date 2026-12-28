extends KinematicBody

var U = preload("res://scripts/Util.gd")
var monstruo = null
var hp = 100.0
var hp_max = 100.0
var st = 100.0
var st_max = 100.0
var dir_mov = Vector2(0, 0)
var vel = Vector3(0, 0, 0)
var mira = Vector3(0, 0, -1)
var atk_t = 0.0
var golpe_listo = false
var combo = 0
var combo_t = 0.0
var esq_t = 0.0
var inv_t = 0.0
var esq_dir = Vector3(0, 0, 0)
var stun_t = 0.0
var flash = 0.0
var muerto = false
var modelo
var espada
var mat_cuerpo
const VEL = 6.0
const GRAV = 24.0
const ATK_D = 0.5
const DANO = [12.0, 16.0, 24.0]

func _ready():
	var c = CollisionShape.new()
	var cap = CapsuleShape.new()
	cap.radius = 0.4
	cap.height = 1.0
	c.shape = cap
	c.rotation_degrees = Vector3(90, 0, 0)
	c.translation = Vector3(0, 0.9, 0)
	add_child(c)
	modelo = Spatial.new()
	add_child(modelo)
	var cuerpo = MeshInstance.new()
	var cm = CapsuleMesh.new()
	cm.radius = 0.4
	cm.mid_height = 1.0
	cuerpo.mesh = cm
	mat_cuerpo = U.mat(Color(0.55, 0.55, 0.6))
	cuerpo.material_override = mat_cuerpo
	cuerpo.translation = Vector3(0, 0.9, 0)
	modelo.add_child(cuerpo)
	U.caja(modelo, Vector3(0, 1.45, -0.3), Vector3(0.3, 0.3, 0.3), Color(0.8, 0.7, 0.6))
	espada = Spatial.new()
	espada.translation = Vector3(0.45, 1.0, -0.2)
	modelo.add_child(espada)
	U.caja(espada, Vector3(0, 0, -0.7), Vector3(0.08, 0.08, 1.4), Color(0.85, 0.85, 0.9))
	U.caja(espada, Vector3(0, 0, -0.02), Vector3(0.3, 0.06, 0.06), Color(0.6, 0.45, 0.2))
	espada.rotation_degrees = Vector3(0, 70, 0)

func _physics_process(delta):
	if muerto:
		modelo.rotation_degrees.x = lerp(modelo.rotation_degrees.x, -85.0, delta * 4.0)
		return
	atk_t = max(0.0, atk_t - delta)
	esq_t = max(0.0, esq_t - delta)
	inv_t = max(0.0, inv_t - delta)
	stun_t = max(0.0, stun_t - delta)
	combo_t = max(0.0, combo_t - delta)
	flash = max(0.0, flash - delta)
	if atk_t <= 0.0 and esq_t <= 0.0 and stun_t <= 0.0:
		st = min(st_max, st + 24.0 * delta)
	if golpe_listo and atk_t <= ATK_D - 0.2:
		golpe_listo = false
		_golpear()
	var d3 = Vector3(dir_mov.x, 0, dir_mov.y)
	var v = Vector3(0, 0, 0)
	if esq_t > 0.0:
		v = esq_dir * 12.0
	elif atk_t > 0.0:
		if atk_t > ATK_D - 0.25:
			v = mira * 2.5
	elif stun_t > 0.0:
		v = Vector3(0, 0, 0)
	else:
		v = d3 * VEL
		if d3.length() > 0.1:
			mira = d3.normalized()
	vel.x = v.x
	vel.z = v.z
	vel.y -= GRAV * delta
	vel = move_and_slide(vel, Vector3(0, 1, 0))
	if is_on_floor():
		vel.y = 0.0
	modelo.rotation.y = atan2(-mira.x, -mira.z)
	if atk_t > 0.0:
		var p = 1.0 - atk_t / ATK_D
		var sentido = 1.0 if combo % 2 == 0 else -1.0
		espada.rotation_degrees = Vector3(0, lerp(70.0 * sentido, -70.0 * sentido, p), 0)
	else:
		espada.rotation_degrees = Vector3(0, 70, 0)
	mat_cuerpo.albedo_color = Color(1.0, 0.3, 0.3) if flash > 0.0 else Color(0.55, 0.55, 0.6)

func atacar():
	if muerto or atk_t > 0.0 or esq_t > 0.0 or stun_t > 0.0 or st < 12.0:
		return
	st -= 12.0
	if combo_t > 0.0:
		combo = (combo + 1) % 3
	else:
		combo = 0
	atk_t = ATK_D
	combo_t = ATK_D + 0.45
	golpe_listo = true

func esquivar():
	if muerto or esq_t > 0.0 or stun_t > 0.0 or st < 22.0:
		return
	st -= 22.0
	esq_t = 0.35
	inv_t = 0.45
	atk_t = 0.0
	golpe_listo = false
	var d3 = Vector3(dir_mov.x, 0, dir_mov.y)
	if d3.length() > 0.1:
		esq_dir = d3.normalized()
	else:
		esq_dir = -mira

func _golpear():
	if monstruo == null or monstruo.hp <= 0.0:
		return
	var a = monstruo.translation - translation
	a.y = 0
	var dist = a.length()
	if dist < 3.8 and a.normalized().dot(mira) > 0.2:
		monstruo.recibir(DANO[combo])

func recibir(d):
	if muerto or inv_t > 0.0:
		return
	hp -= d
	flash = 0.25
	stun_t = 0.3
	inv_t = 0.55
	atk_t = 0.0
	golpe_listo = false
	if hp <= 0.0:
		hp = 0.0
		muerto = true
