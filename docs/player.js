const element = (id) => document.getElementById(id)
const play = element("play")
const seek = element("seek")
const jumps = document.querySelectorAll("[data-ms]")

function explain(ms, active) {
  if (ms < 900)
    return [
      "At rest",
      "Watch what happens when the station passes 70° twice. Drag the chart or jump to any part of the test.",
    ]
  if (ms < 3100)
    return [
      "A short bump",
      "The sensor briefly reaches 81°. It spends less than 400 ms above the trigger, so the LED stays off.",
    ]
  if (ms < 5650) {
    if (active)
      return [
        "On its side",
        "The tilt has lasted long enough. The red LED on pin D7 now blinks twice a second.",
      ]
    return [
      "Tipping over",
      "The timer starts at 70°. If the angle drops below that before 400 ms pass, the timer resets.",
    ]
  }
  if (ms < 8600)
    return [
      "Still tilted",
      "At 62° the alarm stays on. Separate thresholds keep the LED from switching modes with every small movement.",
    ]
  if (active)
    return ["Moving upright", "The angle must stay below 55° for 200 ms before the alarm clears."]
  return [
    "Back upright",
    "The alarm cleared after 200 ms below 55°. The next tilt has to cross 70° to trigger it again.",
  ]
}

async function start() {
  const response = await fetch("replay.csv")
  if (!response.ok) throw new Error("Missing replay.csv")
  const lines = (await response.text()).trim().split("\n")
  const frames = lines.slice(1).map((line) => line.split(",").map(Number))
  const duration = frames.at(-1)[0]
  const step = frames[1][0] - frames[0][0]
  seek.max = duration
  seek.step = step
  const x = (ms) => (960 * ms) / duration
  const y = (degrees) => 95 - degrees
  element("line").setAttribute("points", frames.map(([ms, angle]) => [x(ms), y(angle)]).join(" "))

  let tilt
  let current = -1
  function show(time) {
    const index = Math.min(Math.round(time / step), frames.length - 1)
    if (current === index) return
    current = index
    const [ms, angle, active, lit] = frames[index]
    const [title, note] = explain(ms, active)
    seek.value = ms
    seek.setAttribute("aria-valuetext", (ms / 1000).toFixed(2) + " seconds, " + angle + " degrees")
    element("clock").textContent = (ms / 1000).toFixed(2) + " s"
    element("angle").textContent = angle + "°"
    element("alarm").classList.toggle("active", !!active)
    element("led").classList.toggle("lit", !!lit)
    element("state").textContent = active ? "D7 alarm" : "D7 off"
    element("event").textContent = title
    element("note").textContent = note
    element("cursor").setAttribute("x1", x(ms))
    element("cursor").setAttribute("x2", x(ms))
    element("dot").style.left = (ms / duration) * 100 + "%"
    element("dot").style.top = (y(angle) / 110) * 100 + "%"
    for (const button of jumps) {
      if (ms === Number(button.dataset.ms)) button.setAttribute("aria-current", "true")
      else button.removeAttribute("aria-current")
    }
    tilt?.(angle)
  }

  let request, origin
  function pause() {
    cancelAnimationFrame(request)
    request = null
    play.textContent = Number(seek.value) === duration ? "Replay" : "Play test"
  }
  function tick(now) {
    const elapsed = Math.max(0, now - origin)
    show(elapsed)
    if (elapsed >= duration) pause()
    else request = requestAnimationFrame(tick)
  }
  play.onclick = () => {
    if (request != null) return pause()
    const position = Number(seek.value)
    origin = performance.now() - (position === duration ? 0 : position)
    play.textContent = "Pause"
    request = requestAnimationFrame(tick)
  }
  function jump(ms) {
    show(ms)
    pause()
  }
  seek.oninput = () => jump(Number(seek.value))
  for (const button of jumps) button.onclick = () => jump(Number(button.dataset.ms))
  show(0)
  play.disabled = false

  try {
    const { mount } = await import("./board.js")
    tilt = mount(element("board"), element("reset"))
    tilt(frames[current][1])
  } catch {
    element("view").hidden = true
    document.querySelector(".stage").style.gridTemplateColumns = "1fr"
  }
}

start().catch(() => {
  element("event").textContent = "Cannot load the test"
  element("note").textContent =
    "Open the hosted demo or serve the docs folder with a local HTTP server."
})
