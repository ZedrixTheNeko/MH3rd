extends Spatial

var U = preload("res://scripts/Util.gd")
var jugador
var monstruo
var camara

func _ready():
	_entorno()
	_arena()
	jugador = KinematicBody.new()
	jugador.set_script(load("res://scripts/Player.gd"))
	jugador.translation = Vector3(0, 1, 10)
	add_child(jugador)
	monstruo = KinematicBody.new()
	monstruo.set_script(load("res://scripts/Monstruo.gd"))
	monstruo.translation = Vector3(0, 1, -8)
	add_child(monstruo)
	jugador.monstruo = monstruo
	monstruo.jugador = jugador
	camara = Camera.new()
	camara.fov = 55
	camara.far = 120
	add_child(camara)
	camara.make_current()
	camara.translation = Vector3(0, 9, 20)
	var capa = CanvasLayer.new()
	add_child(capa)
	var hud = Control.new()
	hud.set_script(load("res://scripts/Hud.gd"))
	capa.add_child(hud)
	hud.set_anchors_and_margins_preset(Control.PRESET_WIDE)
	hud.jugador = jugador
	hud.monstruo = monstruo

func _process(delta):
	if jugador == null or camara == null:
		return
	var objetivo = jugador.translation + Vector3(0, 0.8, 0)
	var deseada = jugador.translation + Vector3(0, 8.5, 9.5)
	camara.translation = camara.translation.linear_interpolate(deseada, min(1.0, delta * 5.0))
	camara.look_at(objetivo, Vector3(0, 1, 0))

func _entorno():
	var env = Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.07, 0.06, 0.09)
	env.ambient_light_color = Color(0.6, 0.55, 0.65)
	env.ambient_light_energy = 0.9
	var we = WorldEnvironment.new()
	we.environment = env
	add_child(we)
	var luz = DirectionalLight.new()
	luz.rotation_degrees = Vector3(-55, -30, 0)
	luz.light_energy = 0.9
	add_child(luz)

func _sol(pos, tam, color):
	var cuerpo = StaticBody.new()
	cuerpo.translation = pos
	var mi = MeshInstance.new()
	var cm = CubeMesh.new()
	cm.size = tam
	mi.mesh = cm
	mi.material_override = U.mat(color)
	cuerpo.add_child(mi)
	var c = CollisionShape.new()
	var s = BoxShape.new()
	s.extents = tam / 2.0
	c.shape = s
	cuerpo.add_child(c)
	add_child(cuerpo)

func _arena():
	_sol(Vector3(0, -0.5, 0), Vector3(60, 1, 60), Color(0.22, 0.2, 0.19))
	_sol(Vector3(0, 1.5, -30.5), Vector3(62, 4, 1), Color(0.15, 0.13, 0.14))
	_sol(Vector3(0, 1.5, 30.5), Vector3(62, 4, 1), Color(0.15, 0.13, 0.14))
	_sol(Vector3(-30.5, 1.5, 0), Vector3(1, 4, 62), Color(0.15, 0.13, 0.14))
	_sol(Vector3(30.5, 1.5, 0), Vector3(1, 4, 62), Color(0.15, 0.13, 0.14))
	for i in range(8):
		var a = i * PI / 4.0
		_sol(Vector3(cos(a) * 20.0, 3, sin(a) * 20.0), Vector3(2, 6, 2), Color(0.3, 0.27, 0.26))
