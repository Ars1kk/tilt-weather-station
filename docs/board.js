import * as T from "./vendor/three.module.min.js"

const pi = Math.PI
const V = T.Vector3

// Geometry from the desktop serial monitor, in board-local coordinates.
function accelerometer() {
  const board = new T.Group()
  function mat(color, metalness = 0.08, roughness = 0.5) {
    return new T.MeshStandardMaterial({ color, metalness, roughness, fog: false })
  }
  const pcb = mat(0x095c9d),
    gold = mat(0xf7b847, 0.48, 0.25),
    tin = mat(0xc7d2de, 0.45, 0.31),
    black = mat(0x192030),
    body = mat(0x272c33),
    ceramic = mat(0xd09863),
    white = mat(0xe4f5fc)
  function mesh(g, m, x = 0, y = 0, z = 0) {
    let o = new T.Mesh(g, m)
    o.position.set(x, y, z)
    o.castShadow = o.receiveShadow = true
    board.add(o)
    return o
  }
  const box = (x, y, z, w, d, h, m) => mesh(new T.BoxGeometry(w, d, h), m, x, y, z)
  function ring(x, y, z, r, w, m) {
    let o = mesh(new T.RingGeometry(r, r + w, 48), m, x, y, z)
    o.castShadow = false
    return o
  }
  const shape = new T.Shape(),
    W = 2.42,
    H = 1.84,
    R = 0.16
  shape.moveTo(-W + R, -H)
  shape.lineTo(W - R, -H)
  shape.quadraticCurveTo(W, -H, W, -H + R)
  shape.lineTo(W, H - R)
  shape.quadraticCurveTo(W, H, W - R, H)
  shape.lineTo(-W + R, H)
  shape.quadraticCurveTo(-W, H, -W, H - R)
  shape.lineTo(-W, -H + R)
  shape.quadraticCurveTo(-W, -H, -W + R, -H)
  for (let x of [-2.04, 2.04])
    for (let y of [-1.46, 1.46]) {
      let hole = new T.Path()
      hole.absarc(x, y, 0.203, 0, pi * 2, true)
      shape.holes.push(hole)
      ring(x, y, 0.095, 0.2, 0.075, gold)
      ring(x, y, -0.095, 0.2, 0.075, gold).rotation.x = pi
    }
  mesh(
    new T.ExtrudeGeometry(shape, {
      depth: 0.16,
      bevelSegments: 2,
      bevelSize: 0.012,
      bevelThickness: 0.012,
    }),
    pcb,
    0,
    0,
    -0.08,
  )
  function decal(text, x, y, z, w, h, fg = "#eefaff", font = "bold 75px Consolas") {
    let c = document.createElement("canvas")
    c.width = 512
    c.height = 128
    let g = c.getContext("2d")
    g.font = font
    g.fillStyle = fg
    g.textAlign = "center"
    g.textBaseline = "middle"
    g.fillText(text, 256, 65, 495)
    let t = new T.CanvasTexture(c)
    t.colorSpace = T.SRGBColorSpace
    t.anisotropy = 8
    let o = mesh(
      new T.PlaneGeometry(w, h),
      new T.MeshBasicMaterial({ map: t, transparent: true, depthWrite: false, fog: false }),
      x,
      y,
      z,
    )
    o.castShadow = false
    return o
  }
  decal("ADXL345", 0, 1.37, 0.103, 2.36, 0.5)
  decal("GY-291", 1.58, -0.92, 0.102, 1.07, 0.28)
  const traces = mat(0x197aba)
  function trace(a, b, m = traces, w = 0.025, z = 0.096) {
    let dx = b[0] - a[0],
      dy = b[1] - a[1]
    let o = box((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, z, Math.hypot(dx, dy), w, 0.004, m)
    o.rotation.z = Math.atan2(dy, dx)
    o.castShadow = false
  }
  for (let i = 0; i < 8; i++) {
    let x = (i - 3.5) * 0.462
    trace([x, -1.43], [x, -0.93 + Math.abs(x) * 0.09])
    trace([x, -0.93 + Math.abs(x) * 0.09], [x * 0.32, -0.34 + i * 0.1])
    box(x, -1.44, 0.18, 0.428, 0.43, 0.17, black)
    box(x, -1.44, 0.03, 0.097, 0.097, 1.02, gold)
    ring(x, -1.44, -0.1, 0.07, 0.095, gold).rotation.x = pi
    decal(["VCC", "GND", "CS", "INT1", "INT2", "SDO", "SDA", "SCL"][i], x, -1.07, 0.109, 0.46, 0.19)
  }
  for (let side of [-1, 1])
    for (let i = 0; i < 6; i++) {
      let y = (i - 2.5) * 0.143 + 0.14
      box(side * 0.622, y, 0.137, 0.225, 0.075, 0.067, tin)
      trace([side * 0.68, y], [side * (1.18 + i * 0.11), y + 0.14])
    }
  box(0, 0.14, 0.225, 1.18, 1.0, 0.25, black)
  box(0, 0.14, 0.368, 1.135, 0.967, 0.048, body)
  decal("ADXL", 0, 0.26, 0.396, 1.08, 0.31, "#cbd2d6")
  decal("345", 0, 0.04, 0.396, 0.84, 0.25, "#a2b2bd")
  mesh(new T.CylinderGeometry(0.04, 0.04, 0.008, 24), white, -0.45, -0.228, 0.396).rotation.x =
    pi / 2
  for (let [x, y, v] of [
    [-1.79, 0.77, 1],
    [-1.38, 0.77, 0],
    [-1.79, 0.22, 0],
    [-1.38, 0.22, 1],
    [1.37, 0.75, 1],
    [1.81, 0.75, 0],
    [1.37, 0.14, 0],
    [1.81, 0.14, 1],
  ]) {
    box(x, y, 0.18, 0.18, 0.28, 0.147, v ? ceramic : black)
    for (let dy of [-0.17, 0.17]) box(x, y + dy, 0.177, 0.184, 0.092, 0.15, tin)
  }
  box(-1.67, -0.55, 0.197, 0.68, 0.345, 0.19, black)
  for (let x of [-1.9, -1.67, -1.44]) box(x, -0.764, 0.144, 0.107, 0.18, 0.09, tin)
  box(-1.67, -0.32, 0.144, 0.31, 0.16, 0.09, tin)
  for (let [a, b] of [
    [
      [1.03, -0.71],
      [1.89, -0.71],
    ],
    [
      [1.03, -0.71],
      [1.03, -0.06],
    ],
    [
      [1.89, -0.71],
      [1.77, -0.63],
    ],
    [
      [1.89, -0.71],
      [1.77, -0.79],
    ],
    [
      [1.03, -0.06],
      [0.96, -0.17],
    ],
    [
      [1.03, -0.06],
      [1.1, -0.17],
    ],
  ])
    trace(a, b, white, 0.027, 0.107)
  decal("X", 2.03, -0.69, 0.11, 0.53, 0.26)
  decal("Y", 1.03, 0.088, 0.11, 0.53, 0.26)
  for (let [vec, col] of [
    [new V(1, 0, 0), 0xff8b7d],
    [new V(0, 1, 0), 0x5be5c7],
    [new V(0, 0, 1), 0x8dafff],
  ]) {
    let arrow = new T.ArrowHelper(
      vec,
      new V(0, 0, 0),
      vec.z ? 1.69 : vec.x ? 3.36 : 2.72,
      col,
      0.205,
      0.115,
    )
    board.add(arrow)
  }

  return board
}

export function mount(canvas, resetButton) {
  const renderer = new T.WebGLRenderer({ canvas, alpha: true, antialias: true })
  renderer.setPixelRatio(Math.min(2, devicePixelRatio))
  const scene = new T.Scene()
  const camera = new T.PerspectiveCamera(34, 1, 0.1, 80)
  camera.up.set(0, 0, 1)
  const board = accelerometer()
  scene.add(board)
  scene.add(new T.HemisphereLight(0xf1f7ff, 0x99b9d9, 1.85))
  const key = new T.DirectionalLight(0xfff4e5, 2.4)
  key.position.set(-4, -5, 10)
  const rim = new T.DirectionalLight(0xbad6ff, 1.8)
  rim.position.set(4, 4, -1)
  scene.add(key, rim)
  const grid = new T.GridHelper(32, 64, 0x518396, 0x4e7890)
  grid.rotation.x = pi / 2
  grid.position.z = -2.62
  grid.material.transparent = true
  grid.material.opacity = 0.25
  scene.add(grid)
  scene.fog = new T.FogExp2(0x102030, 0.044)

  let azimuth, elevation
  function render() {
    const r = 10.7 * Math.max(1, 1.1 / camera.aspect)
    camera.position.set(
      r * Math.sin(azimuth) * Math.cos(elevation),
      -r * Math.cos(azimuth) * Math.cos(elevation),
      r * Math.sin(elevation),
    )
    camera.lookAt(0, 0, 0)
    renderer.render(scene, camera)
  }

  function reset() {
    azimuth = -0.69
    elevation = 0.8
    render()
  }
  function resize() {
    camera.aspect = canvas.clientWidth / canvas.clientHeight
    camera.updateProjectionMatrix()
    renderer.setSize(canvas.clientWidth, canvas.clientHeight, false)
    render()
  }
  canvas.onpointerdown = (event) => canvas.setPointerCapture(event.pointerId)
  canvas.onpointermove = (event) => {
    if (!canvas.hasPointerCapture(event.pointerId)) return
    azimuth -= event.movementX * 0.009
    elevation = Math.max(-1.48, Math.min(1.48, elevation + event.movementY * 0.009))
    render()
  }
  resetButton.onclick = reset
  reset()
  new ResizeObserver(resize).observe(canvas)
  return (angle) => {
    board.rotation.y = (-angle * pi) / 180
    render()
  }
}
