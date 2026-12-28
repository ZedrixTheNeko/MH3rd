extends Reference

static func mat(color, alpha = 1.0, sin_luz = false):
	var m = SpatialMaterial.new()
	m.albedo_color = Color(color.r, color.g, color.b, alpha)
	if alpha < 1.0:
		m.flags_transparent = true
	if sin_luz:
		m.flags_unshaded = true
	return m

static func caja(padre, pos, tam, color):
	var mi = MeshInstance.new()
	var cm = CubeMesh.new()
	cm.size = tam
	mi.mesh = cm
	mi.material_override = mat(color)
	mi.translation = pos
	padre.add_child(mi)
	return mi
